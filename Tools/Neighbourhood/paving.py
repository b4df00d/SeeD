# Concrete that broke, brick by brick and slab by slab: what the cars see. They roll on the smooth strips of road.py.
import math
import numpy as np
from gltf import Mesh
from layout import CURB, VERGE, WALK, rough, smooth, street, surface, swell
from world import frame, scene, unseen

SLAB, LIFT = 1.5, 0.006
raised = []                                 # joints of the sidewalk lifted by a tree, in metres along the rail
felt_by_wheels = Mesh("collider_broken")


def clip(polygon, normal, limit):
    """What is left of a convex polygon where p . normal < limit."""
    out = []
    for p, q in zip(polygon, polygon[1:] + polygon[:1]):
        a, b = p @ normal - limit, q @ normal - limit
        if a <= 0:
            out.append(p)
        if a * b < 0:
            out.append(p + (q - p) * a / (a - b))
    return out


def broken(m, material, outline, seeds, place, rng, gap=0.009, tilt=0.008, missing=()):
    """A slab in pieces, one around each seed. outline: convex, (u, v). place(u, v) -> points of the ground. missing: the seeds whose piece is gone, if it is small."""
    outline, wave = [np.array(p, float) for p in outline], rng.uniform(0, 6.28, 6)

    def rough(p):
        u, v = p.T
        return p + 0.007 * np.stack([np.sin(31 * v + wave[0]) + 0.7 * np.sin(83 * v + wave[1] + 9 * u), np.sin(37 * u + wave[2]) + 0.7 * np.sin(91 * u + wave[3] + 11 * v)], 1)
    for i, c in enumerate(seeds):
        piece = outline
        for j, other in enumerate(seeds):
            if j != i and piece:
                n = (other - c) / np.hypot(*(other - c))
                piece = clip(piece, n, (c + other) / 2 @ n - gap / 2)
        if len(piece) < 3:
            continue
        edge = np.concatenate([p + (q - p) * np.arange(k)[:, None] / k for p, q in zip(piece, piece[1:] + piece[:1]) for k in [max(1, int(np.hypot(*(q - p)) / 0.045))]])
        if len(edge) < 5:
            continue
        middle, size = edge.mean(0), np.hypot(*(edge - edge.mean(0)).T).mean()
        if i in missing and size < 0.10:
            continue
        slope, drop = rng.normal(0, tilt, 2), rng.uniform(-0.002, 0.002)
        bevel = max(0.4, 1 - 0.007 / size)
        rows, uv = [], []
        for f, y in ((1, -0.022), (1, -0.004), (bevel, 0), (0.6 * bevel, 0), (0.25, 0), (0.01, 0)):
            p = rough(middle + (edge - middle) * f)
            at = place(*p.T)
            at[:, 1] += LIFT + y + drop + np.clip((p - middle) @ slope, -0.006, 0.006)
            rows.append(at)
            uv.append(np.concatenate([p, p[:1]]))
        x, z = rows[2][:, 0], rows[2][:, 2]
        if (z * np.roll(x, -1) - x * np.roll(z, -1)).sum() < 0:     # they face up
            rows, uv = [r[::-1] for r in rows], [np.concatenate([w[:-1][::-1], w[-2:-1]]) for w in uv]
        m.grid(material, rows, uv, closed=True)


def bed(m, outline, place):
    """The earth in its cracks, and the bumps the wheels feel. outline: a quadrilateral."""
    a, b, c, d = (np.array(p, float) for p in outline)
    f, g = np.meshgrid(np.linspace(0, 1, 40), np.linspace(0, 1, 14))
    p = ((a * (1 - f[..., None]) + b * f[..., None]) * (1 - g[..., None]) + (d * (1 - f[..., None]) + c * f[..., None]) * g[..., None])
    at = place(p[..., 0].ravel(), p[..., 1].ravel()).reshape(*f.shape, 3)
    at[..., 1] += 0.0015
    inside = np.minimum(np.minimum(f, 1 - f) * 8, np.minimum(g, 1 - g) * 5).clip(0, 1)
    wheels = at.copy()
    wheels[..., 1] += -0.004 + (0.004 + rough(at[..., 0], at[..., 2])) * inside
    order = 1 if np.cross(at[0, 1] - at[0, 0], at[1, 0] - at[0, 0])[1] > 0 else -1
    m.grid("crack_dirt", at[::order], p[::order])
    felt_by_wheels.grid("asphalt", wheels[::order])


def raise_slabs(x, z, rng):
    """Two slabs lean on each other over a root: the joint nearest to the tree rises, without a step."""
    from road import the_rail
    rail = the_rail()
    a = rail.nearest(x, z)
    joint = round(a / SLAB) * SLAB
    if rng.random() < 0.3 or any(abs(rail.apart(joint, b)) < half + SLAB + 1.0 for b, half in rail.entries):
        return
    high = rng.uniform(0.020, 0.036)
    raised.append(joint)

    def shape(X, Z):
        near, away = rail.along_of(X, Z), street.nearest(X, Z)[0]
        tent = high * np.clip(1 - np.abs(rail.apart(near, joint)) / SLAB, 0, 1) * (1 - 0.7 * np.clip((away - VERGE) / (WALK - VERGE), 0, 1))
        return tent * smooth(VERGE - 0.25, VERGE, away) * (1 - smooth(WALK, WALK + 0.5, away))
    swell.lift(x, z, 3.2, shape)


def aprons(rail):
    """Where a driveway or a lane comes down to the road: flared, cracked, its lip eaten away."""
    m = Mesh("aprons")
    for k, (a, half) in enumerate(rail.entries):
        rng = np.random.default_rng(500 + k)
        wide, narrow = half + 0.55, half + 0.04
        outline = [(a - wide, CURB + 0.012), (a + wide, CURB + 0.012), (a + narrow, VERGE - 0.012), (a - narrow, VERGE - 0.012)]
        seeds = [np.array([a + u, v]) for u, v in zip(np.linspace(-half, half, 6) + rng.uniform(-0.35, 0.35, 6), rng.uniform(CURB + 0.35, VERGE - 0.1, 6))]
        crumbs = []
        for _ in range(3):                  # where it crumbled
            c = np.array([a + rng.uniform(-half, half), CURB + rng.uniform(0.02, 0.25)])
            crumbs += [c + rng.normal(0, 1, 2) * (0.16, 0.09) for _ in range(6)]
        crumbs = [c for c in crumbs if CURB < c[1] < VERGE]
        missing = [len(seeds) + n for n, c in enumerate(crumbs) if c[1] < CURB + 0.15 and rng.random() < 0.4]
        broken(m, "concrete", outline, seeds + crumbs, rail.place, rng, missing=missing)
        bed(m, outline, rail.place)
    scene.spread("Foliage", m)


def slabs(rail):
    """The sidewalk where the roots lifted it."""
    m = Mesh("broken_slabs")
    for k, joint in enumerate(raised):
        for n in (0, 1):
            rng = np.random.default_rng(700 + 2 * k + n)
            u0, u1 = joint - SLAB * n + 0.006, joint - SLAB * n + SLAB - 0.006
            outline = [(u0, VERGE + 0.006), (u1, VERGE + 0.006), (u1, WALK - 0.006), (u0, WALK - 0.006)]
            seeds = [np.array([rng.uniform(u0, u1), rng.uniform(VERGE, WALK)]) for _ in range(int(rng.integers(2, 5)))]
            corner = np.array([joint + (0.1 if n == 0 else -0.1), VERGE + 0.12])
            seeds += [corner + rng.normal(0, 0.09, 2) for _ in range(4)]
            broken(m, "concrete", outline, seeds, rail.place, rng, 0.008, 0.005)
            bed(m, outline, rail.place)
    scene.spread("Foliage", m)


def wheels():
    unseen.add("Colliders", felt_by_wheels)


def brick_edging(paths):
    """Bricks on end along the front paths, and a row of them against the sidewalk; none is quite straight."""
    m, rng = Mesh("brick_edging"), np.random.default_rng(800)
    for x, z, yaw, u0, u1, v0, v1 in paths:
        right, ahead = frame(yaw)

        def brick(u, v, turn, size):
            px, pz = x + right[0] * u + ahead[0] * v, z + right[1] * u + ahead[1] * v
            with m.at(px, float(surface(px, pz)) + rng.uniform(-0.004, 0.004), pz, yaw + turn + rng.normal(0, 0.035), pitch=rng.normal(0, 0.03), roll=rng.normal(0, 0.03)):
                w, l = size
                shade = "brick_edge" if rng.random() < 0.7 else "brick_edge_dark"
                m.box(shade, (-w, -0.05, -l), (w, 0.026, l))
        for u in (u0 - 0.035, u1 + 0.035):
            for v in np.arange(v0 + 0.06, v1 - 0.02, 0.108):
                brick(u, v, 0, (0.048, 0.049))
        for u in np.arange(u0 + 0.045, u1, 0.092):
            brick(u, v1 - 0.075, 0, (0.041, 0.098))
    scene.spread("Foliage", m)
