# What the cars hit in place of what they see: jumps and small objects without steps, their edges
# sunk in the ground. A 1/10 tire stops dead on a vertical face as low as 2 cm.
import math
import numpy as np
from gltf import Mesh
from layout import HOP, KICK, LEAP, POOL, POOL_LONG

SUNK = -0.03


def block(name, profile, width, side=0.1):
    """profile: (z, y) along the drive, its ends below the ground. The flanks stay upright: a slope there would roll over a car that misses the ramp."""
    rows = []
    for z, y in profile[::-1]:
        half, out = width / 2, side * max(y, 0)
        rows.append([(-half - out, SUNK, z), (-half, y, z), (half, y, z), (half + out, SUNK, z)])
    m = Mesh(name)
    m.grid("asphalt", rows)
    return m


def deck(name, size, top):
    """Flat across, with a rail on each side that starts and ends in the ground."""
    start, _, end, half = size
    rows = []
    for z in np.concatenate([[end + 0.5], np.linspace(end, start, 45), [start - 0.5]]):
        sunk = -0.09 if z > end or z < start else 0.0
        rail = 0.10 * min(1, max(0, min(z - start, end - z)) / 0.6)
        rows.append([(x, float(top(np.clip(x, -half, half), z)) + sunk + y, z) for x, y in
                     ((-half - 0.12, -0.35), (-half - 0.10, rail), (-half - 0.02, rail), (-half, 0), (0, 0), (half, 0), (half + 0.02, rail), (half + 0.10, rail), (half + 0.12, -0.35))])
    m = Mesh(name)
    m.grid("asphalt", rows)
    return m


def stairs(name, start, end, half, top, treads):
    """A ramp that ends in the ground, and the steps beside it: (x0, x1, height, z0, z1)."""
    m = Mesh(name)
    m.grid("asphalt", [[(x, float(top(x, z)) + y - 0.09 * (z > end), z) for x, y in ((-half, -0.35), (-half, 0), (0, 0), (half, 0), (half, -0.35))] for z in np.concatenate([[end + 0.5], np.linspace(end, start, 30)])])
    for x0, x1, y, z0, z1 in treads:
        m.box("asphalt", (x0, y - 0.3, z0), (x1, y, z1))
    return m


def curved(z0, z1, h0, h1, bend, steps=10):
    """props.wedge's profile, with a softer foot."""
    t = np.linspace(0.12, 1, steps)
    return [(z0 - 0.20, -0.012)] + [(z0 + (z1 - z0) * k, h0 + (h1 - h0) * k ** (1 + bend)) for k in t]


def turned(name, profile, sides=16):
    m = Mesh(name)
    m.lathe("asphalt", profile, sides)
    return m


def pool(name):
    """Who falls short lands in the shallows and can climb out again: the bottom is a hand under the water, and rises to the ring."""
    _, radius, high = POOL
    return turned(name, [(radius + 0.06, SUNK), (radius + 0.05, 0.40), (radius - 0.03, high - 0.02), (radius - 0.16, high - 0.01), (radius - 0.85, high - 0.21), (0, high - 0.23)], 40).lengthen(POOL_LONG)


def trampoline(name, props):
    """A slab on its feet: there is room for a car below."""
    radius, high = HOP
    m = turned(name, [(0.01, high - 0.05), (radius - 0.06, high - 0.10), (radius + 0.02, high - 0.05), (radius - 0.02, high + 0.03), (radius - 0.32, high + 0.02), (0, high - 0.02)], 40)
    for k in range(4):
        p, q = ([(radius - 0.05) * f(k * math.pi / 2 + side * props.HOP_LEG) for f in (math.cos, math.sin)] for side in (-1, 1))
        for x, z in (p, q):
            m.cylinder("asphalt", (x, SUNK, z), 0.03, high - 0.05, 8)
        m.beam("asphalt", (p[0], 0.0, p[1]), (q[0], 0.0, q[1]), 0.05, 0.10)
    return m


def sandbox(name, props):
    """The sand without its ripples, and a frame a car climbs from both sides."""
    x, z = props.SAND
    line = lambda half: [-half - 0.24, -half - 0.05, *np.linspace(-half + 0.08, half - 0.08, 9), half + 0.05, half + 0.24]
    X, Z = line(x), line(z)
    last = lambda k, n: min(k, n - 1 - k)

    def y(i, j):
        ring = min(last(i, len(Z)), last(j, len(X)))
        return SUNK if ring == 0 else 0.165 if ring == 1 else props.sand_height(X[j], Z[i])
    m = Mesh(name)
    m.grid("asphalt", [[(X[j], y(i, j), Z[i]) for j in range(len(X))] for i in range(len(Z))[::-1]])
    return m


def jumps(props):
    """By the name of the prop. None: too thin to be felt."""
    rock = turned("collider_rock", [(1.7, -0.25), (1.1, 0.45), (0.5, 0.85), (0, 0.93)], 12)
    bale = props.Mesh("collider_bale")
    bale.box("asphalt", *([s * props.BALE[0] / 2, y, s * props.BALE[2] / 2] for s, y in ((-1, SUNK), (1, props.BALE[1]))))
    leap = (LEAP[1] - LEAP[0]) / 2
    mirrored = lambda half: half + [(-z, y) for z, y in half[::-1]]
    return {
        "plywood": block("collider_plywood", [(-1.0, -0.012), (-0.6, 0.050), (0.75, 0.298), (1.30, 0.188), (1.302, SUNK)], 1.5),
        "pallets": block("collider_pallets", mirrored([(-3.55, -0.012), (-3.1, 0.050), (-1.5, 0.306)]), 2.4),
        "loading_ramp": block("collider_loading_ramp", [(-3.35, -0.05), (-2.8, 0.036), (3.0, 0.735), (3.02, SUNK)], 2.44),
        "kicker": block("collider_kicker", curved(-0.65, 0.65, 0.004, 0.25, 0.8) + [(1.05, SUNK)], 2.6),
        "lawn_ramp": block("collider_lawn_ramp", [(-leap - 0.50, -0.05)] + curved(-leap, leap, 0.004, LEAP[2] + 0.005, 0.0) + [(leap + 0.10, SUNK)], 2.8),
        "trampoline": trampoline("collider_trampoline", props),
        "pool_takeoff": block("collider_pool_takeoff", [(-1.60, -0.09)] + curved(-1.0, 1.0, 0.004, KICK[2] + 0.005, 0.4) + [(1.15, SUNK)], 2.2),
        "inflatable_pool": pool("collider_inflatable_pool"),
        "kiddie_pool": turned("collider_pool", [(1.30, SUNK), (0.96, 0.235), (0.86, 0.235), (0.45, 0.10), (0, 0.09)], 24),
        "straw_bale_0": bale, "straw_bale_1": bale, "straw_bale_2": bale,
        "sandbox": sandbox("collider_sandbox", props),
        "sandbox_takeoff": block("collider_sandbox_takeoff", [(-1.85, -0.05)] + curved(-1.45, 0.0, 0.004, props.HEAP, 0.4) + [(0.35, 0.10)], 1.8),
        "sand_mould": turned("collider_sand_mould", [(0.17, -0.02), (0.07, 0.12), (0, 0.13)], 10), "sand_castle": turned("collider_castle", [(0.46, -0.05), (0.20, 0.17), (0, 0.20)], 12),
        "footbridge": deck("collider_footbridge", (-props.BRIDGE_LONG / 2, 0, props.BRIDGE_LONG / 2, props.BRIDGE_HALF), props.bridge_top),
        "rock_0": rock, "rock_1": rock, "rock_2": rock, "manhole": None, "storm_drain": None}
