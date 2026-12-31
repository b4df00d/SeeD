"""Willspeed's "Formula" shell, the same drawing on both Fast Fox cars: narrow between the inboard shocks, two humps and
two side fins at the tail. Drawn on the B7 Fast Fox from the product photos.
"""
import math

import materials
from shell import Label, Recess, Shell

# Feature lines of the shell: line number -> its (y, x, z) points, from front to rear.
CREASES = {
    0: [(-134, 28, 47), (-127, 29.3, 46.5), (-123, 30, 51.5), (-112, 31.5, 51), (-106, 33, 44), (-98, 34, 42.5), (-72, 38, 42), (-62.5, 44, 41.5), (-59.5, 56.6, 26), (-16, 56.6, 26), (-13, 50.5, 38), (4, 50, 38),
        (25, 48.7, 38), (35, 40, 40), (52, 36.5, 41), (74, 34.5, 42), (84, 32.5, 49), (96, 31, 60)],  # sill
    1: [(-135, 28.5, 51), (-127, 29.8, 51.5), (-123, 30.2, 54), (-112, 32, 53.5), (-104, 33.5, 49.5), (-72, 39, 47), (-62.5, 45, 46), (-58.5, 53.4, 44), (-18, 53.8, 44), (-10, 51, 48), (4, 50, 48.5),
        (24.5, 47.6, 47.5), (33, 41, 50), (52, 36.5, 55), (70, 34, 61), (108, 32, 70)],  # lower side
    2: [(-136, 27, 55.5), (-118, 30.3, 57.8), (-100, 32.5, 57), (-72, 38, 54), (-50, 44, 54), (-15, 45, 56), (15, 40.5, 60), (40, 36, 67), (70, 33.5, 74),
        (128, 31, 79)],  # shoulder
    3: [(-136.5, 23.5, 59), (-129, 24.6, 63), (-100, 28.3, 66), (-78, 31.5, 65), (-45, 34, 62), (0, 33, 64), (40, 31, 70), (70, 29.5, 76), (134, 28, 82)],  # wall foot, crest of the front fender
    3.2: [(-137, 19.6, 57.4), (-129, 20.4, 59.6), (-100, 23.6, 61.6), (-80, 27.2, 63.4), (-72, 29.5, 64.5), (-45, 30.5, 65), (0, 29.5, 66.5), (40, 28.8, 71.5), (70, 28, 77),
          (135, 26.5, 82.5)],  # window base, groove along the bonnet
    3.95: [(-145.5, 17.6, 61.4), (-140, 18, 63), (-100, 21.4, 65.6), (-74, 26, 67), (-40, 21.5, 82), (-10, 22, 82), (25, 23.5, 78), (70, 25.5, 78),
           (135, 24.5, 82.5)],  # window top
    4.3: [(-145.5, 14.4, 61.8), (-140, 14.8, 63.2), (-100, 18.2, 66.2), (-75, 23.5, 68), (-38, 18.5, 86.5), (-10, 19, 86), (25, 20.5, 81.5), (70, 21.5, 79),
          (118, 21.5, 80)],  # roof edge
    4.6: [(-145.5, 11.5, 61.9), (-140, 12, 63.4), (-100, 15.2, 66.4), (-75, 20.5, 68), (-38, 15.5, 87), (-10, 16, 86.3), (25, 17, 81.5), (62, 17.5, 77.5),
          (110, 18, 74)],  # fin foot
    4.8: [(-145.5, 10, 62), (-140, 10.4, 63.5), (-100, 13.4, 66.5), (-75, 17.5, 68), (-38, 13.5, 87), (-10, 14, 86.3), (25, 15, 81.8), (62, 15.8, 80), (112, 16, 81)],  # hump
    5.3: [(-145.5, 7, 62), (-140, 7.2, 63.5), (-100, 8.8, 66.6), (-75, 11, 68.1), (-38, 8.5, 87.3), (-10, 9, 86.6), (25, 9, 82), (62, 8.5, 80), (112, 8, 81)],  # hump, inside
    5.6: [(-145.5, 4, 62.1), (-140, 4.2, 63.6), (-100, 5.4, 66.7), (-75, 7, 68.2), (-38, 5.5, 87.4), (-10, 5.5, 86.7), (25, 6, 81.8), (62, 6, 75), (102, 5.5, 72)],  # tunnel
    6: [(-145.5, 0, 62.2), (-140, 0, 63.7), (-100, 0, 66.8), (-75, 0, 68.3), (-38, 0, 87.5), (-10, 0, 86.8), (25, 0, 81.6), (62, 0, 74.5), (100, 0, 71.5)],  # centre
}
WINDSHIELD = [(-72, 4.95), (-68, 4.95), (-68, 4.5), (-41, 4.5), (-41, 7), (-72, 7)]
WINDSHIELD_FRAME = [(-75, 4.82), (-70.5, 4.82), (-70.5, 4.38), (-38.5, 4.38), (-38.5, 6.1), (-75, 6.1)]
SIDE_WINDOW = [(-68, 3.24), (-42, 3.9), (-2, 3.9), (26, 3.3), (10, 3.24)]


def fade(start, end, y0, y1, line0, line1, steps=30):
    """An airbrushed blend from start at y0 to end at y1, between two feature lines."""
    width = (y1 - y0) / steps
    return [(start + (end - start) * (i + .5) / steps, [(y0 + i * width, line0), (y1, line0), (y1, line1), (y0 + i * width, line1)])
            for i in range(steps)]


def ellipse(y, line, length, height, count=32):
    """length along y in mm, height in feature lines."""
    return [(y + length / 2 * math.cos(a), line + height / 2 * math.sin(a)) for a in (2 * math.pi * k / count for k in range(count))]


def honeycomb(color, lines, panel, size):
    """The hexagons that fit in a panel, drawn in thin lines; size is their pitch in mm, on panels of 12 mm per line."""
    (y0, line0), (y1, line1) = (tuple(pick(p[k] for p in panel) for k in (0, 1)) for pick in (min, max))
    rise = size / 12
    centers = [(y0 + column * size * .87, line0 + (row + column % 2 / 2) * rise)
               for column in range(int((y1 - y0) / (size * .87)) + 1) for row in range(int((line1 - line0) / rise) + 1)]
    cells = lambda radius: [ellipse(*center, 2 * radius * size, 2 * radius * rise, 6) for center in centers if inside(center, panel)]
    return [(color, panel)] + [(lines, cell) for cell in cells(.62)] + [(color, cell) for cell in cells(.53)]


def inside(point, polygon):
    y, line = point
    crossed = [y < (b[0] - a[0]) * (line - a[1]) / (b[1] - a[1]) + a[0]
               for a, b in zip(polygon, polygon[1:] + polygon[:1]) if (a[1] > line) != (b[1] > line)]
    return sum(crossed) % 2 == 1


def badge(y, color, ground):
    """The oval around the WS of the bonnet."""
    return [(color, ellipse(y, 6, 11, 1.9)), (ground, ellipse(y, 6, 10, 1.74))]


def fox(y, coat, size=1.0):
    """The kit's fox head in profile, seen from the right of the car: points as (forwards, left) in mm."""
    head = [(-12, 7), (-8, 8.5), (-8.5, 12.5), (-1, 11.6), (5, 12), (10, 13.4), (12, 10.7), (11.6, 7.6), (8, 7), (7.3, 4), (8.4, 1.6),
            (10.2, 1), (10.8, -2), (7.3, -3.6), (2.3, -4.5), (-.6, -10.7), (-1.3, -6.2), (-5.6, -9.3), (-4.9, -4.5), (-9.9, -6.2),
            (-7, -.9), (-11.6, -1.8), (-7.7, 2.7), (-10.3, 5.4)]
    fur = [(-10, 6.6), (-6.3, 7.7), (-7, 11), (-1.3, 9.8), (8, 11.6), (10.2, 11.8), (9.4, 9), (5.8, 8), (4, 4.5), (2.3, .9), (.9, -3.6),
           (-1.3, -4.4), (-3.4, -1.8), (-5.6, .9), (-7.7, 5.4)]
    cheek = [(4, 7.1), (6.8, 7.4), (5.9, 4.8), (6.9, .8), (8.7, 0), (9, -1.6), (5.8, -2.6), (3, -3), (3.7, .9), (2.3, 3.6)]
    ear = [(-6, 10), (-2.6, 8.8), (-4.8, 7.6)]
    eye = [(1.6, 9.4), (4.4, 8.9), (2.4, 7.8)]
    return [(color, [(y - forwards * size, left * size - 2) for forwards, left in polygon])
            for color, polygon in ((BLACK, head), (coat, fur), (WHITE, cheek), (BLACK, ear), (BLACK, eye))]


def formula(shapes, labels, decals, shift=(0, 0), width=1.0):
    """The shell moved by shift (y, z) in mm, its livery with it."""
    dy, dz = shift
    moved = lambda polygon: [(y + dy, other) for y, other in polygon]
    creases = {n: [(y + dy, x * width, z + dz) for y, x, z in points] for n, points in CREASES.items()}
    for label in labels:
        label.center = (label.center[0] + dy, label.center[1])
    return Shell(creases, [shapes[0]] + [(color, moved(polygon)) for color, polygon in shapes[1:]], labels,
                 [Recess(moved(WINDSHIELD), .8), Recess(moved(SIDE_WINDOW), .8)], (), [(color, moved(polygon)) for color, polygon in decals])


BLACK, WHITE, SILVER = (materials.srgb(c) for c in ("060607", "f1f1f3", "aeb7c2"))


def lettering(color, outline, side):
    """side: (y, mm from the centre line) of the side lettering's middle."""
    return [Label("WILLSPEED", side, (42, 5), color, outline, tilt=4), Label("FAST FOX", (side[0] + 2, side[1] - 9), (38, 6), color, outline, tilt=4)]
