"""Small solid-modelling kit on top of bmesh. Units are millimetres, -Y is forward, Z is up."""
import math
from contextlib import contextmanager

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.interpolate import poly_3d_calc

SHARP_ANGLE = math.radians(32)
UV_MM = 8.0  # one texture tile covers 8 mm
TEXTURE_DRIFT = 0.0006  # share of the texture it may slip by on a simplified sheet: 0.2 mm on a body shell
DETAILED = "Detailed"  # a part of that suffix replaces the one without in beauty shots, and is hidden otherwise

materials = {}   # name -> bpy material, filled by materials.py
parts = {}       # (group, part) -> bmesh
partSlots = {}   # (group, part) -> [material names]

_group = "Chassis"
_transform = [Matrix.Identity(4)]


# ---------------------------------------------------------------- context

@contextmanager
def group(name):
    global _group
    previous, _group = _group, name
    yield
    _group = previous


@contextmanager
def at(matrix):
    _transform.append(_transform[-1] @ matrix)
    yield
    _transform.pop()


def move(x, y, z):
    return Matrix.Translation((x, y, z))


def rot(axis, degrees):
    return Matrix.Rotation(math.radians(degrees), 4, axis)


MIRROR = Matrix.Scale(-1, 4, (1, 0, 0))


def frame(origin, target, side=(0, 1, 0)):
    """Local Z runs from origin to target, local Y stays as close as possible to side."""
    origin = Vector(origin)
    z = (Vector(target) - origin).normalized()
    side = Vector(side)
    if abs(z.dot(side.normalized())) > 0.99:
        side = Vector((1, 0, 0))
    x = side.cross(z).normalized()
    y = z.cross(x)
    m = Matrix((x, y, z)).transposed().to_4x4()
    m.translation = origin
    return m


# ---------------------------------------------------------------- output

def _emit(bm, part, mat, uv=None):
    """uv: loop -> (u, v); without it the texture is projected along each face's main axis."""
    key = (_group, part)
    target = parts.setdefault(key, bmesh.new())
    slots = partSlots.setdefault(key, [])
    if mat not in slots:
        slots.append(mat)
    slot = slots.index(mat)
    m = _transform[-1]
    flip = m.determinant() < 0

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces) if uv is None else None
    bm.normal_update()
    uvLayer = target.loops.layers.uv.verify()
    verts = {v: target.verts.new(m @ v.co) for v in bm.verts}
    for f in bm.faces:
        loop = list(f.loops)
        if flip:
            loop.reverse()
        try:
            nf = target.faces.new([verts[l.vert] for l in loop])
        except ValueError:
            continue
        nf.material_index = slot
        nf.smooth = True
        n = [abs(c) for c in f.normal]
        axis = n.index(max(n))
        for src, dst in zip(loop, nf.loops):
            if uv:
                dst[uvLayer].uv = uv(src)
            else:
                c = src.vert.co
                dst[uvLayer].uv = ((c.y, c.z), (c.x, c.z), (c.x, c.y))[axis][0] / UV_MM, \
                                  ((c.y, c.z), (c.x, c.z), (c.x, c.y))[axis][1] / UV_MM
    bm.free()


def build_objects(root, pivots):
    """Turns every accumulated part into an object, in metres, parented to its group's empty."""
    empties = {}
    for (groupName, partName), bm in parts.items():
        if groupName not in empties:
            empty = bpy.data.objects.new(groupName, None)
            empty.empty_display_size = 0.01
            empty.location = Vector(pivots.get(groupName, (0, 0, 0))) * 0.001
            empty.parent = root
            bpy.context.scene.collection.objects.link(empty)
            empties[groupName] = empty
        pivot = Vector(pivots.get(groupName, (0, 0, 0)))
        bmesh.ops.transform(bm, matrix=Matrix.Scale(0.001, 4) @ Matrix.Translation(-pivot), verts=bm.verts)
        bm.normal_update()
        for e in bm.edges:
            e.smooth = len(e.link_faces) == 2 and e.calc_face_angle(0) < SHARP_ANGLE
        mesh = bpy.data.meshes.new(f"{groupName}_{partName}")
        bm.to_mesh(mesh)
        bm.free()
        for name in partSlots[(groupName, partName)]:
            mesh.materials.append(materials[name])
        obj = bpy.data.objects.new(mesh.name, mesh)
        obj.parent = empties[groupName]
        bpy.context.scene.collection.objects.link(obj)
        weighted = obj.modifiers.new("WeightedNormal", "WEIGHTED_NORMAL")  # flat panels stay flat up to their fillets
        weighted.keep_sharp = True
        obj.hide_viewport = obj.hide_render = partName.endswith(DETAILED)


# ---------------------------------------------------------------- primitives

def lathe(part, mat, profile, seg=32, closed=False):
    """Revolves (radius, z) around local Z. A radius can be a function of the angle: hexes, knurls, gears."""
    bm = bmesh.new()
    rings = []
    for r, z in profile:
        if not callable(r) and r <= 1e-6:
            rings.append([bm.verts.new((0, 0, z))])
            continue
        ring = []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            radius = r(a) if callable(r) else r
            ring.append(bm.verts.new((radius * math.cos(a), radius * math.sin(a), z)))
        rings.append(ring)
    pairs = list(zip(rings, rings[1:]))
    if closed:
        pairs.append((rings[-1], rings[0]))
    for a, b in pairs:
        for i in range(seg):
            j = (i + 1) % seg
            quad = [a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]]
            quad = list(dict.fromkeys(quad))
            if len(quad) > 2:
                bm.faces.new(quad)
    if not closed:
        for ring in (rings[0], rings[-1]):
            if len(ring) > 2:
                bm.faces.new(ring)
    _emit(bm, part, mat)


def ngon(sides, acrossFlats):
    step = 2 * math.pi / sides
    return lambda a: acrossFlats / 2 / math.cos((a + step / 2) % step - step / 2)


def knurl(count, radius, depth):
    return lambda a: radius - depth * (0.5 + 0.5 * math.cos(count * a))


def gear(teeth, outer, root):
    def radius(a):
        t = (a * teeth / (2 * math.pi)) % 1
        return outer if t < 0.3 else root if 0.45 < t < 0.85 else (outer + root) / 2
    return radius


def cyl(part, mat, a, b, r, bevel=0.3, seg=24, r2=None):
    a, b = Vector(a), Vector(b)
    length = (b - a).length
    r2 = r if r2 is None else r2
    c = min(bevel, r * 0.4, r2 * 0.4, length * 0.3)
    with at(frame(a, b)):
        lathe(part, mat, [(r - c, 0), (r, c), (r2, length - c), (r2 - c, length)], seg)


def ring(part, mat, a, b, outer, inner, seg=32, bevel=0.2):
    length = (Vector(b) - Vector(a)).length
    c = bevel
    with at(frame(a, b)):
        lathe(part, mat, [(inner, 0), (outer - c, 0), (outer, c), (outer, length - c), (outer - c, length),
                          (inner, length)], seg, closed=True)


def ball(part, mat, center, r, seg=20):
    steps = 10
    profile = [(r * math.sin(math.pi * i / steps) if 0 < i < steps else 0, -r * math.cos(math.pi * i / steps))
               for i in range(steps + 1)]
    with at(move(*center)):
        lathe(part, mat, profile, seg)


def box(part, mat, center, size, bevel=0.6, turn=None, segments=2):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    if bevel:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=min(bevel, min(size) * 0.45), segments=segments,
                        profile=0.5, affect='EDGES')
    with at(move(*center) @ (turn or Matrix.Identity(4))):
        _emit(bm, part, mat)


def _round_corners(points, radius, steps=5):
    """Fillets a closed 2D polygon. A point may carry its own radius as third value."""
    out = []
    n = len(points)
    for i, p in enumerate(points):
        c = Vector(p[:2])
        r = p[2] if len(p) > 2 else radius
        toA, toB = Vector(points[i - 1][:2]) - c, Vector(points[(i + 1) % n][:2]) - c
        cut = min(r, toA.length * 0.48, toB.length * 0.48)
        if cut < 1e-3:
            out.append(c)
            continue
        a, b = c + toA.normalized() * cut, c + toB.normalized() * cut
        for k in range(steps + 1):
            t = k / steps
            out.append(a * (1 - t) ** 2 + c * 2 * t * (1 - t) + b * t ** 2)
    return out


def circle(x, y, r, seg=24):
    return [(x + r * math.cos(2 * math.pi * i / seg), y + r * math.sin(2 * math.pi * i / seg), 0) for i in range(seg)]


def symmetric(half):
    """Closes a right-half outline by mirroring it across x = 0."""
    mirrored = [(-p[0],) + tuple(p[1:]) for p in reversed(half) if abs(p[0]) > 1e-6]
    return list(half) + mirrored


def hull(circles, seg=48):
    """2D convex hull of (x, y, r) circles, Andrew's monotone chain."""
    pts = sorted({(round(x + r * math.cos(2 * math.pi * i / seg), 4), round(y + r * math.sin(2 * math.pi * i / seg), 4))
                  for x, y, r in circles for i in range(seg)})

    def chain(points):
        out = []
        for p in points:
            while len(out) > 1 and ((out[-1][0] - out[-2][0]) * (p[1] - out[-2][1])
                                    - (out[-1][1] - out[-2][1]) * (p[0] - out[-2][0])) <= 0:
                out.pop()
            out.append(p)
        return out[:-1]
    return [(x, y, 0) for x, y in chain(pts) + chain(pts[::-1])]


def plate(part, mat, outline, thickness, holes=(), bevel=0.4, fillet=1.5):
    """Extrudes a 2D outline with holes along local Z, centred on z = 0."""
    curve = bpy.data.curves.new("plate", 'CURVE')
    curve.dimensions = '2D'
    curve.fill_mode = 'BOTH'
    curve.bevel_depth = bevel
    curve.bevel_resolution = 1
    curve.extrude = thickness / 2 - bevel
    curve.offset = -bevel
    for loop in [_round_corners(outline, fillet)] + [_round_corners(h, fillet) for h in holes]:
        spline = curve.splines.new('POLY')
        spline.points.add(len(loop) - 1)
        for point, co in zip(spline.points, loop):
            point.co = (co[0], co[1], 0, 1)
        spline.use_cyclic_u = True
    _emit(_curve_to_bmesh(curve), part, mat)


def text(part, mat, body, size, thickness=0.15, shear=0.0, bold=0.0, width=1.0):
    curve = text_curve(body, size, shear, bold, width)
    curve.extrude = thickness / 2
    _emit(_curve_to_bmesh(curve), part, mat)


def text_curve(body, size, shear=0.0, bold=0.0, width=1.0):
    curve = bpy.data.curves.new("text", 'FONT')
    curve.body = body
    curve.size = size
    curve.shear = shear
    curve.offset = bold
    curve.space_character = width
    curve.align_x, curve.align_y = 'CENTER', 'CENTER'
    return curve


def _curve_to_bmesh(curve):
    obj = bpy.data.objects.new("curve", curve)
    bpy.context.scene.collection.objects.link(obj)
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    bm = bmesh.new()
    bm.from_mesh(evaluated.to_mesh())
    evaluated.to_mesh_clear()
    bpy.data.objects.remove(obj)
    bpy.data.curves.remove(curve)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    return bm


def loft(part, mat, sections, caps=True, closed=True):
    """Skins sections that all have the same number of 3D points."""
    bm = bmesh.new()
    rings = [[bm.verts.new(p) for p in s] for s in sections]
    n = len(rings[0])
    for a, b in zip(rings, rings[1:]):
        for i in range(n if closed else n - 1):
            j = (i + 1) % n
            bm.faces.new((a[i], a[j], b[j], b[i]))
    if caps:
        bm.faces.new(rings[0])
        bm.faces.new(rings[-1])
    _emit(bm, part, mat)


def smooth_path(points, subdivisions):
    """Catmull-Rom through points of any dimension."""
    if subdivisions <= 1:
        return [tuple(p) for p in points]
    out = []
    for i in range(len(points) - 1):
        p = [points[max(i - 1, 0)], points[i], points[i + 1], points[min(i + 2, len(points) - 1)]]
        for k in range(subdivisions):
            t = k / subdivisions
            out.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t
                                    + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(*p)))
    out.append(tuple(points[-1]))
    return out


def beam(part, mat, points, width=5, height=7, up=(0, 0, 1), smooth=6, chamfer=1.0):
    """Sweeps a chamfered rectangle. A point may carry its own (width, height) as 4th and 5th values."""
    path = smooth_path([tuple(p) + ((width, height) if len(p) == 3 else ()) for p in points], smooth)
    up = Vector(up)
    sections = []
    for i, p in enumerate(path):
        co = Vector(p[:3])
        tangent = (Vector(path[min(i + 1, len(path) - 1)][:3]) - Vector(path[max(i - 1, 0)][:3])).normalized()
        side = tangent.cross(up).normalized()
        top = side.cross(tangent)
        w, h = p[3] / 2, p[4] / 2
        c = min(chamfer, w * 0.6, h * 0.6)
        corners = [(w - c, h), (w, h - c), (w, c - h), (w - c, -h), (c - w, -h), (-w, c - h), (-w, h - c), (c - w, h)]
        sections.append([co + side * a + top * b for a, b in corners])
    loft(part, mat, sections)


def tube(part, mat, points, r, seg=10, smooth=1):
    path = [Vector(p) for p in smooth_path(points, smooth)]
    tangent = (path[1] - path[0]).normalized()
    normal = tangent.orthogonal().normalized()
    sections = []
    for i, p in enumerate(path):
        t = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
        normal = (normal - t * normal.dot(t)).normalized()
        binormal = t.cross(normal)
        sections.append([p + (normal * math.cos(2 * math.pi * k / seg) + binormal * math.sin(2 * math.pi * k / seg)) * r
                         for k in range(seg)])
    loft(part, mat, sections)


def _simplified(bm, coords, keep, fixed):
    """bm with only that share of its triangles, and the texture coordinates of its new vertices.
    The fixed vertices do not move, nor do those where the texture would drift: a flat panel can carry a texture that is not."""
    vertices = list(bm.verts)
    points, texture = [v.co.copy() for v in vertices], [coords[v] for v in vertices]
    fixed = {i for i, v in enumerate(vertices) if v in fixed}
    full = bm.copy()
    bmesh.ops.triangulate(full, faces=full.faces)
    while True:
        result = _decimated(bm, keep, fixed)
        # Read on the full sheet: interpolated by the decimation, the coordinates drift by a millimetre.
        resultTexture = _texture_at([v.co for v in result.verts], full, texture)
        drifted = {i for i, (a, b) in enumerate(zip(texture, _texture_at(points, result, resultTexture)))
                   if max(abs(a[0] - b[0]), abs(a[1] - b[1])) > TEXTURE_DRIFT}
        if drifted <= fixed:
            break
        fixed |= drifted
        result.free()
    bm.free()
    full.free()
    return result, dict(zip(result.verts, resultTexture))


def _decimated(bm, keep, fixed):
    mesh = bpy.data.meshes.new("Sheet")
    bm.to_mesh(mesh)
    obj = bpy.data.objects.new("Sheet", mesh)
    bpy.context.scene.collection.objects.link(obj)
    free = obj.vertex_groups.new(name="Free")
    free.add([i for i in range(len(bm.verts)) if i not in fixed], 1, 'REPLACE')
    decimate = obj.modifiers.new("Decimate", "DECIMATE")
    decimate.ratio, decimate.vertex_group = keep, free.name
    result = bmesh.new()
    result.from_object(obj, bpy.context.evaluated_depsgraph_get())
    bpy.data.objects.remove(obj)
    bpy.data.meshes.remove(mesh)
    return result


def _texture_at(points, bm, texture):
    """Texture coordinates of bm, given per vertex, at its nearest point to each of these."""
    tree = BVHTree.FromBMesh(bm)
    bm.verts.index_update()
    bm.faces.ensure_lookup_table()
    result = []
    for p in points:
        nearest, _, face, _ = tree.find_nearest(p)
        corners = bm.faces[face].verts
        weights = poly_3d_calc([c.co for c in corners], nearest)
        result.append(tuple(sum(texture[c.index][i] * w for c, w in zip(corners, weights)) for i in (0, 1)))
    return result


def sheet(part, mat, grid, thickness, uv=None, keep=1, seam=None):
    """Thickened open surface from a grid[row][column] of 3D points; uv has the same layout.
    A point equal to the one of the previous row is the same vertex: that is how an edge is trimmed at an angle.
    keep: share of the triangles left once the flat areas are merged.
    seam: index of the column where another sheet continues this one: it stays in place, without a side wall."""
    bm = bmesh.new()
    rows = []
    for row in grid:
        before = rows[-1] if rows else [None] * len(row)
        rows.append([v if v and v.co == Vector(p) else bm.verts.new(p) for v, p in zip(before, row)])
    corners = (dict.fromkeys((a[i], a[i + 1], b[i + 1], b[i])) for a, b in zip(rows, rows[1:]) for i in range(len(a) - 1))
    for c in corners:
        if len(c) > 2:
            bm.faces.new(c)
    coords = {v: uv[r][c] for r, row in enumerate(rows) for c, v in enumerate(row)} if uv else None
    fixed = {row[seam] for row in rows} if seam is not None else set()
    joint = {tuple(v.co) for v in fixed}
    if keep < 1:
        bm, coords = _simplified(bm, coords, keep, fixed)
    bm.normal_update()
    faces = list(bm.faces)
    back = {}
    for v in list(bm.verts):
        back[v] = bm.verts.new(v.co - v.normal * thickness)
        if uv:
            coords[back[v]] = coords[v]
    rim = [e for e in bm.edges if len(e.link_faces) == 1 and not all(tuple(v.co) in joint for v in e.verts)]
    rimLoops = [e.link_loops[0] for e in rim]
    rimPairs = [(l.vert, l.link_loop_next.vert) for l in rimLoops]
    for f in faces:
        bm.faces.new([back[v] for v in reversed(f.verts)])
    for a, b in rimPairs:
        bm.faces.new((b, a, back[a], back[b]))
    _emit(bm, part, mat, (lambda loop: coords[loop.vert]) if uv else None)
