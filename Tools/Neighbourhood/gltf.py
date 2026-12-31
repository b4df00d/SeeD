# Mesh building and glTF writing. Metres, Y up, right-handed, counter-clockwise front faces.
import contextlib, json, math, os
import numpy as np

UP = np.array([0.0, 1.0, 0.0])


def look(position, target):
    """The transform of a node whose -Z looks at the target."""
    d = [b - a for a, b in zip(position, target)]
    yaw, pitch = math.atan2(-d[0], -d[2]), math.atan2(d[1], math.hypot(d[0], d[2]))
    cy, sy, cp, sp = math.cos(yaw / 2), math.sin(yaw / 2), math.cos(pitch / 2), math.sin(pitch / 2)
    return {"translation": [float(v) for v in position], "rotation": [cy * sp, sy * cp, -sy * sp, cy * cp]}


def vec(*p):
    return np.array(p, float)


def unit(v):
    length = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return np.asarray(v) / length if length > 1e-12 else np.array(UP)


def cross(a, b):
    """np.cross is slow on single vectors."""
    ax, ay, az = float(a[0]), float(a[1]), float(a[2])
    bx, by, bz = float(b[0]), float(b[1]), float(b[2])
    return np.array([ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx])


def yaw_matrix(yaw):
    c, s = math.cos(yaw), math.sin(yaw)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


SHARED = "shared:Neighbourhood/"        # SeeD keeps one mesh for such a name, whichever scene it is imported from


class Mesh:
    """Triangles per material. Without explicit UVs a face is mapped from its position, in metres:
    the material's tile size scales it."""

    def __init__(self, name):
        self.name = name
        self.prop = False   # the same in every scene, see world.shared
        self.parts = {}     # material -> [positions, normals, tangents, uvs, indices]

    def _part(self, material):
        return self.parts.setdefault(material, [[], [], [], [], []])

    def face(self, material, points, uv=None, normals=None, grain=None):
        """Convex polygon, counter-clockwise from outside. grain: the direction the texture's U follows."""
        points = [np.asarray(p, float) for p in points]
        n = np.zeros(3)
        for i in range(1, len(points) - 1):
            n += cross(points[i] - points[0], points[i + 1] - points[0])
        if n @ n < 1e-20:
            return
        n = unit(n)
        if grain is not None:
            t = np.asarray(grain, float) - n * np.dot(grain, n)
            t = unit(t) if np.linalg.norm(t) > 1e-3 else unit(cross(n, [0.3, 0.5, 0.8]))
        elif abs(n[1]) > 0.999:
            t = vec(1, 0, 0)
        else:
            t = unit(cross(UP, n))
        b = cross(n, t)
        pos, nor, tan, tex, idx = self._part(material)
        base = len(pos)
        for i, p in enumerate(points):
            pos.append(p)
            nor.append(n if normals is None else normals[i])
            tan.append((t[0], t[1], t[2], 1.0))
            tex.append((p @ t, -(p @ b)) if uv is None else uv[i])
        for i in range(1, len(points) - 1):
            idx += (base, base + i, base + i + 1)

    def grid(self, material, points, uv=None, closed=False, normals=None):
        """Smooth surface through a [rows][columns] array of points, counter-clockwise along (column, row)."""
        P = np.asarray(points, float)
        rows, cols = P.shape[:2]
        if closed:
            du = np.roll(P, -1, 1) - np.roll(P, 1, 1)
        else:
            du = np.gradient(P, axis=1)
        dv = np.gradient(P, axis=0)
        N = np.cross(du, dv)
        length = np.linalg.norm(N, axis=2, keepdims=True)
        # a pole's normal comes from the row next to it
        for r, inner in ((0, 1), (rows - 1, rows - 2)):
            if length[r].max() < 1e-9:
                N[r] = N[inner]
        N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12)
        if normals is not None:
            N = np.asarray(normals, float)
        T = du / np.maximum(np.linalg.norm(du, axis=2, keepdims=True), 1e-12)
        if closed:
            P, N, T = (np.concatenate([a, a[:, :1]], 1) for a in (P, N, T))
            cols += 1
        if uv is None:
            u = np.concatenate([np.zeros((rows, 1)), np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=2), 1)], 1)
            u = np.broadcast_to(u[np.argmax(u[:, -1])], (rows, cols))
            v = np.concatenate([np.zeros((1, cols)), np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=2), 0)], 0)
            v = np.broadcast_to(v.mean(1, keepdims=True), (rows, cols))
            uv = np.stack([u, -v], 2)
        pos, nor, tan, tex, idx = self._part(material)
        base = len(pos)
        pos.extend(P.reshape(-1, 3))
        nor.extend(N.reshape(-1, 3))
        tan.extend(np.concatenate([T, np.ones((rows, cols, 1))], 2).reshape(-1, 4))
        tex.extend(np.asarray(uv, float).reshape(-1, 2))
        for r in range(rows - 1):
            for c in range(cols - 1):
                a = base + r * cols + c
                idx += (a, a + 1, a + cols + 1, a, a + cols + 1, a + cols)

    def surface(self, material, x, z, height, keep):
        """The cells of a ground grid whose `keep` is set. x, z: 1D; height, keep: [z][x]."""
        X, Z = np.meshgrid(x, z)
        dz, dx = np.gradient(height, z, x)
        N = np.stack([-dx, np.ones_like(dx), -dz], 2)
        N /= np.linalg.norm(N, axis=2, keepdims=True)
        rows, cols = np.nonzero(keep)
        w = len(x)
        a = rows * w + cols
        cells = np.stack([a, a + w, a + w + 1, a, a + w + 1, a + 1], 1)
        used, index = np.unique(cells, return_inverse=True)
        pos, nor, tan, tex, idx = self._part(material)
        idx.extend((index.ravel() + len(pos)).tolist())
        pos.extend(np.stack([X, height, Z], 2).reshape(-1, 3)[used])
        nor.extend(N.reshape(-1, 3)[used])
        tan.extend(np.tile([1.0, 0, 0, 1], (len(used), 1)))
        tex.extend(np.stack([X, Z], 2).reshape(-1, 2)[used])

    def box(self, material, lo, hi, grain=None, skip=""):
        """skip: faces left out, among x X y Y z Z (lower case is the low side)."""
        x, y, z = np.minimum(lo, hi)
        X, Y, Z = np.maximum(lo, hi)
        if grain is None:
            grain = np.eye(3)[int(np.argmax([X - x, Y - y, Z - z]))]
        faces = {
            "x": [(x, y, z), (x, y, Z), (x, Y, Z), (x, Y, z)], "X": [(X, y, Z), (X, y, z), (X, Y, z), (X, Y, Z)],
            "y": [(x, y, z), (X, y, z), (X, y, Z), (x, y, Z)], "Y": [(x, Y, Z), (X, Y, Z), (X, Y, z), (x, Y, z)],
            "z": [(X, y, z), (x, y, z), (x, Y, z), (X, Y, z)], "Z": [(x, y, Z), (X, y, Z), (X, Y, Z), (x, Y, Z)]}
        for key, points in faces.items():
            if key not in skip:
                self.face(material, points, grain=grain)

    def beam(self, material, a, b, width, height=None):
        """A box from a to b."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        w, h = width / 2, (height or width) / 2
        d = unit(b - a)
        side = unit(np.cross(UP, d)) if abs(d[1]) < 0.99 else vec(1, 0, 0)
        top = np.cross(d, side)
        ring = [side * w - top * h, side * w + top * h, -side * w + top * h, -side * w - top * h]
        for i in range(4):
            p, q = ring[i], ring[(i + 1) % 4]
            self.face(material, [a + q, a + p, b + p, b + q][::-1], grain=d)
        self.face(material, [a + r for r in ring][::-1], grain=side)
        self.face(material, [b + r for r in ring], grain=side)

    def tube(self, material, path, radius, sides=8, caps=True, grain=False):
        """grain: the texture's U follows the path, for wood."""
        path = [np.asarray(p, float) for p in path]
        radii = [radius] * len(path) if np.isscalar(radius) else list(radius)
        rings = []
        side = None
        for i, p in enumerate(path):
            d = unit(path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)])
            if side is None:
                side = unit(np.cross(d, [0.31, 0.12, 0.94] if abs(d[2]) < 0.9 else [0.94, 0.12, 0.31]))
            side = unit(side - d * (side @ d))
            other = np.cross(d, side)
            angles = [2 * math.pi * k / sides for k in range(sides)]
            rings.append([p + (side * math.cos(a) + other * math.sin(a)) * radii[i] for a in angles])
        uv = None
        if grain:
            along = np.concatenate([[0], np.cumsum([np.linalg.norm(b - a) for a, b in zip(path, path[1:])])])
            uv = [[(t, 2 * math.pi * max(radii) * k / sides) for k in range(sides + 1)] for t in along]
        self.grid(material, rings, uv, closed=True)
        if caps:
            self.face(material, rings[0][::-1])
            self.face(material, rings[-1])

    def cylinder(self, material, base, radius, height, sides=16, top_radius=None):
        base = np.asarray(base, float)
        self.tube(material, [base, base + UP * height], [radius, radius if top_radius is None else top_radius], sides)

    def lathe(self, material, profile, sides=20):
        """profile: (radius, height) going up the outside."""
        angles = [-2 * math.pi * k / sides for k in range(sides)]
        self.grid(material, [[(r * math.cos(a), y, r * math.sin(a)) for a in angles] for r, y in profile], closed=True)

    def lathe_at(self, material, centre, profile, sides=20):
        with self.at(*centre):
            self.lathe(material, profile, sides)

    def sphere(self, material, centre, radius, sides=14):
        radius = [radius] * 3 if np.isscalar(radius) else radius
        with self.at(*centre, scale=radius):
            self.lathe(material, [(math.sin(a), -math.cos(a)) for a in np.linspace(0, math.pi, sides // 2 + 2)], sides)

    @contextlib.contextmanager
    def at(self, x=0.0, y=0.0, z=0.0, yaw=0.0, pitch=0.0, roll=0.0, scale=1.0):
        """Everything added inside is placed there: scaled, rolled about Z, pitched about X, turned about Y."""
        before = {m: len(p[0]) for m, p in self.parts.items()}
        yield self
        cx, sx, cz, sz = math.cos(pitch), math.sin(pitch), math.cos(roll), math.sin(roll)
        R = yaw_matrix(yaw) @ np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]) @ np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
        S = np.array([scale] * 3 if np.isscalar(scale) else scale, float)
        for m, (pos, nor, tan, _, _) in self.parts.items():
            first = before.get(m, 0)
            if first == len(pos):
                continue
            pos[first:] = np.asarray(pos[first:]) * S @ R.T + [x, y, z]
            n = np.asarray(nor[first:]) / S
            nor[first:] = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12) @ R.T
            t = np.asarray(tan[first:], float)
            t[:, :3] = t[:, :3] * S
            t[:, :3] = t[:, :3] / np.maximum(np.linalg.norm(t[:, :3], axis=1, keepdims=True), 1e-12) @ R.T
            tan[first:] = t

    def lengthen(self, by):
        """Its two halves pulled apart along X: what was round becomes long, straight in between."""
        for part in self.parts.values():
            pos = np.asarray(part[0], float)
            part[0] = list(pos + np.outer(np.where(np.abs(pos[:, 0]) < 1e-6, 0, np.sign(pos[:, 0])), [by, 0, 0]))
        return self

    def mirror_x(self):
        for part in self.parts.values():
            for k in (0, 1):
                part[k] = list(np.asarray(part[k]) * [-1, 1, 1])
            part[2] = list(np.asarray(part[2], float) * [-1, 1, 1, -1])
            part[4] = list(np.asarray(part[4]).reshape(-1, 3)[:, ::-1].ravel())
        return self

    def merge(self, other):
        for material, (*arrays, idx) in other.parts.items():
            part = self._part(material)
            part[4] += (np.asarray(idx) + len(part[0])).tolist()
            for mine, theirs in zip(part, arrays):
                mine.extend(theirs)

    def stamp(self, other, x, y, z, yaw=0.0, scale=1.0, pitch=0.0, roll=0.0):
        """A copy of another mesh, there for good: cheaper to draw than one more object."""
        with self.at(x, y, z, yaw, pitch, roll, scale):
            self.merge(other)

    def pieces(self, cell):
        """Cut on a grid of cell metres: (piece around its own middle, that middle)."""
        found = {}
        for material, (*arrays, idx) in self.parts.items():
            arrays, corners = [np.asarray(a, float) for a in arrays], np.asarray(idx).reshape(-1, 3)
            pos = arrays[0]
            squares, which = np.unique(np.floor(pos[corners].mean(1)[:, ::2] / cell).astype(int), axis=0, return_inverse=True)
            for k, square in enumerate(squares):
                used, renamed = np.unique(corners[which.ravel() == k], return_inverse=True)
                middle = np.array([(square[0] + 0.5) * cell, 0, (square[1] + 0.5) * cell])
                piece, _ = found.setdefault(tuple(square), (Mesh("%s_%d" % (self.name, len(found))), middle))
                piece.parts[material] = [pos[used] - middle, *(a[used] for a in arrays[1:]), renamed.ravel()]
        return found.values()

    def triangles(self):
        return sum(len(p[4]) // 3 for p in self.parts.values())


def turned(yaw, up=UP):
    """Quaternion: turned about Y, then tilted so that Y points along up."""
    x, y, z = unit(np.asarray(up, float))
    tilt = np.array([z, 0, -x, 1 + y])      # from UP to up, the shortest way
    tilt /= np.linalg.norm(tilt)
    s, c = math.sin(yaw / 2), math.cos(yaw / 2)
    tx, _, tz, tw = tilt
    return [float(v) for v in (tx * c - tz * s, tw * s, tz * c + tx * s, tw * c)]


class Scene:
    def __init__(self, name, materials):
        self.name, self.materials = name, materials     # material name -> definition, see materials.py
        self.bin = bytearray()
        self.views, self.accessors, self.meshes, self.index = [], [], [], {}
        self.nodes = [{"name": name, "children": []}]
        self.groups, self.lights, self.triangles = {}, [], 0

    def _accessor(self, array, kind, component, bounds=False):
        data = array.tobytes()
        self.views.append({"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(data)})
        self.bin += data
        a = {"bufferView": len(self.views) - 1, "componentType": component, "count": len(array), "type": kind}
        if bounds:
            a["min"], a["max"] = array.min(0).tolist(), array.max(0).tolist()
        self.accessors.append(a)
        return len(self.accessors) - 1

    def _mesh(self, mesh):
        if mesh.name in self.index:
            return self.index[mesh.name]
        names = list(self.materials)
        primitives = []
        for material, (pos, nor, tan, tex, idx) in mesh.parts.items():
            tile = self.materials[material].get("tile", 1.0)
            primitives.append({"attributes": {
                "POSITION": self._accessor(np.asarray(pos, "<f4"), "VEC3", 5126, True),
                "NORMAL": self._accessor(np.asarray(nor, "<f4"), "VEC3", 5126),
                "TANGENT": self._accessor(np.asarray(tan, "<f4"), "VEC4", 5126),
                "TEXCOORD_0": self._accessor(np.asarray(tex, "<f4") / np.float32(tile), "VEC2", 5126)},
                "indices": self._accessor(np.asarray(idx, "<u4"), "SCALAR", 5125), "material": names.index(material)})
        self.meshes.append({"name": SHARED * mesh.prop + mesh.name, "primitives": primitives})
        self.index[mesh.name] = len(self.meshes) - 1
        return self.index[mesh.name]

    def group(self, name):
        if name not in self.groups:
            self.nodes.append({"name": name, "children": []})
            self.nodes[0]["children"].append(len(self.nodes) - 1)
            self.groups[name] = self.nodes[-1]
        return self.groups[name]

    def node(self, siblings, name, components="", **fields):
        """components: what SeeD adds to the node, as text: "[Component]\nmember = value ..."."""
        if components:
            fields["extras"] = {"seed_components": components}
        self.nodes.append({"name": "%s_%d" % (name, len(self.nodes)), **fields})
        siblings.append(len(self.nodes) - 1)
        return self.nodes[-1]

    def add(self, group, mesh, x=0.0, y=0.0, z=0.0, yaw=0.0, scale=1.0, up=UP, components=""):
        """up: the normal of the ground it lies on, straight up for what stands."""
        self.triangles += mesh.triangles()
        return self.node(self.group(group)["children"], mesh.name, components, mesh=self._mesh(mesh), translation=[float(x), float(y), float(z)],
                         rotation=turned(yaw, up), scale=[float(s) for s in ([scale] * 3 if np.isscalar(scale) else scale)])

    def spread(self, group, mesh, cell=20.0):
        """What lies all over the place, modelled where it is: in pieces, for the engine to skip the far ones."""
        for piece, middle in mesh.pieces(cell):
            self.add(group, piece, *middle)

    def add_loose(self, group, mesh, components, x, y, z, yaw=0.0, up=UP, hull=None):
        """A body the cars push around. Its mesh hangs under it: SeeD makes an entity per material. hull: a simple convex mesh to hit."""
        self.triangles += mesh.triangles()
        body = self.node(self.group(group)["children"], mesh.name, components, translation=[float(x), float(y), float(z)], rotation=turned(yaw, up), children=[])
        self.node(body["children"], mesh.name, mesh=self._mesh(mesh))
        if hull:
            self.node(body["children"], hull.name, "[CollisionShape]\nshapeType = 4\nconvexRadius = 0.004\n[Instance]\nhidden = 1", mesh=self._mesh(hull))

    def sun(self, direction, watts, color):
        self.lights.append({"name": "Sun", "type": "directional", "intensity": watts * 683.0, "color": color})
        self.nodes.append({"name": "Sun", **look((0, 60, 0), np.add((0, 60, 0), direction)),
                           "extensions": {"KHR_lights_punctual": {"light": 0}}, "extras": {"seed_angular_radius": 0.00475}})
        self.nodes[0]["children"].append(len(self.nodes) - 1)

    def write(self, folder):
        os.makedirs(folder, exist_ok=True)
        images, materials = [], []

        def texture(file):
            if file not in images:
                images.append(file)
            return {"index": images.index(file)}

        for name, m in self.materials.items():
            pbr = {"baseColorFactor": [*m.get("color", (1, 1, 1)), 1], "metallicFactor": m.get("metal", 0.0), "roughnessFactor": m.get("rough", 0.8)}
            out = {"name": name, "pbrMetallicRoughness": pbr, "extensions": {}}
            if "specular" in m:
                out["extensions"]["KHR_materials_specular"] = {"specularFactor": m["specular"]}
            if "coat" in m:
                out["extensions"]["KHR_materials_clearcoat"] = {"clearcoatFactor": 1.0, "clearcoatRoughnessFactor": m["coat"]}
            if "transmission" in m and "through" not in m:
                out["extensions"]["KHR_materials_transmission"] = {"transmissionFactor": m["transmission"]}
            if "through" in m:              # a leaf: some light crosses it, tinted
                out["extensions"]["KHR_materials_transmission"] = {"transmissionFactor": m.get("transmission", 0.45)}
                out["extensions"]["KHR_materials_volume"] = {"attenuationColor": list(m["through"]), "attenuationDistance": 1.0}
            if "glow" in m:                 # radiance of a lit surface
                out["emissiveFactor"] = list(m.get("glow_color", (1, 1, 1)))
                out["extensions"]["KHR_materials_emissive_strength"] = {"emissiveStrength": m["glow"]}
            if "map" in m:
                pbr["baseColorTexture"] = texture(m["map"] + ".png")
            if "bump" in m:
                out["normalTexture"] = texture(m["bump"] + "_n.png")
            if m.get("cutout"):
                out.update(alphaMode="MASK", alphaCutoff=0.5, doubleSided=True)
            if m.get("two_sided"):
                out["doubleSided"] = True
            materials.append(out)
        decals = [name for name, m in self.materials.items() if m.get("decal")]
        haze = ["%s %d" % (name, m["haze"]) for name, m in self.materials.items() if "haze" in m]
        self.nodes[0]["extras"] = {"seed_no_ray_tracing": " ".join(decals), "seed_haze_layers": " ".join(haze)}
        gltf = {"asset": {"version": "2.0", "generator": "SeeD Tools/Neighbourhood"}, "extensionsUsed": ["KHR_lights_punctual", "KHR_materials_specular", "KHR_materials_clearcoat", "KHR_materials_transmission", "KHR_materials_volume", "KHR_materials_emissive_strength"],
                "extensions": {"KHR_lights_punctual": {"lights": self.lights}},
                "scene": 0, "scenes": [{"nodes": [0]}], "nodes": self.nodes, "meshes": self.meshes,
                "accessors": self.accessors, "bufferViews": self.views, "materials": materials,
                "samplers": [{}], "images": [{"uri": f} for f in images], "textures": [{"source": i, "sampler": 0} for i in range(len(images))],
                "buffers": [{"uri": self.name + ".bin", "byteLength": len(self.bin)}]}
        with open(os.path.join(folder, self.name + ".bin"), "wb") as f:
            f.write(self.bin)
        with open(os.path.join(folder, self.name + ".gltf"), "w") as f:
            json.dump(gltf, f)
