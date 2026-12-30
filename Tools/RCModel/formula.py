"""Willspeed's "Formula" shell, the same drawing on both Fast Fox cars: narrow between the inboard shocks, two humps and
two side fins at the tail. Drawn on the B7 Fast Fox from the product photos.
"""
import math

import materials
from shell import Label, Recess, Shell

# Feature lines of the shell: line number -> its (y, x, z) points, from front to rear.
CREASES = {
    0: [(-134, 25, 47), (-100, 31, 43), (-72, 36, 40), (-60, 46, 33), (-22, 48, 32), (-8, 45, 34), (30, 38, 41), (70, 33, 50),
        (96, 31, 60)],  # sill
    1: [(-138, 26, 53), (-100, 33, 49), (-72, 38, 46), (-58, 47, 43), (-20, 49, 43), (0, 45.5, 46), (30, 38.5, 52), (70, 34, 61),
        (108, 32, 70)],  # lower side
    2: [(-142, 25, 57), (-100, 32.5, 56), (-72, 38, 54), (-50, 44, 54), (-15, 45, 56), (15, 40.5, 60), (40, 36, 67), (70, 33.5, 74),
        (128, 31, 79)],  # shoulder
    3: [(-144, 21, 60), (-100, 27, 61.5), (-72, 32, 62), (-45, 34, 62), (0, 33, 64), (40, 31, 70), (70, 29.5, 76), (134, 28, 82)],  # wall foot
    3.2: [(-144.5, 19, 61), (-100, 25, 63.5), (-72, 29.5, 64.5), (-45, 30.5, 65), (0, 29.5, 66.5), (40, 28.8, 71.5), (70, 28, 77),
          (135, 26.5, 82.5)],  # window base
    3.95: [(-145, 16.5, 61.5), (-100, 22, 65), (-74, 26, 67), (-40, 21.5, 82), (-10, 22, 82), (25, 23.5, 78), (70, 25.5, 78),
           (135, 24.5, 82.5)],  # window top
    4.3: [(-145, 13.5, 62), (-100, 19, 66), (-75, 23.5, 68), (-38, 18.5, 86.5), (-10, 19, 86), (25, 20.5, 81.5), (70, 21.5, 79),
          (118, 21.5, 80)],  # roof edge
    4.6: [(-145, 11.5, 62), (-100, 16, 66), (-75, 20.5, 68), (-38, 15.5, 87), (-10, 16, 86.3), (25, 17, 81.5), (62, 17.5, 77.5),
          (110, 18, 74)],  # fin foot
    4.8: [(-145, 10, 62), (-100, 14, 66), (-75, 17.5, 68), (-38, 13.5, 87), (-10, 14, 86.3), (25, 15, 81.8), (62, 15.8, 80), (112, 16, 81)],  # hump
    5.3: [(-145, 7, 62), (-100, 9, 66), (-75, 11, 68.1), (-38, 8.5, 87.3), (-10, 9, 86.6), (25, 9, 82), (62, 8.5, 80), (112, 8, 81)],  # hump, inside
    5.6: [(-145, 4, 62.1), (-100, 5.5, 66.1), (-75, 7, 68.2), (-38, 5.5, 87.4), (-10, 5.5, 86.7), (25, 6, 81.8), (62, 6, 75), (102, 5.5, 72)],  # tunnel
    6: [(-145, 0, 62.2), (-100, 0, 66.2), (-75, 0, 68.3), (-38, 0, 87.5), (-10, 0, 86.8), (25, 0, 81.6), (62, 0, 74.5), (100, 0, 71.5)],  # centre
}
WINDSHIELD = [(-72, 4.5), (-41, 4.5), (-41, 7), (-72, 7)]
SIDE_WINDOW = [(-68, 3.24), (-42, 3.9), (-2, 3.9), (26, 3.3), (10, 3.24)]


def fade(start, end, y0, y1, line0, line1, steps=10):
    """An airbrushed blend from start at y0 to end at y1, between two feature lines."""
    width = (y1 - y0) / steps
    return [(start + (end - start) * (i + .5) / steps, [(y0 + i * width, line0), (y1, line0), (y1, line1), (y0 + i * width, line1)])
            for i in range(steps)]


def honeycomb(color, lines, y0, y1, line0, line1, size):
    """Hexagons drawn in thin lines between two feature lines; size is their pitch in mm, on panels of 12 mm per line."""
    shapes, rise = [(lines, [(y0, line0), (y1, line0), (y1, line1), (y0, line1)])], size / 12
    for column in range(int((y1 - y0) / (size * .87)) + 1):
        for row in range(int((line1 - line0) / rise) + 1):
            y, line = y0 + column * size * .87, line0 + (row + column % 2 / 2) * rise
            if line <= line1 + rise / 2:
                shapes.append((color, [(y + .53 * size * math.cos(a), line + .53 * rise * math.sin(a))
                                       for a in (math.pi / 3 * k for k in range(6))]))
    return shapes


def fox(y, coat, outline, size=1.0):
    """A fox's head on the centre line of the nose, looking forward: half of it, the shell mirrors the rest."""
    at = lambda points: [(y + dy * size, 6 - half * size * .115) for dy, half in points]
    return [(outline, at([(-12, 0), (-10, 2.6), (-2, 5.6), (4, 9.6), (13, 10.6), (9, 5.4), (7.4, 0)])),
            (coat, at([(-10.4, 0), (-8.8, 1.8), (-1.4, 4.6), (4.6, 8.4), (11, 9.2), (7.6, 4.8), (6, 0)])),
            (outline, at([(-10.4, 0), (-9.4, 1.4), (-7.6, 1), (-7.4, 0)])),
            (outline, at([(-1.4, 1.7), (1.2, 4.6), (1.8, 2.2)]))]


def formula(shapes, labels, shift=(0, 0), width=1.0):
    """The shell moved by shift (y, z) in mm, its livery with it."""
    dy, dz = shift
    moved = lambda polygon: [(y + dy, line) for y, line in polygon]
    creases = {n: [(y + dy, x * width, z + dz) for y, x, z in points] for n, points in CREASES.items()}
    for label in labels:
        label.center = (label.center[0] + dy, label.center[1])
    return Shell(creases, [shapes[0]] + [(color, moved(polygon)) for color, polygon in shapes[1:]], labels,
                 [Recess(moved(WINDSHIELD), .8), Recess(moved(SIDE_WINDOW), .8)])


BLACK, WHITE, SILVER = (materials.srgb(c) for c in ("060607", "f1f1f3", "aeb7c2"))


def lettering(color, outline, side):
    """side: (y, girth) of the side lettering's middle."""
    return [Label("WILLSPEED", side, (42, 5), color, outline, tilt=8), Label("FAST FOX", (side[0] + 2, side[1] - 9), (38, 6), color, outline, tilt=8)]
