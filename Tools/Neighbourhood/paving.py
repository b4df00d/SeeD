# Concrete that broke, brick by brick and slab by slab: what the cars see. They roll on the smooth strips of road.py.
import math
import cracks
import numpy as np
from gltf import Mesh
from layout import CURB, VERGE, WALK, off_the_lanes, rough, smooth, street, surface, swell
from world import frame, scene, to_the_sidewalk, unseen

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


def broken(m, material, outline, seeds, place, rng, gap=0.009, tilt=0.008):
    """A slab in pieces, one around each seed. outline: convex, (u, v). place(u, v) -> points of the ground."""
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
    m, earth = Mesh("aprons"), Mesh("apron_beds")
    for k, (a, half) in enumerate(rail.entries):
        rng = np.random.default_rng(500 + k)
        near, far, wide, narrow = CURB + 0.004, VERGE - 0.006, half + 0.55, half + 0.04
        flare = lambda d: narrow + (wide - narrow) * ((far - d) / (far - near)) ** 1.6
        inside = lambda line: line[(line[:, 1] > near) & (line[:, 1] < far) & (np.abs(line[:, 0] - a) < flare(np.clip(line[:, 1], near, far)))]

        def place(u, d):
            p = rail.place(u, d)
            p[..., 1] += LIFT
            return p
        for u in np.linspace(-half, half, max(2, round(half / 0.9)))[1:-1]:         # joints, then what broke between them
            cracks.crack(np.stack([np.full(12, a + u), np.linspace(near, far, 12)], 1), 0.012, place, "crack_dirt")
        for _ in range(int(2 + half)):
            line = inside(cracks.wander((a + rng.uniform(-half, half), near), math.pi / 2 + rng.uniform(-0.6, 0.6), rng.uniform(0.6, 2.2), rng))
            if len(line) > 3:
                cracks.crack(line, cracks.uneven(len(line), rng.uniform(0.006, 0.012), rng, False), place, "crack_dirt")
        for _ in range(int(3 + 2 * half)):
            r = rng.uniform(0.02, 0.075)
            cracks.pit((a + rng.uniform(-half, half), near), (rng.uniform(1.2, 2.6) * r, r), place, rng, "crack_dirt", 0.014, (near + 0.0005, far))
        f, d = np.meshgrid(np.linspace(-1, 1, max(9, int(half / 0.12))), np.linspace(near, far, 12))
        ragged = np.where(np.abs(f) == 1, 0.02 * np.sin(17 * d + k) + 0.012 * np.sin(43 * d), 0)
        u = a + f * flare(d) + ragged
        m.grid("concrete_old" if k % 3 == 0 else "concrete", place(u, d), np.stack([u, -d], 2))
        bed(earth, [(a - wide, near), (a + wide, near), (a + narrow, far), (a - narrow, far)], rail.place)
    scene.spread("Foliage", cracks.cut(m))
    scene.spread("Foliage", earth)


def open_slabs(rail):
    """The joints of the sidewalk, tooled in the wet concrete, and what broke since."""
    rng = np.random.default_rng(930)
    inside = lambda line: line[(line[:, 1] > VERGE) & (line[:, 1] < WALK)]
    for a, half in rail.entries:            # where the driveway was poured against it
        for d in (VERGE + 0.008, WALK - 0.009):
            cracks.crack(np.stack([np.linspace(a - half, a + half, int(half / 0.05)), np.full(int(half / 0.05), d)], 1), 0.015, rail.place, "crack_dirt")
    for k in range(int(rail.along[-1] / SLAB)):
        a = k * SLAB
        joint = np.stack([np.full(12, a), np.linspace(VERGE, WALK, 12)], 1)
        cracks.crack(joint, 0.011 + 0.002 * rng.random(12), rail.place, "crack_dirt" if rng.random() < 0.6 else "crack", 0.009)
        if any(abs(rail.apart(a + SLAB / 2, r)) < SLAB + 0.1 for r in raised):
            continue
        fate = rng.random()
        if fate < 0.22:                     # right across
            line = inside(cracks.wander((a + rng.uniform(0.3, 1.2), VERGE), math.pi / 2 + rng.uniform(-0.4, 0.4), 2.2, rng))
            cracks.crack(line, cracks.uneven(len(line), rng.uniform(0.005, 0.010), rng, False), rail.place, deep=0.010)
        elif fate < 0.40:                   # a corner
            side, far = rng.choice([-1, 1]), rng.uniform(0.25, 0.7)
            edge, way = (VERGE, math.pi / 4) if rng.random() < 0.5 else (WALK, -math.pi / 4)
            line = inside(cracks.wander((a + SLAB / 2 + side * (SLAB / 2 - far), edge), way if side > 0 else math.copysign(math.pi, way) - way, 1.6 * far, rng, turn=0.2))
            cracks.crack(line, cracks.uneven(len(line), 0.008, rng, False), rail.place, "crack_dirt", 0.012)
        elif fate < 0.48:                   # in three, from the middle
            middle = np.array([a + rng.uniform(0.5, 1.0), rng.uniform(VERGE + 0.5, WALK - 0.5)])
            for turn in rng.uniform(0, 6.3) + np.array([0, 2.1, 4.0]):
                line = inside(cracks.wander(middle, turn, 1.3, rng))
                line = line[np.abs(line[:, 0] - a - SLAB / 2) < SLAB / 2]
                cracks.crack(line, cracks.uneven(len(line), 0.007, rng, False), rail.place)
        for d, limit in ((VERGE + 0.012, (VERGE, WALK)), (WALK - 0.012, (VERGE, WALK - 0.001))):       # chips along its edges
            if rng.random() < 0.28:
                r = rng.uniform(0.02, 0.06)
                cracks.pit((a + rng.uniform(0.1, 1.4), d), (1.8 * r, r), rail.place, rng, "crack_dirt", 0.014, limit)


def open_drive(place, u0, u1, v0, v1, seed):
    """Two rows of slabs, cracked by the weight of the cars."""
    rng = np.random.default_rng(seed)
    inside = lambda line: line[(line[:, 0] > u0) & (line[:, 0] < u1) & (line[:, 1] > v0) & (line[:, 1] < v1)]
    straight = lambda a, b: np.linspace(a, b, max(3, int(np.hypot(*np.subtract(b, a)) / 0.12)))
    joints = np.arange(v0 + 1.6, v1 - 0.5, 1.6)
    for v in joints:
        cracks.crack(straight((u0, v), (u1, v)), 0.012, place, "crack_dirt", 0.010)
    cracks.crack(straight(((u0 + u1) / 2, v0), ((u0 + u1) / 2, v1)), 0.012, place, "crack_dirt", 0.010)
    for v in np.arange(v0 + 0.5, v1 - 0.4, 0.9):
        if rng.random() < 0.6:
            line = inside(cracks.wander((rng.uniform(u0, u1), v), rng.uniform(0, 6.28), rng.uniform(0.8, 3.0), rng))
            if len(line) > 4:
                cracks.crack(line, cracks.uneven(len(line), rng.uniform(0.005, 0.010), rng), place, "crack_dirt" if rng.random() < 0.4 else "crack")
    for u in (u0, u1):                      # its sides crumble into the lawn
        for v in np.arange(v0 + 0.6, v1 - 0.3, 1.1):
            if rng.random() < 0.6:
                r = rng.uniform(0.03, 0.09)
                keep = lambda a, b: place(np.clip(a, u0 + 0.0005, u1 - 0.0005), b)
                cracks.pit((u, v + rng.uniform(-0.4, 0.4)), (0.8 * r, 1.8 * r), keep, rng, "crack_dirt", 0.018)


def sidewalk(rail):
    """Slabs poured at different times."""
    rng, count = np.random.default_rng(940), int(rail.along[-1] / SLAB) + 1
    ages = rng.choice(["sidewalk", "sidewalk_old", "sidewalk_pale"], count, p=[0.5, 0.32, 0.18])
    for start in range(0, count, 12):
        m = Mesh("sidewalk_%d" % (start // 12))
        for k in range(start, min(start + 12, count)):
            a = np.linspace(k * SLAB, min((k + 1) * SLAB, rail.along[-1]), 6)
            if a[-1] - a[0] > 0.01:
                rows = [rail.place(a, d) for d in np.linspace(VERGE, WALK - 0.001, 5)]
                m.grid(ages[k], rows, [np.stack([a, np.full(6, VERGE - d)], 1) for d in np.linspace(VERGE, WALK, 5)])
                m.grid(ages[k], [rows[-1], rail.place(a, WALK - 0.0005) + [0, -0.06, 0]])
        scene.add("Foliage", cracks.cut(m))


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


def lip(m, material, line, out, rng, wide=0.07, lift=0.0, level=surface, high=0.005):
    """What spills over an edge, here more and there less: earth onto concrete, gravel onto grass. line: (x, z) along the edge;
    out: the side it spills to, 1 for the left; lift: how much higher that side is."""
    t = np.gradient(line, axis=0)
    t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]
    across, n = np.stack([t[:, 1], -t[:, 0]], 1) * out, len(line)
    knots = np.arange(0, n + 6, 5)
    reach = wide * (0.10 + np.interp(np.arange(n), knots, rng.random(len(knots))) ** 2 + 0.12 * rng.random(n))
    ends = np.clip(np.minimum(np.arange(n), n - 1 - np.arange(n)) / 3, 0, 1)
    rows, uv = [], []
    for d, y in ((np.full(n, -0.07), -0.014), (np.full(n, -0.022), high * 0.8), (0.35 * reach, high), (0.8 * reach, high * 0.45), (reach, -0.003)):
        p = line + across * d[:, None]
        rows.append(np.stack([p[:, 0], level(*(line + across * np.maximum(d, 0.0)[:, None]).T) + lift + np.where(ends > 0, y + 0.0016 * rng.normal(size=n) * (y > 0), -0.02), p[:, 1]], 1))
        uv.append(p)
    rows[0][:, 1] = level(*uv[0].T) - 0.012
    order = 1 if out > 0 else -1
    m.grid(material, rows[::order], uv[::order])


def brick_edging(paths):
    """Bricks on end along the front paths and a row of them wherever one stops, at the sidewalk or at a lane; none is quite straight."""
    m, rng, CLEAR = Mesh("brick_edging"), np.random.default_rng(800), 0.10
    for x, z, yaw, u0, u1, v0, v1 in paths:
        right, ahead = frame(yaw)
        ground = lambda u, v: (x + right[0] * u + ahead[0] * v, z + right[1] * u + ahead[1] * v)

        def brick(u, v, turn, size):
            px, pz = ground(u, v)
            with m.at(px, float(surface(px, pz)) + rng.uniform(-0.004, 0.004), pz, yaw + turn + rng.normal(0, 0.035), pitch=rng.normal(0, 0.03), roll=rng.normal(0, 0.03)):
                w, l = size
                shade = "brick_edge" if rng.random() < 0.7 else "brick_edge_dark"
                m.box(shade, (-w, -0.05, -l), (w, 0.026, l))

        def row(at):
            """Across the path, along the line v = at(u)."""
            turn = -math.atan(float(at(u1) - at(u0)) / (u1 - u0))
            for u in np.arange(u0 + 0.045, u1, 0.092 * math.cos(turn)):
                brick(u, float(at(u)), turn, (0.041, 0.098))
        end = lambda u: to_the_sidewalk(x, z, yaw, np.atleast_1d(u), v0, v1 + 0.3)[0]
        across, V = np.linspace(u0, u1, 9), np.arange(v0, max(end(u0), end(u1)), 0.01)
        away = off_the_lanes(*ground(*np.meshgrid(across, V))) - CLEAR
        edges = np.diff((away > 0).astype(int), axis=0) != 0
        for k in range(int(edges.sum(0).min())):                # both sides of a lane that crosses it
            line = [V[np.flatnonzero(edges[:, i])[k]] for i in range(len(across))]
            row(lambda u: np.interp(u, across, line))
        row(lambda u: end(u) - 0.10)
        for u in (u0 - 0.035, u1 + 0.035):
            for v in np.arange(v0 + 0.06, end(u) - 0.02, 0.108):
                if off_the_lanes(*ground(u, v)) > 0.03:
                    brick(u, v, 0, (0.048, 0.049))
    scene.spread("Foliage", m)
