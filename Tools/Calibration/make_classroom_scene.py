# Builds the "classroom" calibration scene from Blender's Classroom demo and saves it as a .blend.
#
#   <blender 5.4+> -b -P make_classroom_scene.py -- [out.blend]
#
# Source: the Classroom demo scene by Christophe Seux (CC0), unpacked to Source/classroom/ (not in git):
# classroom.blend, assets/, textures/. Its _mainScene becomes what glTF and USD carry, so the Cycles
# reference renders the same scene SeeD imports:
#   - the linked asset collections are made real and local, every object becomes a mesh with its
#     modifiers applied (rigs, hooks, curves, text), armatures and lattices go
#   - every material becomes one Principled BSDF whose inputs are textures baked from the original
#     graph (Source/classroom/baked/), or constants when the bake is uniform (see BakeTarget)
#   - area lights become sphere lights, light node strengths and blackbody colours become plain
#     energy and colour; the window "portal" planes go, Blender's default sky (render_reference.py)
#     lights the room through the windows
#   - object ids for the per-object scores are per material (an object counts under its first one)
#   - no depth of field, 1280x720
#
# The bake: each material is baked on a unit plane at the origin whose UV, Generated and Object
# coordinates all span [0,1], so any procedural graph becomes a texture over UV space, node groups
# and all. Objects keep their own UVs (smart-projected when they have none). Inputs no plane can
# give are approximated: vertex colour attributes by their mean over the material's objects, Object
# Index / Random by the plane's. The result is a different, but well-defined scene: SeeD and Cycles
# both render it.
import bpy, bmesh, sys, os, math
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "Source", "classroom", "classroom.blend")
BAKED = os.path.join(HERE, "Source", "classroom", "baked")
DEFAULT_OUT = os.path.join(HERE, "classroom.blend")

RES_X, RES_Y = 1280, 720
BAKE_SAMPLES = 4
BAKE_MIN, BAKE_MAX = 512, 2048     # texture size: the largest image the graph reads, within these
UNIFORM = 1.0 / 255.0              # a bake whose channels vary less than this is a constant
DROP_MATERIALS = {"dayLight_portal"}   # emissive window planes standing in for the sky

DIFFUSE = {'ShaderNodeBsdfDiffuse', 'ShaderNodeBsdfTranslucent', 'ShaderNodeBsdfPrincipled'}
GLOSSY = {'ShaderNodeBsdfAnisotropic', 'ShaderNodeBsdfGlossy'}


def log(*a):
    print("CLASSROOM:", *a)


# ---------------------------------------------------------------- scene

def keep_main_scene():
    for s in list(bpy.data.scenes):
        if s.name != "_mainScene":
            bpy.data.scenes.remove(s)
    sc = bpy.data.scenes["_mainScene"]
    sc.name = "classroom"
    return sc


def rendered(o, vl):
    if o.name not in vl.objects or o.hide_render:
        return False
    return not any(c.hide_render for c in o.users_collection)


def remove(o):
    """Deletes an object, its children staying where they are."""
    for child in o.children:
        world = child.matrix_world.copy()
        child.parent = None
        child.matrix_world = world
    bpy.data.objects.remove(o)


def select(objects, vl):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:
        o.hide_set(False)
        o.hide_select = False
        o.select_set(True)
    vl.objects.active = objects[0] if objects else None


def realize_assets(sc, vl):
    for _ in range(4):      # assets nest collection instances
        instancers = [o for o in sc.objects if o.instance_type == 'COLLECTION' and o.instance_collection and rendered(o, vl)]
        if not instancers:
            break
        select(instancers, vl)
        bpy.ops.object.duplicates_make_real(use_base_parent=True, use_hierarchy=True)
        for o in instancers:
            o.instance_type = 'NONE'
    bpy.ops.object.make_local(type='ALL')


def to_meshes(sc, vl):
    for o in list(sc.objects):
        if not rendered(o, vl) and o.type != 'CAMERA':
            remove(o)
    for o in sc.objects:
        for m in getattr(o, "modifiers", []):
            if m.type == 'SUBSURF':
                m.levels = m.render_levels
    geometry = [o for o in sc.objects if o.type in ('MESH', 'CURVE', 'FONT', 'SURFACE', 'META')]
    select(geometry, vl)
    bpy.ops.object.convert(target='MESH')
    for o in list(sc.objects):
        if o.type in ('ARMATURE', 'LATTICE'):
            remove(o)
        elif o.type == 'MESH' and (not o.data.polygons or any(s.material and s.material.name in DROP_MATERIALS for s in o.material_slots)):
            remove(o)


def add_missing_uvs(sc, vl):
    bare = [o for o in sc.objects if o.type == 'MESH' and not o.data.uv_layers]
    for o in bare:
        o.data = o.data.copy() if o.data.users > 1 else o.data
    if not bare:
        return
    select(bare, vl)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(island_margin=0.01)
    bpy.ops.object.mode_set(mode='OBJECT')
    log("smart UVs on %d objects" % len(bare))


# ---------------------------------------------------------------- lights

# Wyman, Sloan, Shirley 2013, "Simple Analytic Approximations to the CIE XYZ Color Matching Functions"
def cie_xyz(nm):
    def g(x, mu, s1, s2):
        t = (x - mu) / (s1 if x < mu else s2)
        return math.exp(-0.5 * t * t)
    x = 1.056 * g(nm, 599.8, 37.9, 31.0) + 0.362 * g(nm, 442.0, 16.0, 26.7) - 0.065 * g(nm, 501.1, 20.4, 26.2)
    y = 0.821 * g(nm, 568.8, 46.9, 40.5) + 0.286 * g(nm, 530.9, 16.3, 31.1)
    z = 1.217 * g(nm, 437.0, 11.8, 36.0) + 0.681 * g(nm, 459.0, 26.0, 13.8)
    return x, y, z


def blackbody(kelvin):
    """Linear Rec.709 colour of a Planck radiator, brightest channel 1."""
    X = Y = Z = 0.0
    for nm in range(380, 781, 5):
        lam = nm * 1e-9
        b = 1.0 / (lam ** 5 * (math.exp(1.438777e-2 / (lam * kelvin)) - 1.0))
        x, y, z = cie_xyz(nm)
        X, Y, Z = X + b * x, Y + b * y, Z + b * z
    rgb = (3.2406 * X - 1.5372 * Y - 0.4986 * Z, -0.9689 * X + 1.8758 * Y + 0.0415 * Z, 0.0557 * X - 0.2040 * Y + 1.0570 * Z)
    rgb = [max(c, 0.0) for c in rgb]
    peak = max(rgb)
    return tuple(c / peak for c in rgb)


def plain_lights(sc):
    """Light nodes (strength, falloff, blackbody) folded into energy and colour; area lights as
    spheres of their short side, at twice the power: a sphere sends half its light backwards."""
    done = set()
    for o in [o for o in sc.objects if o.type == 'LIGHT']:
        light = o.data
        if light.name in done:     # lamps of one asset share their light
            continue
        done.add(light.name)
        strength, color = 1.0, tuple(light.color)
        nt = light.node_tree
        emission = next((n for n in nt.nodes if n.type == 'EMISSION'), None) if nt else None
        if emission:
            s = emission.inputs['Strength']
            strength = s.links[0].from_node.inputs['Strength'].default_value if s.is_linked else s.default_value
            c = emission.inputs['Color']
            if c.is_linked and c.links[0].from_node.type == 'BLACKBODY':
                color = blackbody(c.links[0].from_node.inputs['Temperature'].default_value)
            elif not c.is_linked:
                color = tuple(c.default_value)[:3]
            for inp in (s, c):
                for l in list(inp.links):
                    nt.links.remove(l)
            s.default_value = 1.0
            c.default_value = (1.0, 1.0, 1.0, 1.0)
        energy = light.energy * strength
        if light.type == 'AREA':
            short = min(light.size, light.size_y) if light.shape in ('RECTANGLE', 'ELLIPSE') else light.size
            light.type = 'POINT'
            light.shadow_soft_size = short * 0.5
            energy *= 2.0
        light.energy = energy
        light.color = color[:3]
        log("light %s %s %.2f W colour %.3f %.3f %.3f" % (o.name, light.type, energy, *light.color))
    # one light per object: assimp gives a glTF light shared by several nodes to only one of them
    for o in sc.objects:
        if o.type == 'LIGHT' and o.data.users > 1:
            o.data = o.data.copy()


# ---------------------------------------------------------------- material graph

def upstream(socket):
    """The output socket feeding an input, through reroutes; None when unlinked."""
    while socket.is_linked:
        out = socket.links[0].from_socket
        if out.node.type != 'REROUTE':
            return out
        socket = out.node.inputs[0]
    return None


def value(socket):
    """An input as a link source, a float or an RGB tuple."""
    src = upstream(socket)
    if src:
        return src
    v = socket.default_value
    return tuple(v)[:3] if hasattr(v, "__len__") else float(v)


def inline_groups(tree):
    """Copies every node group's nodes into the tree, as Ungroup does."""
    while True:
        group = next((n for n in tree.nodes if n.type == 'GROUP'), None)
        if not group:
            return
        inner = group.node_tree
        copies = {}
        for n in inner.nodes:
            if n.type in ('GROUP_INPUT', 'GROUP_OUTPUT', 'FRAME'):
                continue
            c = tree.nodes.new(n.bl_idname)
            for p in n.bl_rna.properties:
                if not p.is_readonly and p.identifier not in ('name', 'label', 'location', 'location_absolute', 'parent', 'select', 'width', 'height'):
                    try:
                        setattr(c, p.identifier, getattr(n, p.identifier))
                    except (AttributeError, TypeError):
                        pass
            for i, s in enumerate(n.inputs):
                if hasattr(s, "default_value"):
                    c.inputs[i].default_value = s.default_value
            copies[n.name] = c

        def index(sockets, s):
            return next(i for i, x in enumerate(sockets) if x.as_pointer() == s.as_pointer())

        for l in inner.links:
            fr, to = l.from_node, l.to_node
            if to.type == 'GROUP_OUTPUT':
                targets = [x.to_socket for x in group.outputs[index(to.inputs, l.to_socket)].links]
            else:
                targets = [copies[to.name].inputs[index(to.inputs, l.to_socket)]]
            for target in targets:
                if fr.type == 'GROUP_INPUT':
                    outer = group.inputs[index(fr.outputs, l.from_socket)]
                    if outer.is_linked:
                        tree.links.new(upstream(outer), target)
                    elif hasattr(target, "default_value"):
                        target.default_value = outer.default_value
                else:
                    tree.links.new(copies[fr.name].outputs[index(fr.outputs, l.from_socket)], target)
        tree.nodes.remove(group)


def is_link(v):
    return isinstance(v, bpy.types.NodeSocket)


def is_scalar(v):
    return isinstance(v, (float, int)) or (is_link(v) and v.type == 'VALUE')


class Expr:
    """Arithmetic on link sources and constants: nodes only where a link is involved."""

    def __init__(self, tree):
        self.tree = tree

    def node(self, kind, **props):
        n = self.tree.nodes.new(kind)
        for k, v in props.items():
            setattr(n, k, v)
        return n

    def set(self, inp, v):
        if isinstance(v, bpy.types.NodeSocket):
            self.tree.links.new(v, inp)
        elif isinstance(v, tuple) and len(inp.default_value) == 4:
            inp.default_value = (*v, 1.0)
        else:
            inp.default_value = v

    def math(self, op, a, b):
        if not isinstance(a, bpy.types.NodeSocket) and not isinstance(b, bpy.types.NodeSocket):
            return {'ADD': a + b, 'SUBTRACT': a - b, 'MULTIPLY': a * b, 'DIVIDE': a / b if b else 0.0,
                    'MINIMUM': min(a, b), 'POWER': a ** b}[op]
        n = self.node('ShaderNodeMath', operation=op)
        self.set(n.inputs[0], a)
        self.set(n.inputs[1], b)
        return n.outputs[0]

    def gray(self, c):
        if isinstance(c, tuple):
            return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
        if c.type == 'VALUE':
            return c
        n = self.node('ShaderNodeRGBToBW')
        self.set(n.inputs[0], c)
        return n.outputs[0]

    def scale(self, c, w):
        if is_scalar(c):
            return self.math('MULTIPLY', c, w)
        if isinstance(c, tuple) and not is_link(w):
            return tuple(x * w for x in c)
        n = self.node('ShaderNodeVectorMath', operation='SCALE')
        self.set(n.inputs[0], c)
        self.set(n.inputs['Scale'], w)
        return n.outputs[0]

    def add(self, a, b):
        if is_scalar(a) and is_scalar(b):
            return self.math('ADD', a, b)
        if isinstance(a, tuple) and isinstance(b, tuple):
            return tuple(x + y for x, y in zip(a, b))
        n = self.node('ShaderNodeVectorMath', operation='ADD')
        self.set(n.inputs[0], a)
        self.set(n.inputs[1], b)
        return n.outputs[0]

    def average(self, items):
        """Weighted average of (weight, value) pairs."""
        if len(items) == 1:
            return items[0][1]
        total, acc = 0.0, None
        for w, v in items:
            total = self.math('ADD', total, w)
            part = self.scale(v, w)
            acc = part if acc is None else self.add(acc, part)
        return self.scale(acc, self.math('DIVIDE', 1.0, total))

    def total(self, items):
        t = 0.0
        for w, _ in items:
            t = self.math('ADD', t, w)
        return t


def closures(expr, out, weight=1.0):
    """The BSDF leaves under a shader output with their weights, through Mix and Add shaders."""
    node = out.node
    if node.bl_idname == 'ShaderNodeMixShader':
        fac = value(node.inputs[0])
        leaves = []
        for inp, w in ((node.inputs[1], expr.math('SUBTRACT', 1.0, fac)), (node.inputs[2], fac)):
            src = upstream(inp)
            if src:
                leaves += closures(expr, src, expr.math('MULTIPLY', weight, w))
        return leaves
    if node.bl_idname == 'ShaderNodeAddShader':
        return [l for inp in node.inputs if upstream(inp) for l in closures(expr, upstream(inp), weight)]
    return [(node, weight)]


def principled_inputs(mat):
    """The bake material's tree is extended with one expression per Principled input. Returns
    {input: float | tuple | link source}, plus "normal" (a normal link source or None)."""
    tree = mat.node_tree
    inline_groups(tree)
    expr = Expr(tree)
    output = next((n for n in tree.nodes if n.type == 'OUTPUT_MATERIAL' and n.is_active_output), None)
    if output is None:
        output = tree.nodes.new('ShaderNodeOutputMaterial')
    surface = upstream(output.inputs['Surface'])
    leaves = closures(expr, surface) if surface else []

    def of(kinds):
        return [(w, n) for n, w in leaves if n.bl_idname in kinds]

    diffuse, glossy = of(DIFFUSE), of(GLOSSY)
    glass, emission = of({'ShaderNodeBsdfGlass'}), of({'ShaderNodeEmission'})
    transparent = of({'ShaderNodeBsdfTransparent'})
    known = DIFFUSE | GLOSSY | {'ShaderNodeBsdfGlass', 'ShaderNodeEmission', 'ShaderNodeBsdfTransparent'}
    for n, _ in leaves:
        if n.bl_idname not in known:
            log("  %s: %s read as diffuse" % (mat.name, n.bl_idname))
            diffuse.append((1.0, n))

    def color(n):
        return value(n.inputs['Base Color' if 'Base Color' in n.inputs else 'Color'])

    p = {"Metallic": 0.0, "Roughness": 1.0, "IOR": 1.5, "Base Color": (0.0, 0.0, 0.0),
         "Transmission Weight": 0.0, "Alpha": 1.0, "Emission Strength": 0.0}
    if diffuse:
        p["Base Color"] = expr.average([(w, color(n)) for w, n in diffuse])
        # The old Diffuse + Glossy mixes have no Fresnel: their glossy weight x colour is the
        # reflectance at every angle, read here as F0, whose IOR the Principled BSDF gets.
        f0 = 0.0
        if glossy:
            f0 = expr.math('DIVIDE', expr.total([(expr.math('MULTIPLY', w, expr.gray(color(n))), None) for w, n in glossy]),
                           expr.math('ADD', expr.total(diffuse), expr.total(glossy)))
            p["Roughness"] = expr.average([(w, value(n.inputs['Roughness'])) for w, n in glossy])
        root = expr.math('POWER', expr.math('MINIMUM', f0, 0.25), 0.5)
        p["IOR"] = expr.math('DIVIDE', expr.math('ADD', 1.0, root), expr.math('SUBTRACT', 1.0, root))
    elif glass:
        p["Base Color"] = expr.average([(w, color(n)) for w, n in glass])
        p["Roughness"] = expr.average([(w, value(n.inputs['Roughness'])) for w, n in glass])
        p["IOR"] = expr.average([(w, value(n.inputs['IOR'])) for w, n in glass])
        p["Transmission Weight"] = 1.0
    elif glossy:
        p["Base Color"] = expr.average([(w, color(n)) for w, n in glossy])
        p["Roughness"] = expr.average([(w, value(n.inputs['Roughness'])) for w, n in glossy])
        p["Metallic"] = 1.0
    if emission:
        p["Emission Color"] = expr.average([(w, color(n)) for w, n in emission])
        p["Emission Strength"] = max(n.inputs['Strength'].default_value for _, n in emission)
    if transparent:
        p["Alpha"] = expr.math('SUBTRACT', 1.0, expr.total(transparent))

    p["normal"] = next((upstream(n.inputs['Normal']) for n, _ in leaves if 'Normal' in n.inputs and upstream(n.inputs['Normal'])), None)
    p["displacement"] = upstream(output.inputs['Displacement']) if mat.displacement_method in ('BUMP', 'BOTH') else None
    return p


# ---------------------------------------------------------------- bake

class BakeTarget:
    """A unit plane in its own scene, where material graphs are baked over UV space."""

    def __init__(self):
        self.scene = bpy.data.scenes.new("Bake")
        cy = self.scene.cycles
        self.scene.render.engine = 'CYCLES'
        cy.samples = BAKE_SAMPLES
        cy.use_denoising = False
        use_gpu(self.scene)
        mesh = bpy.data.meshes.new("BakePlane")
        mesh.from_pydata([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)], [], [(0, 1, 2, 3)])
        mesh.uv_layers.new(name="UVMap")
        for loop, (u, v) in zip(mesh.uv_layers[0].data, ((0, 0), (1, 0), (1, 1), (0, 1))):
            loop.uv = (u, v)
        self.plane = bpy.data.objects.new("BakePlane", mesh)
        self.scene.collection.objects.link(self.plane)

    def prepare(self, mat, users):
        """The plane takes the material, and the mean of each colour attribute it reads."""
        mesh = self.plane.data
        mesh.materials.clear()
        mesh.materials.append(mat)
        for a in list(mesh.color_attributes):
            mesh.color_attributes.remove(a)
        for name in {n.attribute_name for n in mat.node_tree.nodes if n.type == 'ATTRIBUTE' and n.attribute_type == 'GEOMETRY'}:
            values = []
            for o in users:
                a = o.data.color_attributes.get(name)
                if a:
                    buf = np.empty(len(a.data) * 4, dtype=np.float32)
                    a.data.foreach_get("color", buf)
                    values.append(buf.reshape(-1, 4).mean(axis=0))
            mean = np.mean(values, axis=0) if values else np.ones(4)
            a = mesh.color_attributes.new(name, 'FLOAT_COLOR', 'POINT')
            for d in a.data:
                d.color = mean
        self.plane.pass_index = users[0].pass_index if users else 0

    def bake(self, mat, kind, size):
        """Bakes the plane's material (its active output) into a new float image; returns pixels."""
        image = bpy.data.images.new("bake", size, size, alpha=True, float_buffer=True)
        target = mat.node_tree.nodes.new('ShaderNodeTexImage')
        target.image = image
        mat.node_tree.nodes.active = target
        vl = self.scene.view_layers[0]
        with bpy.context.temp_override(scene=self.scene, view_layer=vl, active_object=self.plane,
                                       object=self.plane, selected_objects=[self.plane], selected_editable_objects=[self.plane]):
            self.plane.select_set(True, view_layer=vl)
            bpy.ops.object.bake(type=kind, normal_space='TANGENT', margin=0, use_clear=True)
        pixels = np.empty(size * size * 4, dtype=np.float32)
        image.pixels.foreach_get(pixels)
        mat.node_tree.nodes.remove(target)
        bpy.data.images.remove(image)
        return pixels.reshape(size, size, 4)


def bake_size(mat):
    sizes = [max(n.image.size) for n in mat.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image]
    return min(max(max(sizes, default=1024), BAKE_MIN), BAKE_MAX)


def linear_to_srgb(x):
    x = np.clip(x, 0.0, 1.0)
    return np.where(x <= 0.0031308, x * 12.92, 1.055 * np.power(x, 1.0 / 2.4) - 0.055)


def save_png(name, pixels, srgb):
    """pixels: linear RGBA; colour data is stored sRGB-encoded, the rest as is."""
    h, w = pixels.shape[:2]
    data = pixels.copy()
    if srgb:
        data[..., :3] = linear_to_srgb(data[..., :3])
    image = bpy.data.images.new(name, w, h, alpha=True)
    image.pixels.foreach_set(np.clip(data, 0.0, 1.0).ravel())
    image.filepath_raw = os.path.join(BAKED, name + ".png")
    image.file_format = 'PNG'
    image.save()
    image.colorspace_settings.name = 'sRGB' if srgb else 'Non-Color'
    return image


def convert_material(target, mat, users):
    """A Principled BSDF material equal to what the bakes of mat's graph give."""
    work = mat.copy()
    if work.node_tree is None:
        work.use_nodes = True
    p = principled_inputs(work)
    target.prepare(work, users)
    tree = work.node_tree
    output = tree.nodes.new('ShaderNodeOutputMaterial')
    output.is_active_output = True
    for n in tree.nodes:
        if n.type == 'OUTPUT_MATERIAL' and n != output:
            n.is_active_output = False
    if p["displacement"]:
        tree.links.new(p["displacement"], output.inputs['Displacement'])
    size = bake_size(mat)
    emit = tree.nodes.new('ShaderNodeEmission')
    tree.links.new(emit.outputs[0], output.inputs['Surface'])

    def baked(v, channels):
        """A constant stays; a link is baked, then kept as a constant when uniform."""
        if not isinstance(v, bpy.types.NodeSocket):
            return v
        tree.links.new(v, emit.inputs['Color'])
        px = target.bake(work, 'EMIT', size)[..., :channels]
        if np.all(px.max(axis=(0, 1)) - px.min(axis=(0, 1)) < UNIFORM):
            m = px.reshape(-1, channels).mean(axis=0)
            return tuple(float(x) for x in m) if channels == 3 else float(m[0])
        return px

    values = {k: baked(v, 3 if k in ("Base Color", "Emission Color") else 1)
              for k, v in p.items() if k not in ("normal", "displacement")}
    normal = None
    if p["normal"] or p["displacement"]:
        d = tree.nodes.new('ShaderNodeBsdfDiffuse')
        if p["normal"]:
            tree.links.new(p["normal"], d.inputs['Normal'])
        tree.links.new(d.outputs[0], output.inputs['Surface'])
        px = target.bake(work, 'NORMAL', size)[..., :3]
        if not np.all(px.max(axis=(0, 1)) - px.min(axis=(0, 1)) < UNIFORM):
            normal = px
    bpy.data.materials.remove(work)
    return build_principled(mat.name, values, normal)


def build_principled(name, values, normal):
    mat = bpy.data.materials.new(name)
    if mat.node_tree is None:
        mat.use_nodes = True
    tree = mat.node_tree
    bsdf = tree.nodes.get("Principled BSDF")
    out = tree.nodes.get("Material Output")
    for n in list(tree.nodes):
        if n not in (bsdf, out):
            tree.nodes.remove(n)

    def texture(image, socket, field):
        t = tree.nodes.new('ShaderNodeTexImage')
        t.image = image
        tree.links.new(t.outputs[field], socket)
        return t

    # Inputs SeeD has no texture for (IOR, transmission, emission strength) take their mean
    for k in ("IOR", "Transmission Weight", "Emission Strength"):
        if isinstance(values.get(k), np.ndarray):
            values[k] = float(values[k].mean())

    base, alpha = values["Base Color"], values["Alpha"]
    if isinstance(base, np.ndarray) or isinstance(alpha, np.ndarray):
        size = next(v.shape[0] for v in (base, alpha) if isinstance(v, np.ndarray))
        rgba = np.ones((size, size, 4), dtype=np.float32)
        rgba[..., :3] = base if isinstance(base, np.ndarray) else base
        rgba[..., 3] = alpha[..., 0] if isinstance(alpha, np.ndarray) else alpha
        t = texture(save_png(name + "_baseColor", rgba, True), bsdf.inputs['Base Color'], 'Color')
        if isinstance(alpha, np.ndarray):
            cut = tree.nodes.new('ShaderNodeMath')     # a cutout in Cycles too, as glTF MASK / SeeD alphaCutoff
            cut.operation = 'GREATER_THAN'
            cut.inputs[1].default_value = 0.5
            tree.links.new(t.outputs['Alpha'], cut.inputs[0])
            tree.links.new(cut.outputs[0], bsdf.inputs['Alpha'])
    else:
        bsdf.inputs['Base Color'].default_value = (*base, 1.0)
        bsdf.inputs['Alpha'].default_value = alpha

    for k, slot in (("Roughness", "roughness"), ("Metallic", "metalness")):
        v = values[k]
        if isinstance(v, np.ndarray):
            gray = np.ones((*v.shape[:2], 4), dtype=np.float32)
            gray[..., :3] = v[..., :1]
            texture(save_png(name + "_" + slot, gray, False), bsdf.inputs[k], 'Color')
        else:
            bsdf.inputs[k].default_value = v

    bsdf.inputs['IOR'].default_value = max(values["IOR"], 1.0)
    bsdf.inputs['Transmission Weight'].default_value = values["Transmission Weight"]
    bsdf.inputs['Emission Strength'].default_value = values["Emission Strength"]
    e = values.get("Emission Color")
    if isinstance(e, np.ndarray):
        rgba = np.ones((*e.shape[:2], 4), dtype=np.float32)
        rgba[..., :3] = e
        texture(save_png(name + "_emission", rgba, True), bsdf.inputs['Emission Color'], 'Color')
    elif e is not None:
        bsdf.inputs['Emission Color'].default_value = (*e, 1.0)

    if normal is not None:
        rgba = np.ones((*normal.shape[:2], 4), dtype=np.float32)
        rgba[..., :3] = normal
        nm = tree.nodes.new('ShaderNodeNormalMap')
        texture(save_png(name + "_normal", rgba, False), nm.inputs['Color'], 'Color')
        tree.links.new(nm.outputs[0], bsdf.inputs['Normal'])
    return mat


def convert_materials(sc):
    os.makedirs(BAKED, exist_ok=True)
    users = {}
    for o in sc.objects:
        if o.type == 'MESH':
            for s in o.material_slots:
                if s.material:
                    users.setdefault(s.material, []).append(o)
    target = BakeTarget()
    for i, (mat, objs) in enumerate(sorted(users.items(), key=lambda kv: kv[0].name)):
        log("material %d/%d %s (%d objects)" % (i + 1, len(users), mat.name, len(objs)))
        new = convert_material(target, mat, objs)
        for o in objs:
            for s in o.material_slots:
                if s.material == mat:
                    s.material = new
        name = mat.name
        bpy.data.materials.remove(mat)
        new.name = name
    bpy.data.objects.remove(target.plane)
    bpy.data.scenes.remove(target.scene)


def object_ids(sc):
    """One id per material: an object counts under its first one."""
    names = sorted({o.material_slots[0].material.name for o in sc.objects
                    if o.type == 'MESH' and o.material_slots and o.material_slots[0].material})
    for o in sc.objects:
        if o.type == 'MESH':
            m = o.material_slots[0].material if o.material_slots else None
            o.pass_index = names.index(m.name) + 1 if m else 0
            o["calib_group"] = m.name if m else "none"
    log("%d object ids" % len(names))


def use_gpu(sc):
    try:
        prefs = bpy.context.preferences.addons['cycles'].preferences
        for kind in ('OPTIX', 'CUDA'):
            try:
                prefs.compute_device_type = kind
            except TypeError:
                continue
            prefs.refresh_devices()
            if any(d.type == kind for d in prefs.devices):
                for d in prefs.devices:
                    d.use = (d.type == kind)
                sc.cycles.device = 'GPU'
                return
    except Exception as e:
        log("no GPU:", e)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out = os.path.abspath(argv[0]) if argv else DEFAULT_OUT
    bpy.ops.wm.open_mainfile(filepath=SOURCE)
    sc = keep_main_scene()
    vl = sc.view_layers[0]
    realize_assets(sc, vl)
    to_meshes(sc, vl)
    add_missing_uvs(sc, vl)
    plain_lights(sc)
    convert_materials(sc)
    object_ids(sc)
    for img in list(bpy.data.images):
        if img.users == 0:
            bpy.data.images.remove(img)
    sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = RES_X, RES_Y, 100
    sc.camera.data.dof.use_dof = False      # SeeD has none (and its focus object is not rendered)
    bpy.data.orphans_purge(do_recursive=True)
    bpy.ops.wm.save_as_mainfile(filepath=out, relative_remap=True)
    log("wrote", out, "-", sum(1 for o in sc.objects if o.type == 'MESH'), "meshes,",
        len(bpy.data.materials), "materials")


main()
