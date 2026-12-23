"""The RC10B7.1's shell (..\\RC10B71\\body.py) as it sits on this car: nose on the front brace, against the tower.

Fitted on the photogrammetry scan of the real shell, scaled to its measured 122 mm width (..\\B71Model)."""
import numpy as np

import geometry as g
from body import SHELL

WIDTH = 0.985
# (y drawn, y on the car), front to rear; (z drawn, z on the car), sill to roof.
LENGTHWISE = [(-119, -144), (-94.5, -113), (-76, -92), (-38, -54), (58, 42), (129, 106)]
HEIGHT = [(19.5, 23), (60, 55), (66, 60), (93, 85)]

paint = SHELL.paint


def build():
    SHELL.build()
    for v in g.parts["Body", "Shell"].verts:
        v.co = (v.co.x * WIDTH, np.interp(v.co.y, *zip(*LENGTHWISE)), np.interp(v.co.z, *zip(*HEIGHT)))
