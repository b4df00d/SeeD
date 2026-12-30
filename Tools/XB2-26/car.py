"""Mechanical assemblies of the XRAY XB2C'26, kit carpet setup. X = car's left, -Y = front, Z = up, ground at Z = 0.

Sources: the XB2'26 manual for the setup sheet, link, shock and hardware sizes and for the outlines of the towers,
side braces and chassis; the manufacturer's plan-view photo for positions, scaled on the 96 mm battery.
"""
import math

from mathutils import Matrix, Vector

import geometry as g
from geometry import at, ball, beam, box, circle, cyl, frame, group, hull, lathe, move, plate, ring, rot, symmetric, tube
from hardware import (ball_stud, battery, bearing, fan, lock_nut, motor, shock, sides, socket_screw, turnbuckle,
                      wheel_axis)
from wheels import tire, wheel

NAME = "XB2-26"
WEIGHTS = {("Electronics", "WeightPlate"): 30}  # grams, engraved on it
FINISHES = {
    "Anodized": {"color": "1c1c1f", "metallic": 0.9, "roughness": 0.34},
    "NylonLinks": {"color": "1a1a1b"},
    "NylonWhite": {"color": "1b1b1c"},
    "ChassisHardAnodized": {"color": "b9bdc2", "roughness": 0.38},
    "ShockBody": {"color": "8f8979", "roughness": 0.27},
    "ShockShaft": {"color": "c4c0b8"},
    "LexanClear": {"color": "dfe5ea", "roughness": 0.3, "alpha": 0.6},
}
SHOCK_INVERTED = {"FrontShock": False, "RearShock": False}  # caps up at both ends
WHEELBASE = 287.0
FRONT_Y, REAR_Y = -WHEELBASE / 2, WHEELBASE / 2
RIDE_HEIGHT = 13.0
BASE = RIDE_HEIGHT + 2.5  # top of the chassis plate
FRONT_TIRE_R, REAR_TIRE_R = 40.0, 41.5
FRONT_TIRE_W, REAR_TIRE_W = 22.0, 42.0
KICK_UP = 22.0
KICK_Y = -107.5
CASTER = 24.5  # kick-up plus the 2.5 degree insert
FRONT_CAMBER, REAR_CAMBER = -1.0, -1.0  # degrees, negative = top in
FRONT_TRACK, REAR_TRACK = 111.0, 104.0  # wheel centre from the car's centre line

# Chassis kick-up frame: local x = car's left, y = backwards along the kicked plate, z = plate normal.
KICK = move(0, KICK_Y, RIDE_HEIGHT) @ rot('X', -KICK_UP)
STANDING = rot('X', 90)  # plate x, y -> car x, z
ALONG_X = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))  # plate x, y -> car y, z


def kick(x, forward, up):
    return KICK @ Vector((x, -forward, up))


FRONT_AXLE = Vector((FRONT_TRACK, FRONT_Y, FRONT_TIRE_R))
FRONT_PIN_X, FRONT_OUTER_X = 19.0, 91.0
FRONT_SHOCK_TOP, FRONT_SHOCK_BOTTOM = kick(28, 33, 60), kick(61, 43, 1.5)
FRONT_SHOCK, REAR_SHOCK = (30, 5), (35.5, 6)  # body length, coils of the spring
FRONT_CAMBER_INNER, FRONT_CAMBER_OUTER = kick(25, 54, 19), Vector((93, -150.5, 59))
STEER_INNER, STEER_OUTER = Vector((25, -117, 33.5)), Vector((93, -120.5, 45.5))
BELLCRANK_ARM = 17.0  # post to tie-rod ball

REAR_AXLE = Vector((REAR_TRACK, REAR_Y, REAR_TIRE_R))
REAR_PIN, REAR_OUTER = Vector((22, REAR_Y, 22)), Vector((95, REAR_Y, 27.5))
REAR_SHOCK_TOP, REAR_SHOCK_BOTTOM = Vector((41, 135, 92)), Vector((72, 125, 24))
REAR_CAMBER_INNER, REAR_CAMBER_OUTER = Vector((25, 151, 63)), Vector((91, 147.5, 64.5))
TOWER_Y = 146.0
DIFF = (REAR_Y, 43.0)
MOTOR = (79.0, 35.0)
TOP_SHAFT = (103.5, 45.0)  # 26.46 mm from the motor: 72T + 28T, 48 pitch
SPUR_X = -27.0


# ---------------------------------------------------------------- chassis

CHASSIS_HALF = [(0, 128), (33, 128, 4), (39, 119, 8), (56, 65, 16), (56, -24, 16), (33, -90, 10), (19, -106, 6),
                (16, KICK_Y - .1), (0, KICK_Y - .1)]


def pocket(x0, x1, y0, y1, r=5):
    return [(x0, y0, r), (x1, y0, r), (x1, y1, r), (x0, y1, r)]


def chassis():
    """Milled plate: a thin floor and a top layer that leaves the pockets open."""
    pockets = [pocket(-37, 37, -66, -31)] + [pocket(x - 5.5, x + 5.5, -14, 46) for x in (-36, -18, 18, 36)]
    pockets += [pocket(-7, 7, -14, 52), pocket(-34, 34, 60, 97)]
    with group("Chassis"):
        with at(move(0, 0, RIDE_HEIGHT + .9)):
            plate("Plate", "ChassisHardAnodized", symmetric(CHASSIS_HALF), 1.8, [], .3, 2)
        with at(move(0, 0, BASE - .4)):
            plate("Plate", "ChassisHardAnodized", symmetric([(max(p[0] - .8, 0), *p[1:]) for p in CHASSIS_HALF]), .8,
                  pockets, .15, 2)
        with at(KICK @ move(0, 0, 1.25)):
            plate("Plate", "ChassisHardAnodized", symmetric([(0, 1), (16, 1), (16, -60, 3), (0, -60)]), 2.5, [], .3, 2)
        for x, y in ((50, 70), (53, 34), (53, -16), (44, -58), (30, -90), (14, 122), (27, 122), (10, 98), (26, -76)):
            for s in (-1, 1):
                socket_screw('F', (s * x, y, RIDE_HEIGHT), (0, 0, -1), 5)
        for _, m in sides():
            with at(m):
                side_brace()
                battery_holder()
                upper_deck()
        beam("UpperDeck", "NylonBlack", [(-19, -119, 45), (0, -121, 45), (19, -119, 45)], 9, 4.5, smooth=4, chamfer=1.2)
        rear_brace()
        front_end()
        with at(KICK):
            front_tower()
            front_wing()


SIDE_BRACE = [(36.5, 124, 8), (38, 119, 9), (45, 98, 13), (57.2, 66, 17), (58.4, 60, 17), (58.4, -21, 17), (57.2, -28, 17),
              (46, -68, 20.5), (34, -96, 26)]


def side_brace():
    """Elevated composite brace: wall, top flange with pockets, feet screwed to the plate."""
    black = "NylonBlack"
    beam("SideBraces", black, [(x, y, BASE + h / 2, 2.4, h) for x, y, h in SIDE_BRACE], smooth=1, chamfer=.6)
    beam("SideBraces", black, [(x - 3, y, BASE + h - 1, 8, 2.2) for x, y, h in SIDE_BRACE], smooth=1, chamfer=.7)
    beam("SideBraces", black, [(x - 6.4, y, BASE + h + .3, 1.6, 2.4) for x, y, h in SIDE_BRACE[2:]], smooth=1, chamfer=.4)
    beam("SideBraces", black, [(x - .4, y, BASE + h + .3, 1.6, 2.4) for x, y, h in SIDE_BRACE[2:]], smooth=1, chamfer=.4)
    beam("SideBraces", black, [(x - 2.5, y, BASE + 1.2, 7, 2.4) for x, y, h in SIDE_BRACE[:-1]], smooth=1, chamfer=.6)
    for y in (52, 34, -16, -45):  # ribs between wall and flange
        x = 57 if y > -30 else 52
        box("SideBraces", black, (x - 2.5, y, BASE + 8), (6, 1.6, 15), .3)
    for x, y, h in ((51.5, 70, 13), (47, -58, 17), (33.5, -92, 24)):
        cyl("SideBraces", black, (x - 3, y, BASE), (x - 3, y, BASE + h), 3.8, .5)
    cyl("SideBraces", black, (36.5, 122.5, BASE), (36.5, 122.5, BASE + 9), 4.4, .8)
    socket_screw('B', (36.5, 122.5, BASE + 9), (0, 0, 1), 6)
    socket_screw('B', (32, -91.5, BASE + 26.5), (0, 0, 1), 6)


def battery_holder():
    """U-shaped holder with eight positions, and the triangular clamp turned over the pack."""
    top = BASE + 20
    outline = [(-28, 0, 3), (28, 0, 3), (28, 14, 3), (22.5, 14, 2), (22.5, 7, 2), (-22.5, 7, 2), (-22.5, 14, 2), (-28, 14, 3)]
    holes = [circle(-17.5 + 5 * i, 3.4, 1.5, 16) for i in range(8)]
    with at(move(57.5, 6.5, top) @ rot('Z', 90)):  # local y points to the car's centre line
        plate("BatteryHolder", "NylonBlack", outline, 5, holes, .8, 1)
        plate("BatteryHolder", "NylonBlack", [(-22, .4, 1), (22, .4, 1), (22, 7.2, 1), (-22, 7.2, 1)], 2, [], .3, 1)
        for x in (-17.5, 17.5):
            cyl("BatteryHolder", "NylonBlack", (x, 3.4, BASE - top), (x, 3.4, -2), 3.2)
        with at(move(2.5, 0, 5)):
            plate("BatteryClamp", "NylonBlack", hull([(0, 3.4, 3.8), (-5, 14, 3), (5, 14, 3)]), 4, [circle(0, 12, 2.6, 20)], 1, 0)
        socket_screw('S', (2.5, 3.4, 7), (0, 0, 1), 10)
        ball("BatteryClamp", "Steel", (12.5, 3.4, 4), 2.6)


def upper_deck():
    """One leg of the Y-shaped bridge, from the side brace to the tower upright."""
    beam("UpperDeck", "NylonBlack", [(33.5, -89, 43, 9, 4), (28.5, -101, 44, 8.5, 4.5), (22, -113, 45, 8, 5), (18.5, -124, 46.5, 9, 6)],
         smooth=4, chamfer=1.2)
    beam("UpperDeck", "NylonBlack", [(30, -98, 46.4, 2, 2), (22.5, -112, 47.8, 2, 2), (19, -121, 49, 2, 2)], smooth=4, chamfer=.5)
    socket_screw('S', (19.5, -116.5, 48), (0, 0, 1), 8)


def rear_brace():
    """Aluminium brace under the gearbox, with the RF and RR arm holders."""
    with at(move(0, 0, BASE + 1.25)):
        plate("RearBrace", "ChassisHardAnodized", symmetric([(0, 172), (11, 172, 3), (15, 150, 6), (15, 128, 4), (32, 125, 4),
                                                             (32, 113, 4), (0, 113)]), 2.5, [], .3, 2)
    for y in (REAR_PIN.y - 22.5, REAR_PIN.y + 22.5):
        box("ArmHolders", "Anodized", (0, y, REAR_PIN.z), (54, 6, 7.5), 1.6)
        for s in (-1, 1):
            cyl("ArmHolders", "Anodized", (s * REAR_PIN.x, y - 3, REAR_PIN.z), (s * REAR_PIN.x, y + 3, REAR_PIN.z), 5.6, .8)
            cyl("ArmHolders", "NylonBlack", (s * REAR_PIN.x, y - 3.4, REAR_PIN.z), (s * REAR_PIN.x, y + 3.4, REAR_PIN.z), 3.6, .4)
            cyl("Hardware", "Steel", (s * REAR_PIN.x, y - 3.8, REAR_PIN.z), (s * REAR_PIN.x, y + 3.8, REAR_PIN.z), 1.5, .3)
            socket_screw('S', (s * 11, y - 3 if y < REAR_Y else y + 3, REAR_PIN.z), (0, -1 if y < REAR_Y else 1, 0), 6)
    y = REAR_PIN.y + 25.6
    box("RearGuard", "NylonBlack", (0, y + .6, REAR_PIN.z + .5), (32, 3, 11), 1.2)
    label("RearGuard", "XRAY", (0, y + 2.2, REAR_PIN.z + .5), 6.5, back=True)


def label(part, body, position, size, back=False):
    """White lettering on a vertical face, read from the rear or from the front."""
    with at(move(*position) @ rot('Z', 180 if back else 0) @ STANDING):
        g.text(part, "LabelWhite", body, size, .15, .25, .35)


# ---------------------------------------------------------------- front end

def front_end():
    black = "NylonBlack"
    with at(KICK):
        # Lower arm holder: central block, ears around the hinge pins, aluminium brace in front
        box("ArmHolders", black, (0, -48.5, 5.5), (29, 27, 7), 1.6)
        box("ArmHolders", black, (0, -48.5, -2.6), (2 * FRONT_PIN_X, 19, 5), 1.4)
        for y0, y1 in ((-34, -40), (-57, -62)):
            box("ArmHolders", black, (0, (y0 + y1) / 2, -2.4), (2 * FRONT_PIN_X, y0 - y1, 7), 1.2)
        for s in (-1, 1):
            for y0, y1 in ((-34, -39.5), (-57.5, -62)):
                cyl("ArmHolders", black, (s * FRONT_PIN_X, y0, -3), (s * FRONT_PIN_X, y1, -3), 4.4, .7)
            cyl("Hardware", "Steel", (s * FRONT_PIN_X, -33.4, -3), (s * FRONT_PIN_X, -62.5, -3), 1.5)
            socket_screw('F', (s * 10, -38, -5.5), (0, 0, -1), 6)
        with at(move(0, -63.4, -1) @ STANDING):
            plate("FrontBrace", "Anodized", symmetric([(0, 5), (12, 5, 2), (24, 1, 2), (24, -6.5, 3), (0, -6.5)]), 2.4, [], .4, 1)
        for s in (-1, 1):
            socket_screw('B', (s * 10, -64.6, 0), (0, -1, 0), 6)
        # Wide flat bumper
        g.loft("Bumper", black, [
            [(x, -61, -8 + lift), (x, -71, -7.5 + lift), (x, -76, -4), (x, -76, 3), (x, -73.6, 3), (x, -73.6, -3),
             (x, -70, -5 + lift), (x, -61, -5.6 + lift)] for x, lift in ((-25, 1.6), (-21, 0), (21, 0), (25, 1.6))])
        # Roll-centre holder with the inner camber balls
        with at(move(0, 0, 11.5)):
            plate("LinkHolder", black, symmetric([(0, -42), (14, -42, 3), (17, -47, 4), (31, -48, 4), (31, -60, 4), (15, -61, 4),
                                                  (0, -61)]), 5, [], .8, 2)
        for s in (-1, 1):
            for y in (-46, -57):
                socket_screw('B', (s * 10, y, 14), (0, 0, 1), 8)
            tower_upright(s)
            steering_crank(s)


def tower_upright(s):
    black = "NylonBlack"
    beam("TowerUprights", black, [(s * 15, -37.5, 3, 11, 11), (s * 17, -37.5, 16, 10, 11), (s * 17.5, -37, 36, 10, 10)], up=(0, 1, 0),
         smooth=3, chamfer=1.2)
    beam("TowerUprights", black, [(s * 17.5, -34, 28, 8, 5), (s * 18, -25, 25.5, 9, 5.5)], smooth=1)


# From the manual's 1:1 view of tower 322050: z above the tower's foot.
FRONT_TOWER = [(0, 39), (16, 39, 4), (30, 43.8, 4), (35.5, 42, 5), (34.5, 35, 5), (24, 28, 6), (22, 22, 5), (23.5, 14, 4), (21.5, 0, 4),
               (14, 0, 4), (9.5, 14.5, 4), (0, 15.6)]
FRONT_TOWER_FOOT = 21.7


def front_tower():
    window = [(-6, 31.7, 2), (6, 31.7, 2), (7.2, 22.4, 2.5), (-7.2, 22.4, 2.5)]
    cover = [(0, 38), (16, 38, 4), (30, 45.4, 4), (37, 43.6, 5), (37, 36, 5), (31, 31.8, 5), (17, 30, 5), (0, 30)]
    with at(move(0, -44, FRONT_TOWER_FOOT) @ STANDING):
        plate("ShockTower", "CarbonFibre", symmetric(FRONT_TOWER), 3.5, [window], .3, 1)
        with at(move(0, 0, 4.6)):
            plate("TowerCover", "NylonBlack", symmetric(cover), 5.6, [], 1.4, 2)
        for s in (-1, 1):
            for z in (5, 13.9):
                socket_screw('F', (s * 17.5, z, 1.78), (0, 0, 1), 9)
            socket_screw('B', (s * 14, 34.6, 7.3), (0, 0, 1), 7)
            with at(frame((s * 28, 38.3, -1.7), (s * 28, 38.3, -6.4))):
                lathe("ShockMounts", "Steel", [(4, 0), (4, .8), (g.ngon(6, 7), 1), (g.ngon(6, 7), 3.6), (3, 5)], 24)
    with at(move(0, -51.5, FRONT_TOWER_FOOT + 34.6) @ STANDING):
        g.text("TowerCover", "NylonLinks", "XRAY", 5, .4, .2, .35)


def front_wing():
    """Clear wing on the front of the tower: a blade stepping down and forward, with raised centre and side fences."""
    profile = [(-50, 52), (-52, 47), (-55, 43), (-64, 38), (-72, 34), (-76, 29), (-78, 20), (-79.5, 16)]  # y, z down the centre
    grid = []
    for i, (y, z) in enumerate(g.smooth_path(profile, 4)):
        t = i / (4 * (len(profile) - 1))
        half = 36 - 1.5 * t if t < .62 else 35 - 17 * min((t - .62) / .1, 1)
        row = []
        for k in range(-24, 25):
            x = half * k / 24
            u = abs(x)
            rise = 3.2 * min(max((14.5 - u) / 3, 0), 1) * min(t / .25, 1)
            fence = 8 * max((u - (half - 5)) / 5, 0) ** 1.4 * math.sin(math.pi * min(t / .62, 1))
            row.append((x, y - rise * .7 - fence * .3, z + rise * .5 + fence))
        grid.append(row)
    g.sheet("FrontWing", "LexanClear", grid, .9)
    for s in (-1, 1):
        cyl("TowerCover", "NylonBlack", (s * 12, -46, 43.5), (s * 12, -54, 43.5), 3, .4)
        socket_screw('B', (s * 12, -58.6, 43.6), (0, -1, 0), 8)


# ---------------------------------------------------------------- steering

def steering_crank(s):
    """Inside the kick frame: post, short arm and half of the plate joining both arms."""
    x = s * 13
    cyl("Steering", "NylonBlack", (x, -23, 2.5), (x, -23, 21), 5, .6)
    ring("Steering", "Steel", (x, -23, 21), (x, -23, 22), 4.4, 2, 24)
    socket_screw('S', (x, -23, 22), (0, 0, 1), 10)
    beam("Steering", "Anodized", [(x, -23, 17, 9, 5), (x + s * 4, -7, 17, 7, 5)], smooth=1, chamfer=1.2)
    cyl("Steering", "Anodized", (x + s * 4, -6, 12.5), (x + s * 4, -6, 19.5), 3.9, .7)
    beam("Steering", "CarbonFibre", [(0, -6, 11, 9, 2.5), (s * 17, -6, 11, 9, 2.5), (s * 24, -6.6, 11, 8, 2.5)], smooth=1, chamfer=.3)


def servo():
    """Transverse servo under a carbon bridge, driving the left crank through a short link."""
    y, z = -80, 27
    with group("Electronics"):
        box("Servo", "ElectronicsBlack", (0, y, z), (40.5, 25, 20), 1)
        box("Servo", "Anodized", (0, y + 1, z), (40.9, 12, 20.4), .6)
        for k in range(4):
            box("Servo", "ElectronicsBlack", (0, y - 3 + k * 2.6, z + 10.3), (34, .9, .5), .1)
        for s in (-1, 1):
            box("Servo", "ElectronicsBlack", (s * 24, y - 6, z), (8, 2.8, 18), .6)
            box("ServoMounts", "Anodized", (s * 25.2, y - 2, (BASE + z + 11.5) / 2), (6, 7, z + 11.5 - BASE), .8)
            socket_screw('B', (s * 25.2, y - 7.4, z + 4), (0, -1, 0), 6)
            socket_screw('B', (s * 25.2, y - 2, z + 14.5), (0, 0, 1), 6)
        with at(move(0, y - 2, z + 13)):
            plate("ServoBridge", "CarbonFibre", symmetric([(0, -5), (20, -5, 2), (24, -4.5, 3), (30, -4.5, 3), (30, 4.5, 3),
                                                            (24, 4.5, 3), (20, 7, 2), (0, 7)]), 2.5, [], .25, 1)
            with at(move(0, 1, 1.35)):
                g.text("ServoBridge", "LabelWhite", "XRAY", 7, .12, .25, .3)
        cyl("Servo", "Gold", (-11, y - 12, z), (-11, y - 15.5, z), 3, .2)
    with group("Steering"):
        with at(move(-11, y - 16.5, 0) @ STANDING):
            plate("ServoHorn", "Anodized", hull([(0, z, 5), (0, z + 13, 3.4)]), 4, [], .7, 0)
        socket_screw('B', (-11, y - 18.5, z), (0, -1, 0), 5)
        a, b = Vector((-11, y - 22, z + 13)), kick(9, 6, 16.5)
        ball_stud(a, (0, 1, 0), .5, 3.2)
        ball_stud(b, KICK.to_3x3() @ Vector((0, 0, -1)), .5, 3.8)
        for end, other, up in ((a, b, Vector((0, 1, 0))), (b, a, KICK.to_3x3() @ Vector((0, 0, 1)))):
            axis = (other - end).normalized()
            ring("ServoLink", "NylonLinks", end - up * 2.6, end + up * 2.6, 4.4, 2.3, 28, .7)
            cyl("ServoLink", "NylonLinks", end + axis * 3.4, (a + b) / 2 - axis * .8, 2.7)
        cyl("ServoLink", "Steel", a, b, 1.6)


# ---------------------------------------------------------------- front suspension

def front_arm():
    """Left arm, in the kick frame."""
    black = "NylonBlack"
    lift = lambda x: -4.4 + 4.2 * max(0, (x - 52) / (FRONT_OUTER_X - 52))
    X, W = FRONT_PIN_X, FRONT_OUTER_X
    beam("Arm", black, [(X, -53, -3), (34, -58, -4.6), (64, -58.5, -3.2), (W, -57, 0)], 5.5, 8.5)
    beam("Arm", black, [(X, -43, -3), (34, -38, -4.6), (72, -38, -2.4), (W, -40, 0)], 5, 7.5)
    for (x0, y0), (x1, y1), w, h in (((X, -41), (X, -55), 7, 7), ((36, -37), (36, -59), 5, 7), ((52, -38), (52, -58), 4.5, 6),
                                     ((37, -39), (51, -57), 3, 5), ((78, -39), (78, -58), 4.5, 6), ((79, -40), (88, -56), 3, 5),
                                     ((W - 2, -41), (W - 2, -56), 8, 8)):
        beam("Arm", black, [(x0, y0, lift(x0)), (x1, y1, lift(x1))], w, h, smooth=1)
    # Lower shock mount: a web with the two positions, behind the front member
    for y in (-38.5, -47.5):
        beam("Arm", black, [(54, y, -2.6), (76, y, -1.6)], 3.2, 8, smooth=1)
        for x in (61, 66.5):
            cyl("Arm", black, (x, y - 1.9, .3), (x, y + 1.9, .3), 3.4)
    cyl("Hardware", "SteelBlack", (61, -35.5, 1.5), (61, -51, 1.5), 1.5)
    cyl("Arm", black, (X, -40.4, -3), (X, -56.8, -3), 4.4, .6)
    for y0, y1 in ((-35.5, -41), (-56, -61.5)):
        cyl("Arm", black, (W, y0, 0), (W, y1, 0), 4.3, .8)
    cyl("Hardware", "Steel", (W, -34.5, 0), (W, -62.5, 0), 1.5)


def kingpin():
    axis = rot('X', -CASTER).to_3x3() @ Vector((0, 0, 1))
    center = Vector((102, FRONT_AXLE.y, FRONT_AXLE.z))
    return center + axis * 11.5, center - axis * 11.5


def front_hub_carrier():
    """C-hub, pivoting on the arm's outer pin. World frame."""
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    pin, along = kick(FRONT_OUTER_X, 48.5, 0), KICK.to_3x3() @ Vector((0, 1, 0))
    cyl("CHub", "NylonBlack", pin + along * 7, pin - along * 7, 4.6, .8)
    inner = Vector((-11.5, 0, 0))
    beam("CHub", "NylonBlack", [bottom - axis * 2 + inner * .3, bottom + inner, top + inner, top + axis * 2 + inner * .2],
         12, 7, up=(1, 0, 0), smooth=1, chamfer=1.5)
    for p, d in ((top + axis * 2, axis), (bottom - axis * 2, -axis)):
        cyl("CHub", "NylonBlack", p - d * 2.2, p + d * 2.4, 5.4, 1)
        socket_screw('B', p + d * 2.4, d, 8)
    seat = FRONT_CAMBER_OUTER - axis * 6
    beam("CHub", "NylonBlack", [top + inner - axis * 1, seat - axis * 2.5 + along * 2], 11, 6, smooth=1)
    beam("CHub", "NylonBlack", [seat - axis * 2.5 + along * 5, seat - axis * 2.5 - along * 5], 9, 5, smooth=1)
    ball_stud(FRONT_CAMBER_OUTER, -axis, 1, 4.6)


def steering_block():
    y, z = FRONT_AXLE.y, FRONT_AXLE.z
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    cyl("SteeringBlock", "NylonBlack", (94.5, y, z), (107.5, y, z), 8, 1)
    cyl("SteeringBlock", "NylonBlack", bottom + axis * .6, top - axis * .6, 5, .6)
    bearing((107.55, y, z), (103.5, y, z), 5, 2.5)
    beam("SteeringBlock", "NylonBlack", [(100, y + 5, z), (99.5, y + 13, z)], 10, 8, smooth=1, chamfer=1.2)
    with at(move(98, y + 17, z + 1)):  # carbon extension plate
        plate("SteeringPlate", "CarbonFibre", hull([(3, -7, 4), (-3, -6, 4), (-4, 6.5, 4.2)]), 2.5, [], .25, 0)
        for x in (-2.5, 3):
            socket_screw('B', (x, -6, 1.25), (0, 0, 1), 7)
    ball_stud(STEER_OUTER, (0, 0, -1), .4, 2.8)
    cyl("Axle", "Steel", (94, y, z), (127, y, z), 2.45, .4)
    ring("Axle", "Anodized", (107.7, y, z), (110.5, y, z), 4.2, 2.4, 24)
    with at(frame((110.5, y, z), (116, y, z))):
        lathe("Axle", "Anodized", [(g.ngon(6, 11), 0), (g.ngon(6, 12), .5), (g.ngon(6, 12), 5), (g.ngon(6, 11), 5.5)], 36)


def front_roll_bar():
    """1.2 mm, held across the arm holder and linked to the arms."""
    with at(KICK):
        for s in (-1, 1):
            ball("AntiRollBar", "NylonLinks", (s * 37, -46, 6), 3)
            cyl("AntiRollBar", "NylonLinks", (s * 37, -46, 6), (s * 37, -46, -1), 1.8)
            cyl("AntiRollBar", "NylonBlack", (s * 14, -31, 4.6), (s * 22, -31, 4.6), 3, .5)
        tube("AntiRollBar", "Steel", [(-37, -47, 6), (-35, -33, 5), (-31, -31, 4.6), (31, -31, 4.6), (35, -33, 5), (37, -47, 6)], .6, 10)


# ---------------------------------------------------------------- rear end

def gearbox():
    dy, dz = DIFF
    ty, tz = TOP_SHAFT
    idler = (dy - 21, dz + 3)
    case = hull([(dy, dz, 19.5), (*idler, 14), (ty, tz, 9.5), (ty + 4, 24, 5), (dy + 14, 25, 5)])
    flange = hull([(dy, dz, 21.5), (*idler, 16), (ty, tz, 11.5), (ty + 2, 22.5, 4.5), (dy + 17, 23.5, 4.5)])
    with group("Drivetrain"):
        with at(ALONG_X):
            plate("Gearbox", "NylonBlack", case, 27, [], 2.4, 0)
            plate("Gearbox", "NylonBlack", flange, 6, [], .8, 0)
        for s in (-1, 1):
            cyl("Gearbox", "NylonBlack", (s * 13, dy, dz), (s * 17, dy, dz), 12.5, 1)
            bearing((s * 17.1, dy, dz), (s * 14, dy, dz), 7.5, 5)
            cyl("Gearbox", "NylonBlack", (s * 13, *idler), (s * 15, *idler), 7.5, .8)
            for k in range(6):
                a = math.radians(30 + 60 * k)
                beam("Gearbox", "NylonBlack", [(s * 14, dy + 11 * math.cos(a), dz + 11 * math.sin(a)),
                                               (s * 13.4, dy + 18.5 * math.cos(a), dz + 18.5 * math.sin(a))], 2, 3, up=(1, 0, 0), smooth=1,
                     chamfer=.4)
            with at(frame((s * 15, dy, dz), (s * 27, dy, dz))):
                lathe("Outdrives", "SteelBlack", [(4.5, 0), (5.4, 1), (5.4, 4), (6.6, 5.5), (6.6, 12), (4.5, 12), (4.5, 5), (0, 5)], 32)
            for y, z in ((ty - 3, tz + 7), (dy + 12, dz + 17), (dy - 13, dz + 17.5), (dy + 17, dz - 14)):
                cyl("Gearbox", "NylonBlack", (s * 8, y, z), (s * 14, y, z), 3.6, .5)
                socket_screw('B', (s * 14, y, z), (s, 0, 0), 6)
        # Top cover carrying the tower, and the roll-centre holder clamped on the gearbox back
        box("Gearbox", "NylonBlack", (0, dy - 5, dz + 21), (30, 16, 12), 2)
        box("Gearbox", "NylonBlack", (0, dy - 4.5, dz + 27), (30, 6, 8), 1.5)
        with at(move(0, 155, 57)):
            plate("LinkHolder", "Anodized", symmetric([(0, -5.5), (15, -5.5, 3), (21, -10, 3), (30, -9, 4), (30, 0, 4), (14, 5.5, 4), (0, 5.5)]),
                  5, [], .7, 2)
        box("LinkHolder", "NylonBlack", (0, 161.5, 46), (27, 4, 20), 1.4)
        with at(move(0, 163.7, 51) @ rot('Z', 180) @ STANDING):
            g.text("LinkHolder", "LabelWhite", "XRAY", 6, .15, .25, .35)
        for s in (-1, 1):
            socket_screw('B', (s * 9, 156, 59.5), (0, 0, 1), 8)
            socket_screw('B', (s * 10, 163.5, 40), (0, 1, 0), 8)
            ball_stud((s * REAR_CAMBER_INNER.x, *REAR_CAMBER_INNER.yz), (0, 0, -1), .5, 3)
        motor_mount()
        transmission()
        rear_roll_bar()


def motor_mount():
    outline = hull([(*MOTOR, 18.6), (*TOP_SHAFT, 11), (MOTOR[0] + 10, 18.6, 3), (TOP_SHAFT[0] + 6, 19, 3)])
    windows = [circle(MOTOR[0], MOTOR[1], 7), circle(MOTOR[0] - 12.5, MOTOR[1], 1.7, 12), circle(MOTOR[0] + 12.5, MOTOR[1], 1.7, 12),
               circle(TOP_SHAFT[0], TOP_SHAFT[1], 6)]
    with at(move(-19.4, 0, 0) @ ALONG_X):
        plate("MotorPlate", "Anodized", outline, 3, windows, .4, 0)
    for y, z in ((TOP_SHAFT[0] + 8, TOP_SHAFT[1] + 6), (TOP_SHAFT[0] + 7, 24)):
        cyl("Gearbox", "NylonBlack", (-18, y, z), (-10, y, z), 3.8, .4)
        socket_screw('B', (-20.9, y, z), (-1, 0, 0), 8)
    # Spur guard over the top only
    y, z = TOP_SHAFT
    arc = [math.radians(a) for a in range(20, 161, 10)]
    g.loft("SpurGuard", "NylonBlack", [[(x, y + r * math.cos(a), z + r * math.sin(a)) for x, r in
                                       ((-21, 21), (-32.5, 21), (-32.5, 23), (-21, 23))] for a in arc])
    g.loft("SpurGuard", "NylonBlack", [[(x, y + r * math.cos(a), z + r * math.sin(a)) for x, r in
                                       ((-31, 17), (-32.8, 17), (-32.8, 23), (-31, 23))] for a in arc])


def transmission():
    """72T spur on the ventilated slipper, its spring outside, and the 28T pinion."""
    y, z = TOP_SHAFT
    tooth = lambda n: 25.4 / 48 * (n + 2) / 2
    with at(frame((SPUR_X + 2, y, z), (SPUR_X - 2, y, z))):
        spur = g.gear(72, tooth(72), tooth(72) - 1.15)
        lathe("Spur", "NylonBlack", [(6, 0), (14, 0), (15.8, -.4), (spur, 0), (spur, 4), (15.8, 4.4), (14, 4), (6, 4)], 720)
        for h in (-1, 4.8):
            with at(move(0, 0, h)):
                plate("Slipper", "Aluminium", circle(0, 0, 13.2, 48), 1.2,
                      [circle(9.4 * math.cos(k * math.pi / 4), 9.4 * math.sin(k * math.pi / 4), 1.6, 12) for k in range(8)], .15, 0)
            for k in range(8):
                with at(rot('Z', 22.5 + 45 * k) @ move(9.4, 0, h + (1 if h < 0 else -.7))):
                    plate("Slipper", "SlipperPad", circle(0, 0, 2.5, 8), .9, [], .1, 0)
        cyl("Slipper", "SteelBlack", (0, 0, 5.4), (0, 0, 7.4), 6.5, .5)
    cyl("Slipper", "Steel", (12, y, z), (-41.5, y, z), 2.45, .2)
    turns, steps = 4, 96
    tube("Slipper", "SteelBlack", [(-34.6 - 6.5 * i / steps, y + 4.4 * math.cos(2 * math.pi * turns * i / steps),
                                    z + 4.4 * math.sin(2 * math.pi * turns * i / steps)) for i in range(steps + 1)], .85, 8)
    lock_nut((-41.8, y, z), (-1, 0, 0), 5.5, 4, flange=5.6)
    with at(frame((SPUR_X + 3, *MOTOR), (SPUR_X - 6, *MOTOR))):
        pinion = g.gear(28, tooth(28), tooth(28) - 1.15)
        lathe("Pinion", "Steel", [(1.6, 0), (pinion, 0), (pinion, 6.5), (5.2, 6.5), (5.2, 11), (1.6, 11)], 280)
    cyl("Pinion", "Steel", (-17, *MOTOR), (-36, *MOTOR), 1.58, .3)


def rear_roll_bar():
    """1.4 mm, clamped by the roll-centre holder."""
    for s in (-1, 1):
        cyl("AntiRollBar", "NylonBlack", (s * 15, 160, 41), (s * 20, 160, 41), 3.4, .5)
        ball("AntiRollBar", "NylonLinks", (s * 57, 152, 41), 3.6)
        cyl("AntiRollBar", "NylonLinks", (s * 57, 152, 41), (s * 58, 153, 28), 2)
        ball("AntiRollBar", "NylonLinks", (s * 58, 153, 28), 3.6)
    tube("AntiRollBar", "Steel", [(-59, 151, 41), (-27, 159, 41), (-23, 160, 41), (23, 160, 41), (27, 159, 41), (59, 151, 41)], .7, 10)


def rear_arm():
    black = "NylonBlack"
    x0, y, z0 = REAR_PIN
    x1, _, z1 = REAR_OUTER
    height = lambda x: z0 + (z1 - z0) * (x - x0) / (x1 - x0)
    beam("Arm", black, [(x, dy + y, height(x)) for x, dy in ((x0, -15), (40, -11), (58, -8), (78, -9.5), (x1, -14))], 6, 9)
    beam("Arm", black, [(x, dy + y, height(x)) for x, dy in ((x0, 15), (40, 13), (60, 14.5), (80, 16), (x1, 14))], 6, 9)
    for (xa, a), (xb, b), w, h in (((x0 + 2, -15), (x0 + 2, 15), 7, 8), ((34, -13), (54, 13), 4, 6), ((54, -9), (34, 13), 4, 6),
                                   ((59, -8), (59, 14), 5, 7), ((63, 14), (82, -10), 4, 6), ((x1 - 3, -13), (x1 - 3, 13), 6, 8)):
        beam("Arm", black, [(xa, y + a, height(xa)), (xb, y + b, height(xb))], w, h, smooth=1)
    cyl("Arm", black, (x0, y - 18.5, z0), (x0, y + 18.5, z0), 4.8, .8)
    cyl("Hardware", "Steel", (x0, y - 24, z0), (x0, y + 24, z0), 1.5)
    for s in (-1, 1):
        cyl("Arm", black, (x1, y + s * 10.5, z1), (x1, y + s * 17, z1), 4.8, .8)
    cyl("Hardware", "Steel", (x1, y - 17.5, z1), (x1, y + 17.5, z1), 1.5)
    # Aluminium adapter lowering the shock pivot under the arm
    sx, sy, sz = REAR_SHOCK_BOTTOM
    with at(move(sx, sy + 7.2, sz + 1.4) @ STANDING):
        plate("ShockMounts", "Anodized", hull([(0, -1.4, 3.6), (-9, -.8, 3), (9, .2, 3)]), 4, [], .5, 0)
    for s in (-1, 1):
        socket_screw('B', (sx + 9 * s, sy + 5.2, sz + 1.1 + s * .5), (0, -1, 0), 8)
    cyl("Hardware", "Steel", (sx, sy + 9, sz), (sx, sy - 5, sz), 1.5)
    lock_nut((sx, sy - 3.2, sz), (0, -1, 0), 5.5, 3.6, flange=3.8)


def rear_hub():
    """Composite upright, aluminium hub plate with the link ball, driveshaft and clamping hex."""
    y, z = REAR_AXLE.y, REAR_AXLE.z
    face = 107.5
    cyl("HubCarrier", "NylonBlack", (85, y, z), (98.5, y, z), 10.5, 1.2)
    cyl("HubCarrier", "NylonBlack", (REAR_OUTER.x, y - 10, REAR_OUTER.z), (REAR_OUTER.x, y + 10, REAR_OUTER.z), 5, .8)
    box("HubCarrier", "NylonBlack", (93.5, y, z - 7.5), (9, 18, 12), 1.5)
    bearing((98.6, y, z), (94.6, y, z), 7.5, 5)
    for s in (-1, 1):
        beam("HubCarrier", "NylonBlack", [(91, y + s * 6.5, z + 4), (91, y + s * 9, z + 14)], 7.5, 7, up=(1, 0, 0), smooth=1)
        cyl("HubCarrier", "NylonBlack", (87, y + s * 9, z + 14), (95, y + s * 9, z + 14), 4.4, .7)
        socket_screw('B', (95, y + s * 9, z + 14), (1, 0, 0), 9)
    with at(move(91, y + 1.5, z + 18)):
        plate("LinkMount", "Anodized", hull([(0, -12, 4), (0, 9, 4), (3, 0, 4)]), 3, [circle(0, -7, 1.6, 12)], .4, 0)
    ball_stud(REAR_CAMBER_OUTER, (0, 0, -1), .5, 3)
    joint, hub = Vector((20, *DIFF)), Vector((90, y, z))
    cyl("DriveShaft", "Steel", joint, hub, 2.2, .3)
    ball("DriveShaft", "Steel", joint, 4)
    cyl("DriveShaft", "Steel", joint + Vector((0, 0, -6)), joint + Vector((0, 0, 6)), 1, .2)
    cyl("DriveShaft", "SteelBlack", hub + Vector((-6, 0, 0)), hub + Vector((2, 0, 0)), 5.8, .8)
    cyl("Axle", "Steel", (90, y, z), (face + 14, y, z), 2.45, .4)
    ring("Axle", "Anodized", (98.7, y, z), (100, y, z), 5, 2.5, 24)
    with at(frame((100, y, z), (face, y, z))):
        lathe("Axle", "Anodized", [(g.ngon(6, 11), 0), (g.ngon(6, 12), .5), (g.ngon(6, 12), 7), (g.ngon(6, 11), 7.5)], 36)


# From the manual's view of the carpet tower: z above the tower's foot.
REAR_TOWER = [(0, 37), (22, 37, 6), (43, 43, 5), (49, 41, 6), (48.5, 33, 5), (34, 24, 8), (13, 0, 4), (7, 0, 3), (5, 2.6, 2), (0, 2.6)]
REAR_TOWER_FOOT = REAR_SHOCK_TOP.z - 36.2


def rear_tower():
    holes = [circle(s * x, z, 1.6, 14) for s in (-1, 1) for x, z in ((15.7, 33.4), (15.7, 28), (15.7, 22.5), (37, 34), (45, 38.6))]
    window = [(-8.2, 29.4, 2), (8.2, 29.4, 2), (5.9, 17.9, 2), (-5.9, 17.9, 2)]
    with group("RearTower"):
        with at(move(0, TOWER_Y, REAR_TOWER_FOOT) @ STANDING):
            plate("ShockTower", "CarbonFibre", symmetric(REAR_TOWER), 3.5, [window] + holes, .3, 1)
            for s in (-1, 1):
                for x, z in ((15.7, 17.1), (8, 12.9), (9.7, 4)):
                    socket_screw('B', (s * x, z, -1.75), (0, 0, -1), 8)
        for s in (-1, 1):
            x, _, z = REAR_SHOCK_TOP
            with at(frame((s * x, TOWER_Y - 1.75, z), (s * x, TOWER_Y - 6.4, z))):
                lathe("ShockMounts", "Steel", [(4, 0), (4, .8), (g.ngon(6, 7), 1), (g.ngon(6, 7), 3.6), (3, 5)], 24)
            lock_nut((s * x, TOWER_Y + 1.75, z), (0, 1, 0), 5.5, 4, "Steel", flange=3.8)


# ---------------------------------------------------------------- rear wing

WING_FRONT, WING_REAR, WING_HALF = 153.0, 227.0, 88.0
WING_Z = 94.0


def wing_height(x, y):
    """Flat blade with pressed ribs, side plates that grow towards the rear, and an upright rear lip."""
    t = (y - WING_FRONT) / (WING_REAR - WING_FRONT)
    lip = 25 * max(0.0, (t - .74) / .26) ** 1.5
    side = (12 + 16 * t) * min(max((abs(x) - 78) / 10, 0), 1) ** 1.5
    rib = 0.0
    if 36 < abs(x) < 72 and t < .72:  # three wedges per side, open to the rear
        rib = 3.2 * max(0.0, 1 - abs((abs(x) - 36) % 12 - 6) / 4.5) * max(0.0, (.72 - t) / .72) ** .6
    seat = 1.4 * max(0.0, 1 - max(math.hypot(abs(x) - 15, max(y - 186, 0, 172 - y)) - 9, 0) / 2)
    return WING_Z + 3 * t + max(lip, side) + min(lip, side) * .25 + rib - seat


def rear_wing():
    columns = [WING_HALF * k / 110 for k in range(-110, 111)]
    rows = 60
    grid = []
    for r in range(rows + 1):
        t = r / rows
        grid.append([(x, y, wing_height(x, y)) for x in columns
                     for y in [WING_FRONT + 4 * max(abs(x) - 78, 0) / 10 + (WING_REAR - WING_FRONT - 7 * max(abs(x) - 78, 0) / 10) * t]])
    g.sheet("Blade", "LexanClear", grid, .9)
    for s in (-1, 1):
        z = wing_height(15, 179)
        beam("WingMount", "NylonBlack", [(s * 10, 149, 72, 6, 12), (s * 12, 157, 78, 5, 11), (s * 14, 168, 87, 5, 8),
                                         (s * 15, 179, z - 4, 9, 5)], smooth=4)
        box("WingMount", "NylonBlack", (s * 10, 150, 68), (10, 4.5, 16), 1)
        with at(move(s * 15, 179, z) @ rot('X', 2.3)):
            cyl("WingMount", "NylonBlack", (0, 0, -5), (0, 0, -1.1), 8, .8)
            cyl("WingButtons", "NylonBlack", (0, 0, .2), (0, 0, 2.6), 9.6, .9, 40)
            cyl("WingButtons", "NylonBlack", (0, 0, 2.4), (0, 0, 3.6), 5.4, .6, 32)
            socket_screw('B', (0, 0, 3.4), (0, 0, 1), 10)


# ---------------------------------------------------------------- electronics

def electronics():
    with group("Electronics"):
        with at(move(0, 6.5, BASE)):
            battery("LiPo HV", "SHORTY 4200", ("LabelBlack", "LabelBlack"))
        # 30 g steel plate with the speed control and the receiver
        box("WeightPlate", "Anodized", (0, -48.5, BASE + .8), (71, 35, 1.6), .4)
        with at(move(-29, -37, BASE + 1.65)):
            g.text("WeightPlate", "LabelWhite", "30g", 5, .1, .1, .2)
        speed_control()
        box("Receiver", "ElectronicsBlack", (-22, -48, BASE + 8), (15, 20, 12.5), 1)
        for i in range(3):
            for j in range(5):
                box("Receiver", "Gold", (-27 + i * 3.4, -54 + j * 3, BASE + 14.6), (.7, .7, 2.2), .1)
        with at(frame((-18, *MOTOR), (34, *MOTOR), (0, 0, 1))):
            motor("13.5T", "X")
        with at(move(-3, 48.5, BASE + 17) @ rot('X', 90)):
            fan("X")
        for x in (-17, 11):
            box("FanMount", "NylonBlack", (x, 48.5, BASE + 2.5), (5, 13, 5), 1)
            socket_screw('B', (x, 53, BASE + 5), (0, 0, 1), 5)


def speed_control():
    x, y, z = 11, -48.5, BASE + 1.6
    box("ESC", "ElectronicsBlack", (x, y, z + 8), (36, 28, 16), 1.2)
    for k in range(5):
        box("ESC", "Aluminium", (x, y, z + 2.5 + k * 2.4), (36.3, 28.3, .5), .1)
    box("ESC", "LabelBlack", (x, y + 2, z + 16), (22, 14, .5), .2)
    for s in (-1, 1):
        with at(move(x + s * 14.5, y, z + 16.1) @ rot('Z', 90)):
            g.text("ESC", "LabelWhite", "SPEED", 4.2, .15, .15, .15)
    cyl("ESC", "Aluminium", (x, y - 9.5, z + 15.5), (x, y - 9.5, z + 16.8), 2)
    for i in range(5):
        px = x - 14 + 7 * i
        cyl("ESC", "Gold", (px, y + 12, z + 10), (px, y + 17.5, z + 10), 2.4, .3)


# ---------------------------------------------------------------- wheels

def front_wheel():
    hw = FRONT_TIRE_W / 2
    with at(frame(FRONT_AXLE, FRONT_AXLE + wheel_axis(FRONT_CAMBER))):
        tire("FrontTread", FRONT_TIRE_R, hw, 9, 66, [2.4, 1.9, 1.6, 1.6, 1.9, 1.6, 1.6, 1.9, 2.4], 1.7)
        wheel(hw, 5, 8.5)
        lock_nut((0, 0, 7.7), (0, 0, 1), 7, 5.2, "Steel", 5)


def rear_wheel():
    hw = REAR_TIRE_W / 2
    with at(frame(REAR_AXLE, REAR_AXLE + wheel_axis(REAR_CAMBER))):
        tire("RearTread", REAR_TIRE_R, hw, 24, 100, 1.25, 1.3)
        wheel(hw, 3.5, 14.5)
        lock_nut((0, 0, 13.7), (0, 0, 1), 7, 5.2, "Steel", 5)


# ---------------------------------------------------------------- assembly

def pivots():
    p = {"Steering": tuple(kick(0, 23, 17)), "RearWing": (0, 150, 70), "RearTower": (0, TOWER_Y, 75), "Drivetrain": (0, *DIFF)}
    left = {"FrontWheel": FRONT_AXLE, "RearWheel": REAR_AXLE, "FrontArm": kick(FRONT_PIN_X, 48.5, -3), "RearArm": REAR_PIN,
            "FrontHub": kick(FRONT_OUTER_X, 48.5, 0), "FrontKnuckle": (102, *FRONT_AXLE.yz), "RearHub": REAR_OUTER,
            "FrontShock": FRONT_SHOCK_TOP, "RearShock": REAR_SHOCK_TOP, "FrontCamberLink": FRONT_CAMBER_INNER,
            "SteeringLink": STEER_INNER, "RearCamberLink": REAR_CAMBER_INNER}
    for name, (x, y, z) in left.items():
        p[name + "_L"], p[name + "_R"] = (x, y, z), (-x, y, z)
    return p


def build():
    chassis()
    servo()
    electronics()
    gearbox()
    rear_tower()
    with group("RearWing"):
        rear_wing()
    up = KICK.to_3x3() @ Vector((0, 0, 1))
    with group("Chassis"):
        front_roll_bar()
        for _, m in sides():
            with at(m):
                ball_stud(FRONT_CAMBER_INNER, -up, 1, 4)
    parts = {
        "FrontHub": front_hub_carrier, "FrontKnuckle": steering_block, "RearArm": rear_arm, "RearHub": rear_hub,
        "FrontWheel": front_wheel, "RearWheel": rear_wheel,
        "FrontShock": lambda: shock(FRONT_SHOCK_TOP, FRONT_SHOCK_BOTTOM, *FRONT_SHOCK, False),
        "RearShock": lambda: shock(REAR_SHOCK_TOP, REAR_SHOCK_BOTTOM, *REAR_SHOCK, False),
        "FrontCamberLink": lambda: turnbuckle(FRONT_CAMBER_INNER, FRONT_CAMBER_OUTER, 26.3),
        "RearCamberLink": lambda: turnbuckle(REAR_CAMBER_INNER, REAR_CAMBER_OUTER, 29.5),
    }
    for suffix, m in sides():
        with at(m):
            for name, make in parts.items():
                with group(f"{name}_{suffix}"):
                    make()
            with group(f"FrontArm_{suffix}"), at(KICK):
                front_arm()
            with group(f"SteeringLink_{suffix}"):
                turnbuckle(STEER_INNER, STEER_OUTER, 27)
                ball_stud(STEER_INNER, -up, .5, 3)


def hardpoints():
    """Left side, millimetres, for SeeD. The steering plate slides, so each ball swings about a point straight ahead of it."""
    ahead = KICK.to_3x3() @ Vector((0, -1, 0))
    kingpinTop, kingpinBottom = kingpin()
    return {
        "frontLowerInner": kick(FRONT_PIN_X, 48.5, -3), "frontLowerAxis": ahead, "frontLowerOuter": kick(FRONT_OUTER_X, 48.5, 0),
        "frontUpperInner": FRONT_CAMBER_INNER, "frontUpperOuter": FRONT_CAMBER_OUTER,
        "frontKingpinTop": kingpinTop, "frontKingpinBottom": kingpinBottom,
        "frontTieInner": STEER_INNER, "frontTieOuter": STEER_OUTER,
        "frontBellcrankPivot": STEER_INNER + ahead * BELLCRANK_ARM, "frontBellcrankAxis": KICK.to_3x3() @ Vector((0, 0, 1)),
        "frontWheelCenter": FRONT_AXLE, "frontAxle": wheel_axis(FRONT_CAMBER),
        "frontShockTop": FRONT_SHOCK_TOP, "frontShockBottom": FRONT_SHOCK_BOTTOM,
        "rearLowerInner": REAR_PIN, "rearLowerAxis": Vector((0, 1, 0)), "rearLowerOuter": REAR_OUTER,
        "rearUpperInner": REAR_CAMBER_INNER, "rearUpperOuter": REAR_CAMBER_OUTER,
        "rearWheelCenter": REAR_AXLE, "rearAxle": wheel_axis(REAR_CAMBER),
        "rearShockTop": REAR_SHOCK_TOP, "rearShockBottom": REAR_SHOCK_BOTTOM,
        "driveshaftInner": Vector((20, *DIFF)),
    }
