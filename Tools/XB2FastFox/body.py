"""The XB2 Fast Fox's Formula shell: white, with orange lines and a red tail."""
import materials
from formula import BLACK, SIDE_WINDOW, SILVER, WHITE, WINDSHIELD, WINDSHIELD_FRAME, badge, fade, formula, fox, lettering
from shell import Label

RED, ORANGE, GREY = (materials.srgb(c) for c in ("e3201c", "f36a1c", "3a3d42"))

SHAPES = [
    WHITE,
    # Dark spears under the windows, on the nose and behind the roof
    (GREY, [(-96, 2.5), (-62, 2.2), (-20, 2.35), (16, 2.9), (30, 3.3), (4, 3.05), (-40, 2.85), (-74, 2.75)]),
    (BLACK, [(-6, 2.3), (24, 1.7), (52, 1.9), (30, 2.7), (14, 2.95)]),
    (GREY, [(-62, .55), (2, .6), (20, 1.5), (28, 2.4), (0, 2.3), (-58, 2.25)]),
    (GREY, [(6, 5.2), (30, 5.0), (60, 6.1), (18, 6.1)]),
    (GREY, [(-68, 4.4), (-82, 4.3), (-106, 4.7), (-90, 5.0), (-104, 5.4), (-94, 5.6), (-126, 6), (-126, 6.1), (-68, 6.1)]),
    (WHITE, [(-100, 5.05), (-84, 4.75), (-80, 5.05), (-90, 5.3)]),
    *badge(-84, WHITE, GREY),
    # Orange lines from the nose along the roof to the tail
    (BLACK, [(-100, 4.0), (-74, 3.93), (-40, 4.02), (0, 4.05), (44, 3.9), (84, 3.4), (84, 4.7), (40, 4.55), (0, 4.5), (-40, 4.44), (-74, 4.4)]),
    (ORANGE, [(-94, 4.05), (-74, 4.0), (-40, 4.08), (0, 4.1), (44, 4.0), (84, 3.6), (84, 4.6), (40, 4.45), (0, 4.42), (-40, 4.36), (-74, 4.3)]),
    (RED, [(-20, 4.25), (30, 4.2), (84, 4.0), (84, 4.4), (30, 4.4)]),
    # Tail
    (ORANGE, [(28, 0), (50, 1.4), (40, 2.4), (62, 3.2), (54, 4.2), (68, 5.1), (62, 6.1), (72, 6.1), (72, 0)]),
    *fade(ORANGE, RED, 50, 84, 0, 6.1),
    (RED, [(84, 0), (136, 0), (136, 6.1), (84, 6.1)]),
    (ORANGE, [(80, 1.4), (120, 2.6), (134, 2.9), (110, 2.9), (76, 2.2)]),
    (BLACK, SIDE_WINDOW),
    (BLACK, WINDSHIELD_FRAME),
    (SILVER, WINDSHIELD),
]
LABELS = [*lettering(WHITE, None, (-29, -64)), Label("WS", (-84, None), (4.5, 7), WHITE, quarterTurn=True)]
SHELL = formula(SHAPES, LABELS, fox(-108, ORANGE, .8), (28.2, -9.3), 1.06)
