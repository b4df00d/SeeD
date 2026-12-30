"""Rear hub and wing of the B7.1, which the B84 uses too. Placed where the B7.1 carries them."""
import math

import numpy as np

import geometry as g
from geometry import at, ball, beam, box, cyl, frame, hull, lathe, move, plate, rot, ring
from hardware import ball_stud, bearing, socket_screw
from mathutils import Vector


def rear_hub(axle, camberOuter, joint, hexLength):
    """Left HRC hub 92412, link mount, CVA from the diff joint, and clamping hex."""
    x0, x1, y, z = 84, 98.5, axle.y, axle.z
    face = 100 + hexLength
    cyl("HubCarrier", "NylonBlack", (x0, y, z), (x1, y, z), 10.5, 1.2)
    cyl("HubCarrier", "NylonBlack", (95, 134.4, 28), (95, 151.6, 28), 5, .8)
    box("HubCarrier", "NylonBlack", (93.5, y, 34), (9, 15, 12), 1.5)
    bearing((x1 + .1, y, z), (x1 - 4, y, z), 7.5, 4)
    for dy in (-8, 8):
        beam("HubCarrier", "NylonBlack", [(91, y + dy * .8, z + 4), (91, y + dy, z + 13.5)], 7.5, 7, up=(1, 0, 0), smooth=1)
        cyl("HubCarrier", "NylonBlack", (87, y + dy, z + 13.5), (95.2, y + dy, z + 13.5), 4.4, .7)
        socket_screw('B', (95.2, y + dy, z + 13.5), (1, 0, 0), 9)
    with at(move(85.6, y, z + 13.5) @ rot('Y', 90)):
        plate("LinkMount", "Anodized", hull([(0, -8, 4.4), (0, 8, 4.4)]), 2.8, [], .4, 0)
    box("LinkMount", "Anodized", (88.5, 147, z + 16), (8, 8, 4), .8)
    ball_stud(camberOuter, (0, 0, -1), .6, 4)
    hub = Vector((88, y, z))
    cyl("DriveShaft", "SteelBlack", joint, hub, 2.1, .3)
    ball("DriveShaft", "SteelBlack", joint, 4.1)
    cyl("DriveShaft", "Steel", joint + Vector((0, 0, -6)), joint + Vector((0, 0, 6)), 1, .2)
    cyl("DriveShaft", "SteelBlack", hub + Vector((-5, 0, 0)), hub + Vector((3, 0, 0)), 5.6, .8)
    cyl("Axle", "SteelBlack", (90, y, z), (face + 14, y, z), 2.45, .4)
    ring("Axle", "Anodized", (98.7, y, z), (100, y, z), 5, 2.5, 24)
    with at(frame((100, y, z), (face, y, z))):
        lathe("Axle", "Anodized", [(g.ngon(6, 11), 0), (g.ngon(6, 12), .5), (g.ngon(6, 12), hexLength - .5), (g.ngon(6, 11), hexLength)], 36)


# ---------------------------------------------------------------- rear wing

WING_FRONT, WING_REAR = 152.0, 219.0
WING_Z = 90.0
# Blade cross-section as (x, rise): flat centre, sloped side panel, upright lip.
WING_PROFILE = [(0, 0), (60, 0), (64, 1.5), (82, 19), (84.5, 23), (88.5, 44)]


def _smooth_max(a, b, k=5.0):
    h = max(k - abs(a - b), 0) / k
    return max(a, b) + h * h * k / 4


def wing_height(x, y):
    xs, rises = zip(*WING_PROFILE)
    side = float(np.interp(abs(x), xs, rises))
    t = (y - WING_FRONT) / (WING_REAR - WING_FRONT)
    kick = 23.0 * max(0.0, (t - 0.42) / 0.58) ** 1.35
    z = WING_Z + (_smooth_max(side, kick) if kick and side else side + kick)
    # Pressed stiffening beads
    if 18 < abs(x) < 57:
        bead = min(abs(math.hypot(abs(x) - 24, y - 166) - 15) if y > 166 and abs(x) > 24 else 9,
                   abs(y - 187) + max(0, abs(abs(x) - 40) - 13), abs(y - 182) + max(0, abs(abs(x) - 40) - 13),
                   abs(abs(x) - 50) + max(0, abs(y - 172) - 14))
        z += 1.2 * (1 - min(bead / 2.0, 1) ** 2)
    return z


LETTERING = (("ASSOCIATED", 17, 7, 0, 0.55), ("TEAM", 5.5, -49, 3.5, 0.15))


def rear_wing(lettering=LETTERING):
    xs = [p[0] for p in WING_PROFILE]
    half = np.unique(np.concatenate([np.linspace(0, 60, 61), np.linspace(60, 82, 16), np.linspace(82, xs[-1], 10)]))
    columns = np.concatenate([-half[:0:-1], half])
    rows = 64
    grid = []
    for r in range(rows + 1):
        row = []
        for x in columns:
            corner = max(0.0, abs(x) - 82) / 6.5
            front, rear = WING_FRONT - 4 * min(1, max(0, abs(x) - 60) / 22) + 5 * corner, WING_REAR - 9 * corner
            y = front + (rear - front) * r / rows
            row.append((x, y, wing_height(x, y)))
        grid.append(row)
    g.sheet("Blade", "LexanClear", grid, 0.9)
    y = 203
    slope = math.degrees(math.atan2(wing_height(0, 210) - wing_height(0, 196), 14))
    for text, size, x, dy, bold in lettering:
        for mat, grow, lift in (("LabelBlack", 1.2, 1.3), ("LabelWhite", 0.0, 1.55)):
            with g.at(g.move(x, y, wing_height(0, y) + lift) @ g.rot('X', slope) @ g.move(0, dy, 0)):
                g.text("Lettering", mat, text, size, 0.15, 0.2, bold + grow, 0.98)


def wing_mount():
    """Two arms from the gearbox upright, buttons and the butterfly plate that clamps the blade."""
    for s in (-1, 1):
        z = wing_height(12, 178)
        beam("WingMount", "NylonBlack", [(s * 10, 153, 70, 6, 12), (s * 11, 161, 76, 5, 10), (s * 12, 170, 82, 6, 7),
                                         (s * 12, 178, z - 4, 9, 5)], smooth=4)
        tilt = move(s * 12, 178, z) @ rot('X', 4)
        with at(tilt):
            cyl("WingMount", "NylonBlack", (0, 0, -5), (0, 0, -1.4), 7, .8)
            cyl("WingButtons", "NylonBlack", (0, 0, .8), (0, 0, 5), 7.8, 1.6, 32)
            socket_screw('B', (0, 0, 4.4), (0, 0, 1), 10)
    z = wing_height(0, 184)
    beam("WingButtons", "NylonBlack", [(-12, 181, z + 2.8), (-7, 186.5, z + 3), (7, 186.5, z + 3), (12, 181, z + 2.8)], 9, 4.4,
         smooth=3, chamfer=1.4)
    box("WingMount", "NylonBlack", (0, 153.5, 71), (26, 3, 20), 1)
