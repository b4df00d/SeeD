# Cracks with a width and a depth: opened first, then cut out of everything that lies there, chalk included.
import math
import numpy as np
from gltf import Mesh

CELL = 0.5
holes, near = [], {}                        # convex openings seen from above, as (x, z); square of CELL metres -> those that reach it
lining = Mesh("cracks")                     # their walls
earthy = []                                 # points of those with enough earth for a weed


def opening(corners):
    corners = [(float(x), float(z)) for x, z in corners]
    if sum(a[0] * b[1] - a[1] * b[0] for a, b in zip(corners, corners[1:] + corners[:1])) < 0:
        corners.reverse()
    xs, zs = zip(*corners)
    box = min(xs), min(zs), max(xs), max(zs)
    for i in range(math.floor(box[0] / CELL), math.floor(box[2] / CELL) + 1):
        for j in range(math.floor(box[1] / CELL), math.floor(box[3] / CELL) + 1):
            near.setdefault((i, j), []).append(len(holes))
    holes.append((box, corners))


def follow(m, material, line, width, place, profile):
    """A strip along a line. profile: (across, from -1 to 1; height above the ground there). Returns its rows of points."""
    line = np.asarray(line, float)
    t = np.gradient(line, axis=0)
    t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]
    side, half = np.stack([-t[:, 1], t[:, 0]], 1), (np.broadcast_to(width, (len(line),)) / 2)[:, None]
    rows, uv = [], []
    for f, y in profile:
        flat = line + side * half * f
        p = place(*flat.T)
        p[:, 1] += y
        rows.append(p)
        uv.append(flat)
    if np.cross(rows[0][1] - rows[0][0], rows[-1][0] - rows[0][0])[1] < 0:
        rows, uv = rows[::-1], uv[::-1]
    m.grid(material, rows, uv)
    return rows


def crack(line, width, place, material="crack", deep=0.011):
    if len(line) < 2:
        return
    deep = np.minimum(deep, 0.003 + 1.2 * np.broadcast_to(width, (len(line),)))
    under = 0.012 / max(float(np.max(width)), 0.004)     # its lining goes on under the paving
    rows = follow(lining, material, line, width, place, [(-1 - under, -0.004), (-1, -0.0004), (0.1, -deep), (1, -0.0004), (1 + under, -0.004)])
    if material == "crack_dirt":
        earthy.extend(rows[2][::3])
    a, b = rows[1][:, ::2], rows[-2][:, ::2]
    for k in range(len(line) - 1):
        opening([a[k], a[k + 1], b[k + 1], b[k]])


def seal(m, line, width, place):
    """Tar poured over a crack: a bead that stands proud."""
    follow(m, "tar", line, width, place, [(-1, -0.0005), (-0.7, 0.0022), (0, 0.003), (0.7, 0.0022), (1, -0.0005)])


def pit(centre, radius, place, rng, material="crack_dirt", deep=0.018, limit=None):
    """Where a piece is gone. radius: along and across; limit: what keeps its outline inside the paving."""
    a = np.linspace(0, 2 * math.pi, 34, endpoint=False)
    edge = 1 + sum(rng.uniform(-0.2, 0.2) / k ** 0.5 * np.cos(k * a + rng.uniform(0, 6.3)) for k in range(1, 12))
    outline = np.stack([np.cos(a), np.sin(a)], 1) * edge[:, None] * radius
    rows, uv = [], []
    for f, y in ((1.08, 0.3), (1, 0.03), (0.95, 0.55), (0.82, 0.85), (0.5, 1), (0.02, 0.9)):
        flat = np.asarray(centre) + outline * f
        if limit:
            flat[:, 1] = np.clip(flat[:, 1], *limit)
        p = place(*flat.T)
        p[:, 1] -= deep * y * (1 + 0.25 * np.sin(5 * a + 9 * f) * (f < 0.99))
        rows.append(p)
        uv.append(flat)
    middle = rows[-1][:, ::2].mean(0)
    for k in range(len(a)):
        opening([middle, rows[1][k, ::2], rows[1][(k + 1) % len(a), ::2]])
    if np.cross(rows[1][8] - rows[1][0], rows[-1][0] - rows[1][0])[1] < 0:
        rows, uv = [r[::-1] for r in rows], [w[::-1] for w in uv]
    lining.grid(material, rows, [np.concatenate([w, w[:1]]) for w in uv], closed=True)


def wander(start, heading, length, rng, step=0.045, turn=0.30):
    """A line that hesitates around its heading."""
    n = max(3, int(length / step))
    h, way = 0.0, []
    for k in rng.normal(0, turn, n):
        h = 0.80 * h + k
        way.append(heading + h)
    return np.asarray(start) + np.concatenate([[(0, 0)], np.cumsum(step * np.stack([np.cos(way), np.sin(way)], 1), 0)])


def uneven(n, width, rng, tapered=True):
    """A width that comes and goes along n points, thin at both ends."""
    k = np.arange(n)
    w = width * (0.75 + 0.30 * np.sin(k * 0.43 + rng.uniform(0, 6.3)) + 0.25 * np.sin(k * 1.27 + rng.uniform(0, 6.3)) * rng.random(n))
    return w * np.clip((np.minimum(k, n - 1 - k) + 0.4) / 5, 0, 1) if tapered else w


def crazed(centre, size, place, rng, turn=0.0, missing=0.0, side=0.075):
    """Tired asphalt, broken in pieces like a dry pond: a wall of bricks, shaken. missing: the radius of what is gone from its middle."""
    n, rows = int(size[0] / side) + 1, int(size[1] / side / 1.6) + 1
    i, j = np.meshgrid(np.arange(-n, n + 1), np.arange(-rows, rows + 1), indexing="ij")
    p = np.stack([i * side, j * side * 1.6], 2) + rng.normal(0, 0.25 * side, (*i.shape, 2))
    reach = np.hypot(p[..., 0] / size[0], p[..., 1] / size[1]) + 0.20 * np.sin(p[..., 0] * 5 + centre[0]) * np.cos(p[..., 1] * 6)
    c, s = math.cos(turn), math.sin(turn)
    p = np.asarray(centre) + p @ np.array([[c, s], [-s, c]])
    for a in range(2 * n + 1):
        for b in range(2 * rows + 1):
            for a1, b1, there in ((a + 1, b, True), (a, b + 1, (a + b) % 2 == 0)):
                if not there or a1 > 2 * n or b1 > 2 * rows:
                    continue
                far = max(reach[a, b], reach[a1, b1])
                if np.hypot(*(p[a, b] + p[a1, b1]) / 2 - centre) < 1.15 * missing:
                    continue
                if far < 1 and rng.random() > 0.05 + 0.45 * far ** 3:
                    middle = (p[a, b] + p[a1, b1]) / 2 + rng.normal(0, 0.006, 2)
                    w = 0.0115 * (1 - 0.75 * far) * rng.uniform(0.7, 1.3)
                    crack([p[a, b], middle, p[a1, b1]], w, place)


# ---------------------------------------------------------------- cutting

def part(piece, a, b, side):
    """What a convex polygon has on one side of the line through a and b: 1 for its left."""
    out, dx, dz = [], (b[0] - a[0]) * side, (b[1] - a[1]) * side
    far = [dx * (p[1] - a[1]) - dz * (p[0] - a[0]) for p in piece]
    for k, p in enumerate(piece):
        q, f, g = piece[k - 1], far[k], far[k - 1]
        if (f > 0) != (g > 0):
            t = g / (g - f)
            out.append((q[0] + (p[0] - q[0]) * t, q[1] + (p[1] - q[1]) * t))
        if f > 0:
            out.append(p)
    return out


def without(piece, hole):
    """The convex pieces left around a convex hole, or None if it misses."""
    out, inside = [], piece
    for a, b in zip(hole, hole[1:] + hole[:1]):
        out.append(part(inside, a, b, -1))
        inside = part(inside, a, b, 1)
        if len(inside) < 3:
            return None
    return [p for p in out if len(p) > 2]


def area(p):
    return abs(sum(a[0] * b[1] - a[1] * b[0] for a, b in zip(p, p[1:] + p[:1]))) / 2


def visible(p):
    """Not a splinter: slow to trace, and too thin to see."""
    return area(p) > 2.5e-4 * max(math.dist(p[0], q) for q in p[1:])


def left_of(triangle):
    """The pieces of a triangle seen from above, or None if nothing opens there."""
    xs, zs = zip(*triangle)
    x0, z0, x1, z1 = min(xs), min(zs), max(xs), max(zs)
    found = set()
    for i in range(math.floor(x0 / CELL), math.floor(x1 / CELL) + 1):
        for j in range(math.floor(z0 / CELL), math.floor(z1 / CELL) + 1):
            found.update(near.get((i, j), ()))
    pieces, touched = [triangle], False
    for k in sorted(found):
        (a0, b0, a1, b1), hole = holes[k]
        if a0 > x1 or a1 < x0 or b0 > z1 or b1 < z0:
            continue
        after = []
        for piece in pieces:
            if max(p[0] for p in piece) < a0 or min(p[0] for p in piece) > a1 or max(p[1] for p in piece) < b0 or min(p[1] for p in piece) > b1:
                after.append(piece)
                continue
            rest = without(piece, hole)
            touched |= rest is not None
            after += [piece] if rest is None else [p for p in rest if visible(p)]
        pieces = after
    return pieces if touched else None


def cut(mesh):
    """The mesh, open where the ground is."""
    out = Mesh(mesh.name)
    for material, (*arrays, idx) in mesh.parts.items():
        arrays = [np.asarray(a, float) for a in arrays]
        widths = np.cumsum([a.shape[1] for a in arrays])[:-1]
        every, corners = np.concatenate(arrays, 1), np.asarray(idx).reshape(-1, 3)
        flat, whole, points, weights, fans = arrays[0][:, ::2], [], [], [], []
        for t, c in enumerate(corners):
            triangle = [tuple(p) for p in flat[c].tolist()]
            pieces = left_of(triangle) if area(triangle) > 1e-9 else None
            if pieces is None:
                whole.append(t)
                continue
            (ax, az), (bx, bz), (cx, cz) = triangle
            det = (bx - ax) * (cz - az) - (cx - ax) * (bz - az)
            for piece in pieces:
                first = len(points)
                for x, z in piece:
                    v, w = ((x - ax) * (cz - az) - (cx - ax) * (z - az)) / det, ((bx - ax) * (z - az) - (x - ax) * (bz - az)) / det
                    points.append(t)
                    weights.append((1 - v - w, v, w))
                fans += [(first, first + k, first + k + 1) for k in range(1, len(piece) - 1)]
        used, renamed = np.unique(corners[whole], return_inverse=True)
        values, triangles = every[used], renamed.reshape(-1, 3)
        if points:
            made = (every[corners[points]] * np.array(weights)[..., None]).sum(1)
            triangles = np.concatenate([triangles, np.array(fans) + len(values)])
            values = np.concatenate([values, made])
            _, first, same = np.unique(np.round(values, 5), axis=0, return_index=True, return_inverse=True)
            values, triangles = values[first], same.ravel()[triangles]
        out.parts[material] = [*np.split(values, widths, 1), triangles.ravel()]
    return out
