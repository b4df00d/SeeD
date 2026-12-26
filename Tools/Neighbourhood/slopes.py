# Slopes nobody would build: along and across every driveway, front path, sidewalk and lane, on the triangles seen.
#
#   python slopes.py
import numpy as np
import yards
from layout import DETOUR_HALF, TRAIL_HALF, WALK, detour, dug, trail, garden, height, hill, street
from world import frame, off_the_street

STEP = 0.25
LIMITS = {"driveway": (0.14, 0.10, 0.12), "front path": (0.14, 0.10, 0.12), "sidewalk": (0.16, 0.06, 0.10), "garden lane": (0.14, 0.07, 0.10), "pool lane": (0.14, 0.07, 0.10), "trail": (0.18, 0.10, 0.14)}      # along, across, change in half a metre


def report(kind, name, P, half):
    """P: [stations][left, middle, right] points (x, z)."""
    y = height(P[..., 0], P[..., 1]) + dug(P[..., 0], P[..., 1]) if kind != "sidewalk" else hill(P[..., 0], P[..., 1])
    run = np.maximum(np.hypot(*np.diff(P[:, 1], axis=0).T), 1e-6)
    along, across = np.diff(y[:, 1]) / run, (y[:, 2] - y[:, 0]) / (2 * half)
    kink = np.abs(along[2:] - along[:-2])
    for what, value, limit, at in (("along", np.abs(along), LIMITS[kind][0], 0), ("across", np.abs(across), LIMITS[kind][1], 0), ("kink", kink, LIMITS[kind][2], 1)):
        if len(value) and value.max() > limit:
            k = int(value.argmax()) + at
            print("%-11s %-22s %-6s %3.0f %%  at (%.1f, %.1f), %.1f m of it" % (kind, name, what, 100 * value.max(), *P[k, 1], (value > limit).sum() * STEP))


def strip(at, half, start, end):
    """Stations along something: at(metres, offset)."""
    return np.array([[at(s, o) for o in (-half, 0, half)] for s in np.arange(start, end, STEP)])


def main():
    for plot in yards.plan():
        yards.build(plot)
    for kind, shapes, half in (("driveway", yards.drive_edges, 2.5), ("front path", yards.front_paths, 0.55)):
        for x, z, yaw, u0, u1, v0, v1 in shapes:
            right, ahead = frame(yaw)
            at = lambda v, o: (x + right[0] * ((u0 + u1) / 2 + o) + ahead[0] * v, z + right[1] * ((u0 + u1) / 2 + o) + ahead[1] * v)
            s = float(street.nearest(*map(np.array, at(v1, 0)))[1])
            report(kind, "at %.0f m" % s, strip(at, half, v0, v1 - 0.05), half)
    for side in (-1, 1):
        report("sidewalk", "left" if side > 0 else "right", strip(lambda s, o: street.at(s, side * (5.8 + o))[0], 0.6, 2, street.length - 2), 0.6)
    for kind, path, half in (("garden lane", garden, 1.6), ("pool lane", detour, DETOUR_HALF - 0.1), ("trail", trail, TRAIL_HALF - 0.1)):
        report(kind, "", strip(lambda s, o: path.at(s, o)[0], half, *off_the_street(path, 0.0, 0.2)), half)


if __name__ == "__main__":
    main()
