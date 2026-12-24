# Generates the culling test scenes (Source\<name>\<name>.gltf). No dependency, always the same output.
#
#   python Tools\Culling\make_scenes.py
#
# city    street level between buildings: strong occluders, most of the scene hidden
# rooms   closed rooms with doorways: walls touching what they hide
# far     a wall 300 m away with objects a few metres behind it: depth precision
# forest  thin trunks and crowns: porous occluders, the hard case
# dense   a few very detailed meshes: clusters hidden by their own mesh and its neighbours
# open    nothing hides anything: the cost of the test when it cannot win
import json, math, os, random, struct

HERE = os.path.dirname(os.path.abspath(__file__))


class Scene:
    def __init__(self, name):
        self.name = name
        self.random = random.Random(name)
        self.bin = bytearray()
        self.views, self.accessors, self.meshes, self.nodes, self.lights = [], [], [], [], []

    def accessor(self, values, width, component, kind, bounds=False):
        data = struct.pack("<%d%s" % (len(values), "I" if component == 5125 else "f"), *values)
        self.views.append({"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(data)})
        self.bin += data
        a = {"bufferView": len(self.views) - 1, "componentType": component, "count": len(values) // width, "type": kind}
        if bounds:
            a["min"] = [min(values[i::width]) for i in range(width)]
            a["max"] = [max(values[i::width]) for i in range(width)]
        self.accessors.append(a)
        return len(self.accessors) - 1

    def mesh(self, name, geometry):
        positions, normals, uvs, indices = geometry
        self.meshes.append({"name": name, "primitives": [{
            "attributes": {
                "POSITION": self.accessor(positions, 3, 5126, "VEC3", True),
                "NORMAL": self.accessor(normals, 3, 5126, "VEC3"),
                "TEXCOORD_0": self.accessor(uvs, 2, 5126, "VEC2")},
            "indices": self.accessor(indices, 1, 5125, "SCALAR"), "material": 0}]})
        return len(self.meshes) - 1

    def add(self, mesh, position, scale=1.0, yaw=0.0):
        scale = [scale] * 3 if isinstance(scale, (int, float)) else list(scale)
        self.nodes.append({"name": "n%d" % len(self.nodes), "mesh": mesh, "translation": list(position),
                           "scale": scale, "rotation": [0, math.sin(yaw / 2), 0, math.cos(yaw / 2)]})

    # yaw 0 looks along -Z, positive turns left; pitch positive looks up
    def look(self, name, position, yaw, pitch, **what):
        cy, sy, cp, sp = math.cos(yaw / 2), math.sin(yaw / 2), math.cos(pitch / 2), math.sin(pitch / 2)
        self.nodes.append({"name": name, "translation": list(position),
                           "rotation": [cy * sp, sy * cp, -sy * sp, cy * cp], **what})

    def camera(self, position, yaw=0.0, pitch=0.0):
        self.look("camera", position, yaw, pitch, camera=0)

    # Only there to look at the scenes: the bench compares geometry.
    def light(self, kind, intensity, position=(0, 0, 0), yaw=0.0, pitch=0.0):
        name = "light%d" % len(self.lights)
        self.lights.append({"name": name, "type": kind, "intensity": intensity})
        self.look(name, position, yaw, pitch, extensions={"KHR_lights_punctual": {"light": len(self.lights) - 1}})

    def sun(self):
        self.light("directional", 3400, yaw=math.radians(35), pitch=math.radians(-50))

    def write(self):
        folder = os.path.join(HERE, "Source", self.name)
        os.makedirs(folder, exist_ok=True)
        gltf = {
            "asset": {"version": "2.0"}, "extensionsUsed": ["KHR_lights_punctual"],
            "extensions": {"KHR_lights_punctual": {"lights": self.lights}}, "scene": 0, "scenes": [{"nodes": list(range(len(self.nodes)))}],
            "nodes": self.nodes, "meshes": self.meshes, "accessors": self.accessors, "bufferViews": self.views,
            "materials": [{"name": "grey", "pbrMetallicRoughness": {"baseColorFactor": [0.5, 0.5, 0.5, 1], "metallicFactor": 0, "roughnessFactor": 1}}],
            "cameras": [{"name": "camera", "type": "perspective",
                         "perspective": {"aspectRatio": 16 / 9, "yfov": math.radians(60), "znear": 0.1, "zfar": 5000}}],
            "buffers": [{"uri": self.name + ".bin", "byteLength": len(self.bin)}]}
        with open(os.path.join(folder, self.name + ".bin"), "wb") as f:
            f.write(self.bin)
        with open(os.path.join(folder, self.name + ".gltf"), "w") as f:
            json.dump(gltf, f)
        print("%-8s %6d nodes, %d meshes, %.1f MB" % (self.name, len(self.nodes), len(self.meshes), len(self.bin) / 1e6))


# A (columns x rows) grid of point(u, v) -> position, normal; counter-clockwise seen from the normal.
def grid(columns, rows, point, geometry=None):
    positions, normals, uvs, indices = geometry or ([], [], [], [])
    base = len(positions) // 3
    for r in range(rows + 1):
        for c in range(columns + 1):
            p, n = point(c / columns, r / rows)
            positions += p
            normals += n
            uvs += (c / columns, r / rows)
    for r in range(rows):
        for c in range(columns):
            a = base + r * (columns + 1) + c
            b, d = a + 1, a + columns + 1
            indices += (a, b, d + 1, a, d + 1, d)
    return positions, normals, uvs, indices


# Unit cube centred on the origin, every face cut in cells x cells quads.
def box(cells):
    geometry = ([], [], [], [])
    for axis in range(3):
        for side in (-1, 1):
            u, v = (axis + 1) % 3, (axis + 2) % 3
            def point(s, t, axis=axis, side=side, u=u, v=v):
                p, n = [0, 0, 0], [0, 0, 0]
                p[axis], n[axis] = side * 0.5, side
                p[u], p[v] = (s - 0.5) * side, t - 0.5
                return p, n
            grid(cells, cells, point, geometry)
    return geometry


def sphere(columns, rows):
    def point(u, v):
        a, b = -2 * math.pi * u, math.pi * v
        n = [math.sin(b) * math.cos(a), math.cos(b), math.sin(b) * math.sin(a)]
        return n, n
    positions, normals, uvs, indices = grid(columns, rows, point)
    return positions, normals, uvs, [i for t in range(0, len(indices), 3) for i in (indices[t], indices[t + 2], indices[t + 1])]


def cylinder(columns, rows):
    def point(u, v):
        a = -2 * math.pi * u
        n = [math.cos(a), 0, math.sin(a)]
        return [n[0], v, n[2]], n
    return grid(columns, rows, point)


# Torus knot (2, 3), radius ~1
def knot(columns, rows):
    def centre(t):
        r = 0.6 + 0.25 * math.cos(3 * t)
        return [r * math.cos(2 * t), 0.35 * math.sin(3 * t), r * math.sin(2 * t)]

    def normalize(a):
        l = math.sqrt(sum(x * x for x in a))
        return [x / l for x in a]

    def cross(a, b):
        return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]

    def point(u, v):
        t, a = 2 * math.pi * u, 2 * math.pi * v
        c, d = centre(t), centre(t + 0.001)
        tangent = normalize([d[i] - c[i] for i in range(3)])
        side = normalize(cross(tangent, [0, 1, 0]))
        up = cross(side, tangent)
        n = [side[i] * math.cos(a) + up[i] * math.sin(a) for i in range(3)]
        return [c[i] + 0.15 * n[i] for i in range(3)], n
    return grid(columns, rows, point)


def city():
    s = Scene("city")
    building, ground = s.mesh("building", box(24)), s.mesh("ground", box(64))
    ball, detail = s.mesh("ball", sphere(48, 24)), s.mesh("detail", knot(200, 16))
    s.add(ground, (0, -0.5, 0), (1000, 1, 1000))
    pitch, half = 22, 16
    for x in range(-half, half):
        for z in range(-half, half):
            cx, cz = (x + 0.5) * pitch, (z + 0.5) * pitch
            height = s.random.uniform(8, 40)
            s.add(building, (cx, height / 2, cz), (14, height, 14))
            for _ in range(8):  # props on the pavement around the building
                a, b = s.random.uniform(-8.5, 8.5), s.random.choice((-8.5, 8.5))
                px, pz = (a, b) if s.random.random() < 0.5 else (b, a)
                s.add(s.random.choice((ball, detail)), (cx + px, 0.7, cz + pz), s.random.uniform(0.3, 0.7), s.random.uniform(0, 6.28))
    s.sun()
    s.camera((0, 1.7, 150), math.radians(8))
    s.write()


def rooms():
    s = Scene("rooms")
    wall, slab = s.mesh("wall", box(12)), s.mesh("slab", box(48))
    ball, detail = s.mesh("ball", sphere(48, 24)), s.mesh("detail", knot(200, 16))
    size, height, count = 6, 3, 14
    total = size * count
    s.add(slab, (0, -0.1, 0), (total, 0.2, total))
    s.add(slab, (0, height + 0.1, 0), (total, 0.2, total))
    origin = -total / 2
    for i in range(count + 1):
        for j in range(count):
            along, line = origin + (j + 0.5) * size, origin + i * size
            for turned in (False, True):
                def put(offset, y, length, h):
                    p = (along + offset, y, line) if not turned else (line, y, along + offset)
                    s.add(wall, p, (length, h, 0.2) if not turned else (0.2, h, length))
                if i in (0, count):
                    put(0, height / 2, size, height)
                else:  # a 1 m doorway, not aligned from one wall to the next
                    door = s.random.uniform(-1.8, 1.8)
                    left, right = door - 0.5 + size / 2, size / 2 - door - 0.5
                    put(-size / 2 + left / 2, height / 2, left, height)
                    put(size / 2 - right / 2, height / 2, right, height)
                    put(door, height - 0.4, 1, 0.8)
    for x in range(count):
        for z in range(count):
            for _ in range(12):
                s.add(s.random.choice((ball, detail)),
                      (origin + (x + s.random.uniform(0.1, 0.9)) * size, s.random.uniform(0.3, 2.5), origin + (z + s.random.uniform(0.1, 0.9)) * size),
                      s.random.uniform(0.15, 0.4), s.random.uniform(0, 6.28))
    for x in range(-1, 2):  # a lamp in the camera's room and those around it
        for z in range(-1, 2):
            s.light("point", 1500, (3 + x * size, 2.7, 3 + z * size))
    s.camera((3, 1.6, 4), math.radians(20))
    s.write()


def far():
    s = Scene("far")
    wall, ball = s.mesh("wall", box(48)), s.mesh("ball", sphere(48, 24))
    s.add(wall, (0, -0.5, 0), (2000, 1, 2000))
    s.add(wall, (0, 40, -300), (500, 80, 1))
    for _ in range(3000):
        s.add(ball, (s.random.uniform(-230, 230), s.random.uniform(3, 75), -300 - s.random.uniform(4, 60)), s.random.uniform(1, 2.5))
    s.sun()
    s.camera((0, 20, 0))
    s.write()


def forest():
    s = Scene("forest")
    ground, trunk, crown = s.mesh("ground", box(64)), s.mesh("trunk", cylinder(24, 24)), s.mesh("crown", sphere(48, 24))
    s.add(ground, (0, -0.5, 0), (400, 1, 400))
    for _ in range(5000):
        x, z = s.random.uniform(-150, 150), s.random.uniform(-150, 150)
        if math.hypot(x, z - 100) < 3:
            continue
        r = s.random.uniform(0.2, 0.5)
        s.add(trunk, (x, 0, z), (r, 6, r))
        s.add(crown, (x, 7, z), (s.random.uniform(1.2, 2.2), 2.5, s.random.uniform(1.2, 2.2)))
    s.sun()
    s.camera((0, 1.7, 100))
    s.write()


def dense():
    s = Scene("dense")
    big = s.mesh("big", knot(1600, 64))
    for layer in range(6):
        for x in range(-4, 5):
            for y in range(-2, 3):
                s.add(big, (x * 1.5 + 0.7 * (layer % 2), y * 1.2, -4 - layer * 2), 1.2, s.random.uniform(0, 6.28))
    s.sun()
    s.camera((0, 0, 0))
    s.write()


def open_field():
    s = Scene("open")
    ground, ball = s.mesh("ground", box(64)), s.mesh("ball", sphere(48, 24))
    s.add(ground, (0, -0.5, 0), (400, 1, 400))
    for x in range(-40, 40):
        for z in range(-40, 40):
            s.add(ball, (x * 2.5, 0.5, z * 2.5), 0.5)
    s.sun()
    s.camera((0, 60, 90), 0, math.radians(-40))
    s.write()


for make in (city, rooms, far, forest, dense, open_field):
    make()
