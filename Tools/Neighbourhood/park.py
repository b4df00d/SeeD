# The little park in the hairpin: a pond, its brook, and a footpath over a bridge that cuts the corner.
import math
import numpy as np
import plants, props, roots
from gltf import Mesh, UP, vec
from layout import BRIDGE, POND, WALK, brook, dug, height, street, trail, trail_half
from world import frame, ground, lane, off_the_street, on_path, on_street, put, rng, scene, shared, slab
from yards import BENCHES, KINDS, PICNIC, SEESAW

TREES = [(14.8, 0.2, "oak"), (37.5, 3.6, "maple"), (44.0, -0.8, "honey_locust"), (28.8, -7.2, "maple")]


def trees():
    """Before the ground is made: they shape it."""
    for x, z, kind in TREES:
        roots.plant(shared(plants.tree, kind, *KINDS[kind]), kind, x, z, x, 0.85, 0.6)


def build():
    lane("trail", "gravel", trail, trail_half, 0.022)
    x, z, yaw = on_path(trail, BRIDGE)
    put(props.footbridge("footbridge"), x, z, yaw, lift=float(dug(x, z)) + 0.01)
    water()
    banks()
    mud()
    afloat()
    furniture()


def pond_level():
    return float(height(*POND[:2]) + dug(*POND[:2])) - 0.13


def water():
    """The pond level, the brook a hand above its bed, always downhill."""
    m, (px, pz, a, b), level = Mesh("water"), POND, pond_level()
    turn = -np.linspace(0, 2 * math.pi, 48, endpoint=False)
    m.grid("pond_water", [[(px + a * 1.1 * f * math.cos(t), level, pz + b * 1.1 * f * math.sin(t)) for t in turn] for f in (1, 0.66, 0.33, 0.01)], closed=True)
    P, T = brook.points, brook.tangents
    y = np.minimum.accumulate(np.minimum(height(*P.T) + 0.11, level))
    side = np.stack([T[:, 1], -T[:, 0]], 1)
    m.grid("pond_water", [[(p[0] + n[0] * o, h, p[1] + n[1] * o) for p, n, h in zip(P[::4], side[::4], y[::4])] for o in (-0.62, 0, 0.62)])
    scene.add("Detail", m)
    x, z = P[-1]
    put(props.culvert("culvert"), x - 0.15, z, math.atan2(*-T[-1]), lift=float(dug(x, z)) - 0.30)
    for u, v, turn in ((-1.4, 0.5, 0.6), (-0.6, -0.3, 1.1), (1.2, 0.6, 3.9)):
        scene.add("Detail", shared(props.duck, "duck"), px + u, level - 0.022, pz + v, turn)


def banks():
    """Stones and reeds where the water meets the grass."""
    stones, (px, pz, a, b) = Mesh("bank_stones"), POND
    for k in range(46):
        t = k * 2 * math.pi / 46 + rng.uniform(-0.04, 0.04)
        x, z = px + a * 1.06 * math.cos(t), pz + b * 1.08 * math.sin(t)
        if brook.nearest(x, z)[0] > 0.9:
            size = rng.uniform(0.20, 0.42)
            props.stone(stones, x, float(height(x, z)) - 0.05, z, -t + math.pi / 2 + rng.uniform(-0.3, 0.3), size, size * rng.uniform(0.45, 0.65), size * 0.7, k)
    for s in np.arange(1.0, brook.length - 0.3, 0.16):
        for side in (-1, 1):
            x, z = brook.at(s, side * rng.uniform(0.42, 0.95))[0]
            plants.pebble(stones, "pebbles", vec(x, float(height(x, z)) - 0.01, z), rng.uniform(0.03, 0.12), rng)
    scene.spread("Foliage", stones)
    reeds = [shared(plants.reeds, "reeds_%d" % k, k) for k in range(3)]
    spots = [(px + a * f * math.cos(t), pz + b * f * math.sin(t)) for t in (0.3, 0.55, 0.9, 1.3, 4.2, 4.5, 4.9, 5.3, 5.6, 3.6) for f in (0.86, 1.0)] + [brook.at(s, o)[0] for s, o in ((3.4, 0.8), (4.3, -0.8), (11.5, 0.8), (13.2, -0.8), (15.5, 0.7))]
    for k, (x, z) in enumerate(spots):
        x, z = x + rng.uniform(-0.15, 0.15), z + rng.uniform(-0.15, 0.15)
        put(reeds[k % 3], x, z, k, rng.uniform(0.8, 1.15), "Foliage", lift=-0.02)


def mud():
    """Trampled and wet, between the water and the grass."""
    m, (px, pz, a, b) = Mesh("mud"), POND

    def strip(inner, outer, closed=False):
        """From one line of points to another, sinking into the ground at both edges."""
        rows = []
        for f in (0, 0.25, 0.55, 0.85, 1):
            x, z = (inner + (outer - inner) * f).T
            rows.append(np.stack([x, height(x, z) + (0.010 + 0.006 * np.sin(23 * x) * np.cos(27 * z) if 0 < f < 1 else -0.01), z], 1))
        if np.cross(rows[0][1] - rows[0][0], rows[-1][0] - rows[0][0])[1] < 0:
            rows = [r[::-1] for r in rows]
        m.grid("mud", rows, [r[:, ::2] for r in rows] if not closed else [np.concatenate([r, r[:1]])[:, ::2] for r in rows], closed=closed)
    t = np.linspace(0, 2 * math.pi, 150, endpoint=False)
    round_ = np.stack([np.cos(t), np.sin(t)], 1) * (a, b)
    ragged = 1.24 + 0.05 * np.sin(7 * t) + 0.05 * np.sin(17 * t + 1) + 0.03 * np.sin(41 * t)
    strip((px, pz) + round_ * 0.95, (px, pz) + round_ * ragged[:, None], True)
    S = np.arange(1.2, brook.length - 0.4, 0.12)
    for side in (-1, 1):
        far = 0.98 + 0.12 * np.sin(2.1 * S + side) + 0.07 * np.sin(7 * S) + 0.03 * np.sin(19 * S)
        strip(np.array([brook.at(s, side * 0.45)[0] for s in S]), np.array([brook.at(s, side * o)[0] for s, o in zip(S, far)]))
    scene.spread("Foliage", m)


def afloat():
    """Leaves the wind gathered on one side, and lily pads."""
    m, (px, pz, a, b), level = Mesh("lily_pads"), POND, pond_level() + 0.002
    for k in range(130):
        t, f = rng.normal(2.6, 0.9), 1 - abs(rng.normal(0, 0.16))
        x, z = px + a * f * math.cos(t), pz + b * f * math.sin(t)
        color = ("leaf_red", "leaf_orange", "leaf_yellow")[k % 3]
        scene.add("Foliage", shared(plants.fallen_leaf, "%s_%d" % (color, k % 2), color, 50 + k % 2, 0.085 + 0.016 * (k % 2)), x, level, z, rng.uniform(0, 6.28), 1.0, UP)
    for u, v in ((0.45, -0.40), (-0.35, 0.55)):
        for _ in range(16):
            x, z, r, turn = px + a * u + rng.normal(0, 0.42), pz + b * v + rng.normal(0, 0.28), rng.uniform(0.06, 0.13), rng.uniform(0, 6.28)
            edge = [vec(x + r * math.cos(-t - turn), level + rng.uniform(0, 0.004), z + r * math.sin(-t - turn)) for t in np.linspace(0.18, 6.1, 18)]
            for p, q in zip(edge, edge[1:]):
                m.face("lily", [(x, level + 0.001, z), p, q])
    scene.add("Foliage", m)


def furniture():
    pads = Mesh("bench_pads")
    for x, z, yaw in BENCHES:               # on a level slab, the bin beside it
        slab(pads, "concrete", x, z, yaw, -1.0, 1.55, -0.45, 0.45)
        put(shared(props.park_bench, "park_bench"), x, z, yaw, lift=0.02, clear=0.9)
        right, _ = frame(yaw)
        put(shared(props.litter_bin, "litter_bin"), x + 1.2 * right[0], z + 1.2 * right[1], lift=0.02, clear=0.4)
    scene.add("Solid", pads)
    put(shared(props.picnic_table, "picnic_table"), *PICNIC, 0.4, clear=1.3)
    put(props.seesaw("seesaw"), *SEESAW, clear=1.7)
    put(shared(props.street_lamp, "street_lamp"), *trail.at(BRIDGE + 4.0, trail_half(0) + 0.7)[0], clear=0.3)
    on_street(props.park_sign("park_sign"), 154.6, -WALK - 1.0, math.pi + 0.35)
    on_street(props.arrow_sign("short_cut", "sign_short_cut"), 148.6, -WALK - 0.4, math.pi + 0.2)
