# What floats above the ground or sinks into it: under the lowest points of every object, the gap to what it stands on.
#
#   python grounding.py [centimetres]       lists what is off by more, 3 by default
import re, sys
import numpy as np
import bumps

GROUND = re.compile(r"(street|asphalt|lawn|garden_lane|horseshoe_drive|driveways|patio|pool_deck|fields|terrace|porch|walk)")
SKIP = re.compile(r"(litter|leaf|leaves|grass|verge|road_|lines_|wires|string|hill|collider|light|flag|picket|fence|sandbox|sand_|toy_|ball_pool|Sun|water)")


def main(limit):
    names, cells = [], {}
    objects = []
    for group in ("Solid", "Detail", "Foliage"):
        for name, T in bumps.triangles("CricketHollow", group):
            if GROUND.match(name):
                up = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])[:, 1]
                for t in T[up > 1e-9]:
                    lo, hi = np.floor(t.min(0)).astype(int), np.floor(t.max(0)).astype(int)
                    if max(hi[0] - lo[0], hi[2] - lo[2]) < 30:
                        for x in range(lo[0], hi[0] + 1):
                            for z in range(lo[2], hi[2] + 1):
                                cells.setdefault((x, z), []).append(t)
            elif not SKIP.search(name):
                P = np.unique(T.reshape(-1, 3).round(3), axis=0)
                objects.append((name, P))
    cells = {k: np.array(v) for k, v in cells.items()}
    found = {}
    for name, P in objects:
        base = P[P[:, 1] < P[:, 1].min() + 0.04]
        ends = base[[f(base[:, k]) for k in (0, 2) for f in (np.argmin, np.argmax)]]        # its outermost feet
        gaps = [y - h for x, y, z in ends for h in [height(cells, x, y, z)] if h is not None]
        if gaps and (max(gaps) > limit or min(gaps) < -4 * limit):
            found.setdefault(re.sub(r"_\d+$", "", name), []).append((max(gaps), min(gaps), *P.mean(0)[[0, 2]]))
    for name, all_ in sorted(found.items(), key=lambda e: -max(g[0] for g in e[1])):
        worst = max(all_, key=lambda g: g[0])
        print("%-26s %4d  floats up to %3.0f cm, sinks up to %3.0f cm, worst at (%.1f, %.1f)" % (name, len(all_), 100 * worst[0], -100 * min(g[1] for g in all_), *worst[2:]))


def height(cells, x, y, z):
    """The ground nearest to y there."""
    T = cells.get((int(np.floor(x)), int(np.floor(z))))
    if T is None:
        return None
    a, b, c = T.transpose(1, 0, 2)
    area = (b[:, 0] - a[:, 0]) * (c[:, 2] - a[:, 2]) - (c[:, 0] - a[:, 0]) * (b[:, 2] - a[:, 2])
    u = ((b[:, 0] - x) * (c[:, 2] - z) - (c[:, 0] - x) * (b[:, 2] - z)) / area
    v = ((c[:, 0] - x) * (a[:, 2] - z) - (a[:, 0] - x) * (c[:, 2] - z)) / area
    h = (u * a[:, 1] + v * b[:, 1] + (1 - u - v) * c[:, 1])[(u > -1e-6) & (v > -1e-6) & (u + v < 1 + 1e-6)]
    return h[np.abs(h - y).argmin()] if len(h) else None


if __name__ == "__main__":
    main(float(sys.argv[1]) / 100 if len(sys.argv) > 1 else 0.03)
