"""Builds the RC10B7.1 on the hardpoints measured on the real car, and exports it.

    blender -b --factory-startup -P build.py -- [--render] [--views a,b] [--no-export] [--seed]
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "RCModel"), os.path.join(HERE, "..", "RC10B71")]

import car
import model
import seat

# name -> (camera position mm, target mm, focal length mm, (width, height), hidden groups)
VIEWS = {
    "front_left": ((560, -880, 480), (5, -20, 50), 85, (1280, 853), ()),
    "rear_right": ((-620, 740, 420), (0, 5, 60), 72, (1280, 853), ()),
    "side": ((1300, -15, 65), (0, -15, 60), 85, (1280, 640), ()),
    "top": ((0, 4, 2700), (0, 4, 0), 200, (853, 1280), ("Body", "Wheel")),
    "front_end": ((190, -440, 145), (18, -150, 55), 75, (1280, 853), ("Body", "Wheel")),
    "steering": ((170, 60, 260), (20, -125, 45), 75, (1280, 853), ("Body", "Wheel")),
    "rear_tower": ((90, -180, 210), (0, 108, 78), 75, (1280, 853), ("Body", "Wheel")),
    "rear_hub": ((330, 310, 180), (62, 122, 50), 85, (1280, 853), ("Body", "Wheel")),
}

model.build(car, seat, VIEWS)
