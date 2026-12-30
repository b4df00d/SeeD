"""Builds the B7 Fast Fox and exports it.

    blender -b --factory-startup -P build.py -- [--render] [--views a,b] [--no-export] [--seed]
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "RCModel"), os.path.join(HERE, "..", "RC10B71Measured")]

import body
import conversion
import model

# name -> (camera position mm, target mm, focal length mm, (width, height), hidden groups)
VIEWS = {
    "front_left": ((560, -880, 480), (5, -10, 45), 85, (1280, 853), ("Wheel",)),
    "race": ((560, -880, 480), (5, -10, 45), 78, (1280, 853), ()),
    "rear_right": ((-620, 740, 420), (0, 15, 55), 72, (1280, 853), ("Wheel",)),
    "side": ((1300, 0, 65), (0, 0, 55), 85, (1280, 640), ("Body", "Wheel")),
    "top": ((0, 14, 2700), (0, 14, 0), 200, (853, 1280), ("Body", "Wheel")),
    "above": ((0, 14, 2700), (0, 14, 0), 200, (853, 1280), ("Wheel",)),
    "chassis": ((560, -880, 480), (5, -10, 45), 85, (1280, 853), ("Body", "Wheel")),
    "front_rocker": ((330, -330, 170), (45, -100, 48), 75, (1280, 853), ("Body", "Wheel")),
    "rear_rocker": ((420, 60, 150), (45, 45, 48), 85, (1280, 853), ("Body", "Wheel")),
}

model.build(conversion, body.SHELL, VIEWS)
