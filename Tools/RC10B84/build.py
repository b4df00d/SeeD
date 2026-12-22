"""Builds the Team Associated RC10B84 and exports it.

    blender -b --factory-startup -P build.py -- [--render] [--views a,b] [--no-export] [--seed]
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "RCModel")]

import body
import car
import model

# name -> (camera position mm, target mm, focal length mm, (width, height), hidden groups)
VIEWS = {
    "front_left": ((560, -860, 480), (5, 0, 45), 85, (1280, 853), ()),
    "front_high": ((420, -760, 640), (0, 10, 45), 70, (1280, 853), ()),
    "rear_right": ((-620, 760, 420), (0, 25, 55), 72, (1280, 853), ()),
    "side": ((1300, 0, 60), (0, 10, 55), 85, (1280, 640), ()),
    "top": ((0, 20, 2700), (0, 20, 0), 200, (853, 1280), ("Body", "Wheel")),
    "front_end": ((190, -420, 155), (14, -135, 46), 75, (1280, 853), ("Body", "Wheel")),
    "steering": ((150, 20, 170), (10, -108, 36), 60, (1280, 853), ("Body", "Wheel")),
    "drivetrain": ((180, -150, 190), (5, -5, 34), 65, (1280, 853), ("Body", "Wheel")),
    "rear_tower": ((90, -150, 200), (0, 138, 72), 75, (1280, 853), ("Body", "Wheel")),
    "rear_end": ((190, 420, 150), (20, 140, 44), 80, (1280, 853), ("Body", "Wheel")),
    "chassis": ((560, -860, 480), (5, 0, 45), 85, (1280, 853), ("Body",)),
}

model.build(car, body.SHELL, VIEWS)
