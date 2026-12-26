# What the cars hit in place of what they see: jumps and small objects without steps, their edges
# sunk in the ground. A 1/10 tire stops dead on a vertical face as low as 2 cm.
import math
import numpy as np
from gltf import Mesh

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


def curved(z0, z1, h0, h1, bend, steps=10):
    """props.wedge's profile, with a softer foot."""
    t = np.linspace(0.12, 1, steps)
    return [(z0 - 0.20, -0.012)] + [(z0 + (z1 - z0) * k, h0 + (h1 - h0) * k ** (1 + bend)) for k in t]


def turned(name, profile, sides=16):
    m = Mesh(name)
    m.lathe("asphalt", profile, sides)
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
    mirrored = lambda half: half + [(-z, y) for z, y in half[::-1]]
    return {
        "plywood": block("collider_plywood", [(-1.0, -0.012), (-0.6, 0.050), (0.75, 0.298), (1.30, 0.188), (1.302, SUNK)], 1.5),
        "pallets": block("collider_pallets", mirrored([(-3.55, -0.012), (-3.1, 0.050), (-1.5, 0.306)]), 2.4),
        "loading_ramp": block("collider_loading_ramp", [(-3.25, -0.012), (-2.8, 0.036), (3.0, 0.735), (3.02, SUNK)], 2.04),
        "kicker": block("collider_kicker", curved(-0.65, 0.65, 0.004, 0.37, 0.8) + [(1.05, SUNK)], 1.2),
        "grass_ramp": block("collider_grass_ramp", mirrored([(-1.4, -0.02), (-1.0, 0.021), (-0.25, 0.15)]), 1.7),
        "pool_takeoff": block("collider_pool_takeoff", [(-1.45, -0.09)] + curved(-0.9, 0.9, 0.004, 0.365, 0.5) + [(1.05, SUNK)], 2.2),
        "pool_landing": block("collider_pool_landing", [(-1.25, SUNK), (-1.1, 0.27), (1.0, 0.030), (1.65, -0.09)], 2.4),
        "kiddie_pool": turned("collider_pool", [(1.30, SUNK), (0.96, 0.235), (0.86, 0.235), (0.45, 0.10), (0, 0.09)], 24),
        "kerb_ramp_1": props.kerb_ramp("collider_kerb_ramp_1", 1, 0.24), "kerb_ramp_-1": props.kerb_ramp("collider_kerb_ramp_-1", -1, 0.24),
        "sandbox": sandbox("collider_sandbox", props),
        "sandbox_takeoff": block("collider_sandbox_takeoff", [(-1.15, -0.05)] + curved(-0.75, 0.75, 0.004, 0.365, 0.4) + [(0.95, SUNK)], 1.5),
        "sand_mould": turned("collider_sand_mould", [(0.17, -0.02), (0.07, 0.12), (0, 0.13)], 10), "sand_castle": turned("collider_castle", [(0.46, -0.05), (0.20, 0.17), (0, 0.20)], 12),
        "footbridge": deck("collider_footbridge", (-props.BRIDGE_LONG / 2, 0, props.BRIDGE_LONG / 2, props.BRIDGE_HALF), props.bridge_top),
        "rock_0": rock, "rock_1": rock, "rock_2": rock, "manhole": None, "storm_drain": None}
