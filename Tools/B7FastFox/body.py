"""The B7 Fast Fox's Formula shell: blue and pink, faded to white at both ends."""
import materials
from formula import SIDE_WINDOW, SILVER, WHITE, WINDSHIELD, BLACK, fade, formula, fox, honeycomb, lettering
from shell import Label

BLUE, SKY, PINK, ROSE, SMOKE, ORANGE = (materials.srgb(c) for c in ("0a68de", "58b0f4", "f531a5", "f9b4dc", "23262b", "e8481c"))

SHAPES = [
    BLUE,
    *honeycomb(BLUE, SKY, -36, 6, 4.35, 5.3, 6),
    *honeycomb(BLUE, SKY, -108, -78, 4.9, 6.1, 6),
    # Swooshes along the sides and the roof
    (SILVER, [(-96, 2.7), (-74, 2.35), (-40, 2.5), (-10, 3.0), (14, 3.15), (-14, 2.75), (-44, 2.3), (-76, 2.1)]),
    (SILVER, [(-30, 4.1), (0, 4.15), (40, 3.6), (84, 3.4), (40, 3.95), (4, 4.35)]),
    (SILVER, [(8, 2.9), (44, 2.5), (84, 2.2), (44, 2.3), (6, 2.6)]),
    (PINK, [(-108, 2.5), (-76, 1.62), (-20, 1.62), (30, 2.0), (66, 2.7), (62, 2.8), (28, 2.1), (-20, 1.7), (-76, 1.7)]),
    (PINK, [(4, 3.1), (40, 2.75), (72, 2.9), (76, 3.0), (40, 2.85), (8, 3.24)]),
    (PINK, [(-4, 4.0), (30, 3.75), (72, 3.9), (72, 3.98), (30, 3.85), (-2, 4.1)]),
    (PINK, [(10, 1.9), (40, 1.0), (70, .6), (92, 1.6), (70, 1.2), (44, 1.5), (18, 2.2)]),
    # The lower sill
    (PINK, [(-66, 0), (100, 0), (100, .55), (30, .8), (-20, .62), (-66, .7)]),
    (WHITE, [(-140, 0), (-24, 0), (-30, .35), (24, .42), (54, .2), (24, .6), (-24, .5), (-60, .55), (-140, .9)]),
    # The band with the kit's motto
    (PINK, [(-36, 5.3), (66, 5.3), (66, 6.1), (-36, 6.1)]),
    # Nose and tail, blended to white
    *fade(WHITE, PINK, -146, -98, 0, 3.6),
    *fade(WHITE, ROSE, -146, -106, 3.6, 6.1),
    (SILVER, [(56, 0), (60, 0), (52, 2.2), (66, 3.2), (58, 4.4), (68, 6.1), (64, 6.1), (54, 4.4), (62, 3.2), (48, 2.2)]),
    *fade(PINK, WHITE, 66, 100, 0, 6.1),
    (WHITE, [(100, 0), (136, 0), (136, 6.1), (100, 6.1)]),
    *fox(-124, ORANGE, BLACK),
    # Windows, open on the real shell
    (PINK, [(-73, 3.1), (-43, 4.02), (0, 4.02), (30, 3.32), (12, 3.12)]),
    (SMOKE, SIDE_WINDOW),
    (PINK, [(-75, 4.38), (-38.5, 4.38), (-38.5, 6.1), (-75, 6.1)]),
    (SMOKE, WINDSHIELD),
]
LABELS = [*lettering(WHITE, None, (-34, 20)),
          Label("DESIGN | MACHINE | RACE", (14, None), (88, 6), WHITE, tilt=180),
          Label("WS", (-93, None), (6, 10), WHITE, BLUE, quarterTurn=True)]
SHELL = formula(SHAPES, LABELS)
