# The steps a tire meets on the colliders: profiles the ground every 2 cm along the lines cars take.
#
#   python bumps.py
import json, os
import numpy as np
from layout import DETOUR, GUTTER, KERB_RAMPS, ROAD, WALK, detour, garden, trail, line_offset, street, surface

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Source", "CricketHollow")
STEP, TOO_STEEP, REACH = 0.02, 0.03, 0.45       # metres; a rise above TOO_STEEP in one STEP (56 degrees) is a wall


def triangles(name, group):
    """World triangles of every node of a group."""
    with open(os.path.join(OUT, name + ".gltf")) as f:
        g = json.load(f)
    with open(os.path.join(OUT, name + ".bin"), "rb") as f:
        data = f.read()

    def read(i, kind):
        a = g["accessors"][i]
        return np.frombuffer(data, kind, a["count"] * (3 if a["type"] == "VEC3" else 1), g["bufferViews"][a["bufferView"]]["byteOffset"]).reshape(-1, 3)
    meshes = [np.concatenate([read(p["attributes"]["POSITION"], "<f4")[read(p["indices"], "<u4")] for p in m["primitives"]]) for m in g["meshes"]]
    for k in next(n for n in g["nodes"] if n["name"] == group)["children"]:
        n = g["nodes"][k]
        x, y, z, w = n["rotation"]
        turn = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
        yield n["name"], meshes[n["mesh"]] * n["scale"] @ turn.T + n["translation"]


def ground():
    """The up-facing triangles low enough for a wheel, binned by square metre."""
    names, cells = [], {}
    for source in (("CricketHollow", "Solid"), ("CricketHollowColliders", "Colliders")):
        for name, T in triangles(*source):
            up = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])[:, 1]
            T = T[(up > 1e-9) & (T[:, :, 1].min(1) < 9.0)]
            lo, hi = np.floor(T.min(1)).astype(int), np.floor(T.max(1)).astype(int)
            for t, a, b in zip(T, lo, hi):
                if max(b[0] - a[0], b[2] - a[2]) < 30:
                    for x in range(a[0], b[0] + 1):
                        for z in range(a[2], b[2] + 1):
                            cells.setdefault((x, z), []).append((len(names), t))
            names.append(name)
    return names, {k: (np.array([i for i, _ in v]), np.array([t for _, t in v])) for k, v in cells.items()}


def heights(P, cells):
    """Height under each point, following the surface from the last one, and what it belongs to."""
    y, owner, last = np.full(len(P), np.nan), np.zeros(len(P), int), float(surface(*P[0]))
    for k, (x, z) in enumerate(P):
        cell = cells.get((int(np.floor(x)), int(np.floor(z))))
        if cell is None:
            continue
        a, b, c = cell[1].transpose(1, 0, 2)
        area = (b[:, 0] - a[:, 0]) * (c[:, 2] - a[:, 2]) - (c[:, 0] - a[:, 0]) * (b[:, 2] - a[:, 2])
        u = ((b[:, 0] - x) * (c[:, 2] - z) - (c[:, 0] - x) * (b[:, 2] - z)) / area
        v = ((c[:, 0] - x) * (a[:, 2] - z) - (a[:, 0] - x) * (c[:, 2] - z)) / area
        h = u * a[:, 1] + v * b[:, 1] + (1 - u - v) * c[:, 1]
        h[(u < -1e-3) | (v < -1e-3) | (u + v > 1 + 1e-3) | (h > last + REACH)] = -9
        if h.max() > -9:
            y[k], owner[k] = h.max(), cell[0][h.argmax()]
            last = y[k]
    return y, owner


def even(points):
    s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(points, axis=0).T))])
    u = np.arange(0, s[-1], STEP)
    return np.stack([np.interp(u, s, points[:, k]) for k in (0, 1)], 1)


def lines():
    for name, a, b in (("start", 0, DETOUR[0][0]), ("end", DETOUR[-1][0], street.length)):
        S = np.arange(a, b, 0.25)
        yield "racing line, " + name, np.array([street.at(s, line_offset(s))[0] for s in S])
        for o in (-ROAD + 0.4, ROAD - 0.4):
            yield "road %+.1f, %s" % (o, name), np.array([street.at(s, o)[0] for s in S])
    for name, path, edge in (("garden", garden, 1.2), ("pool lane", detour, 1.2), ("trail", trail, 0.6)):
        for o in (-edge, 0.0, edge):
            yield "%s %+.1f" % (name, o), np.array([path.at(s, o)[0] for s in path.s])
    for s, side in KERB_RAMPS:
        yield "kerb ramp %d" % s, np.array([street.at(s + d, side * (GUTTER + 0.45 * d))[0] for d in np.arange(-3, 6, 0.25)])
    for s in range(6, int(street.length), 40):
        yield "across %d" % s, np.array([street.at(s, o)[0] for o in np.arange(-WALK - 2, WALK + 2, 0.1)])


def main():
    names, cells = ground()
    for title, points in lines():
        P = even(points)
        y, owner = heights(P, cells)
        rise = np.abs(np.diff(y))
        steps, last = [], -99
        for k in np.nonzero(rise > TOO_STEEP)[0]:
            if k - last > 10:
                steps.append("%s %.0f cm at (%.1f, %.1f)" % (names[owner[k + (y[k + 1] > y[k])]], 100 * np.nanmax(np.abs(y[k:k + 8] - y[k])), *P[k]))
            last = k
        print("%s: %d holes, %d steps%s" % (title, np.isnan(y).sum(), len(steps), "".join("\n    " + s for s in ["hole at (%.1f, %.1f)" % tuple(p) for p in P[np.isnan(y)]] + steps)))


if __name__ == "__main__":
    main()
