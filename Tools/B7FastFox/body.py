"""The B7 Fast Fox's Formula shell: blue and pink, faded to white at both ends."""
import materials
from formula import SIDE_WINDOW, SILVER, WHITE, WINDSHIELD, WINDSHIELD_FRAME, badge, fade, formula, fox, honeycomb, lettering
from shell import Label

BLUE, SKY, PINK, ROSE, SMOKE, ORANGE = (materials.srgb(c) for c in ("0a68de", "58b0f4", "f531a5", "f9b4dc", "23262b", "e8481c"))

BONNET = [(-107, 5.55), (-101, 4.75), (-93, 4.6), (-73, 3.9), (-73, 6.1), (-107, 6.1)]

SHAPES = [
    BLUE,
    *honeycomb(BLUE, SKY, [(-36, 4.35), (6, 4.35), (6, 5.3), (-36, 5.3)], 6),
    # Swooshes along the sides and the roof
    (SILVER, [(-96, 2.7), (-74, 2.35), (-40, 2.5), (-10, 3.0), (14, 3.15), (-14, 2.75), (-44, 2.3), (-76, 2.1)]),
    (SILVER, [(-30, 4.1), (0, 4.15), (40, 3.6), (84, 3.4), (40, 3.95), (4, 4.35)]),
    (SILVER, [(8, 2.9), (44, 2.5), (84, 2.2), (44, 2.3), (6, 2.6)]),
    (PINK, [(-108, 2.5), (-76, 1.62), (-20, 1.62), (30, 2.0), (66, 2.7), (62, 2.8), (28, 2.1), (-20, 1.7), (-76, 1.7)]),
    (PINK, [(4, 3.1), (40, 2.75), (72, 2.9), (76, 3.0), (40, 2.85), (8, 3.24)]),
    (PINK, [(-4, 4.0), (30, 3.75), (72, 3.9), (72, 3.98), (30, 3.85), (-2, 4.1)]),
    (PINK, [(10, 1.9), (40, 1.0), (70, .6), (92, 1.6), (70, 1.2), (44, 1.5), (18, 2.2)]),
    # The lower sill
    (WHITE, [(-66, 0), (62, 0), (50, .95), (-24, .86), (-66, .7)]),
    (PINK, [(-66, .7), (-24, .86), (50, .95), (50, 1.15), (-24, .98), (-66, .8)]),
    (PINK, [(-28, 0), (50, 0), (40, .35), (-12, .4), (-20, .45)]),
    (PINK, [(40, 0), (100, 0), (100, 1.2), (72, 1.6), (50, 1.1)]),
    # The band with the kit's motto
    (PINK, [(-36, 5.3), (66, 5.3), (66, 6.1), (-36, 6.1)]),
    # Nose and tail, blended to white
    (WHITE, [(-146, 0), (-100, 0), (-100, 6.1), (-146, 6.1)]),
    *fade(WHITE, PINK, -122, -84, 0, 3.2),
    *fade(WHITE, ROSE, -118, -100, 3.2, 6.1),
    (ROSE, [(-100, 3.2), (-86, 3.2), (-86, 6.1), (-100, 6.1)]),
    (BLUE, [(-84, 0), (-106, 0), (-112, .9), (-88, 1.7), (-80, 2.3), (-85, 3.2), (-97, 3.3), (-86, 3.9), (-91, 4.4), (-72, 4.4), (-72, 0)]),
    (SILVER, [(-107, 0), (-105, 0), (-110.5, .9), (-87, 1.62), (-79, 2.3), (-84, 3.2), (-85.6, 3.2), (-80.6, 2.32), (-88, 1.72), (-113, .95)]),
    (SILVER, [(-109, 5.5), (-102, 4.62), (-92, 4.46), (-92, 6.1), (-109, 6.1)]),
    *honeycomb(BLUE, SKY, BONNET, 6),
    *badge(-90, SKY, BLUE),
    (SILVER, [(56, 0), (60, 0), (52, 2.2), (66, 3.2), (58, 4.4), (68, 6.1), (64, 6.1), (54, 4.4), (62, 3.2), (48, 2.2)]),
    *fade(PINK, WHITE, 66, 100, 0, 6.1),
    (WHITE, [(100, 0), (136, 0), (136, 6.1), (100, 6.1)]),
    # Windows, open on the real shell
    (PINK, [(-73, 3.1), (-43, 4.02), (0, 4.02), (30, 3.32), (12, 3.12)]),
    (SMOKE, SIDE_WINDOW),
    (PINK, WINDSHIELD_FRAME),
    (SMOKE, WINDSHIELD),
]
LABELS = [*lettering(WHITE, None, (-34, -60)),
          Label("DESIGN | MACHINE | RACE", (14, None), (88, 6), WHITE, tilt=180),
          Label("WS", (-90, None), (4.5, 7), WHITE, quarterTurn=True)]
SHELL = formula(SHAPES, LABELS, fox(-124, ORANGE))
