# The garden's stairs: timber risers and gravel treads across the lane, after its western bend. Taken slowly, or in one jump.
import math
import numpy as np
import props
from gltf import Mesh
from layout import RISERS, STAIRS, Stairs, garden, stairs
from world import on_path, scene, unseen


def level_grid(rows):
    return [[(x, y, z) for x, z, y in row] for row in rows]


def build():
    flight, half = stairs[0], Stairs.HALF
    m, felt = Mesh("garden_stairs"), Mesh("collider_garden_stairs")
    for k, (a, b, y) in enumerate(flight.treads):
        across = np.linspace(-half, half, 9)
        gravel = level_grid([[(*garden.at(s, o)[0], y) for s in np.linspace(a, b - 0.13, 8)] for o in across])
        m.grid("gravel", gravel, [[(s, -o) for s in np.linspace(a, b - 0.13, 8)] for o in across])
        for o0, o1 in ((-half, -0.35 + 0.7 * (k % 2)), (-0.35 + 0.7 * (k % 2) + 0.006, half)):       # two sleepers, their joint not above the last one
            p, q = (garden.at(b - 0.065, o)[0] for o in (o0, o1))
            low = y - flight.rise - 0.10
            m.beam("wood_dark" if k % 2 else "wood_grey", (p[0], (y + 0.006 + low) / 2, p[1]), (q[0], (y + 0.006 + low) / 2, q[1]), 0.13, y + 0.006 - low)
        for side in (-1, 1):                # stones hold the earth at both ends
            for j, s in enumerate(np.arange(a + 0.20, b, 0.44)):
                x, z, yaw = on_path(garden, s, side * (half + 0.13))
                props.stone(m, x, y - 0.30, z, yaw + math.pi / 2 + 0.05 * math.sin(7 * s), 0.43, 0.36 + 0.02 * math.sin(5 * s), 0.27, 11 * k + 3 * j + side + 1)
        rows = [(s, up) for s, up in ((a, y), (b, y), (b + 0.001, y - 0.4))]
        felt.grid("asphalt", level_grid([[(*garden.at(s, o)[0], up) for s, up in rows] for o in across]))
    scene.add("Detail", m)
    unseen.add("Colliders", felt)
    print("garden stairs: %d steps of %.0f cm from %.0f m" % (RISERS, 100 * flight.rise, STAIRS))
