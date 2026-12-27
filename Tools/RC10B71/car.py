"""Mechanical assemblies of the RC10B7.1, kit carpet setup. X = car's left, -Y = front, Z = up, ground at Z = 0.

Sources: manual 90046 (22 Jan 2026) for the setup sheet, link, shock and hardware sizes;
the manufacturer's plan-view photo for positions, scaled on the 390 mm overall length.
"""
import math

from mathutils import Matrix, Vector

import b7
import geometry as g
from geometry import at, ball, beam, box, circle, cyl, frame, group, hull, lathe, move, plate, ring, rot, symmetric, tube
from hardware import (ball_stud, battery, bearing, fan, lock_nut, motor, shock, sides, socket_screw, turnbuckle,
                      wheel_axis)
from wheels import tire, wheel

NAME = "RC10B7.1-Kit"  # RC10B7.1 is ..\RC10B71Measured
FINISHES = {}  # Team Associated's own: blue anodizing, gold shock shafts
SHOCK_INVERTED = {"FrontShock": False, "RearShock": True}  # True: cap on the arm, shaft up
WHEELBASE = 285.0
FRONT_Y, REAR_Y = -WHEELBASE / 2, WHEELBASE / 2
RIDE_HEIGHT = 13.0
FRONT_TIRE_R, REAR_TIRE_R = 40.0, 41.0
FRONT_TIRE_W, REAR_TIRE_W = 22.0, 40.0
KICK_UP = 22.5
KICK_Y = -107.0
CASTER = 25.0
FRONT_CAMBER, REAR_CAMBER = -1.0, -2.0  # degrees, negative = top in
FRONT_TRACK, REAR_TRACK = 110.0, 104.0  # wheel centre from the car's centre line

# Chassis kick-up frame: local x = car's left, y = backwards along the kicked plate, z = plate normal.
KICK = move(0, KICK_Y, RIDE_HEIGHT) @ rot('X', -KICK_UP)


def kick(x, forward, up):
    return KICK @ Vector((x, -forward, up))


# ---------------------------------------------------------------- chassis

CHASSIS_HALF = [(0, 160), (17, 160), (18, 158), (18, 122, 6), (30, 108, 8), (45, 94, 6), (55, 82, 8), (59.5, 30, 20),
                (59.5, -16, 14), (55, -42, 14), (38, -83, 12), (24, -106, 10), (17, KICK_Y - 0.1), (0, KICK_Y - 0.1)]


def chassis():
    with group("Chassis"):
        thickness = 2.5
        with at(move(0, 0, RIDE_HEIGHT + thickness / 2)):
            plate("Plate", "ChassisHardAnodized", symmetric(CHASSIS_HALF), thickness, [], .3, 2)
        with at(KICK @ move(0, 0, thickness / 2)):
            plate("Plate", "ChassisHardAnodized", symmetric([(0, 1), (17, 1), (15.5, -40, 3), (0, -40)]), thickness,
                  [], .3, 2)
        for x in (-9, 9):
            box("Plate", "ChassisHardAnodized", (x, 28, RIDE_HEIGHT + thickness), (.8, 96, .5), .1)
        for x in (-33, 33):
            box("BatteryFoam", "Rubber", (x, 27, RIDE_HEIGHT + thickness + .7), (9, 58, 1.4), .4)
        for x, y in ((47, 78), (55, 45), (55, 8), (54, -20), (47, -52), (32, -88), (12, 118), (12, 150), (12, 100)):
            for s in (-1, 1):
                socket_screw('F', (s * x, y, RIDE_HEIGHT), (0, 0, -1), 5)
        for suffix, m in sides():
            with at(m):
                side_rail()
        front_brace()
        bulkhead()


def side_rail():
    z0 = RIDE_HEIGHT + 2.5
    path = [(41, 94, 9), (49, 85, 14), (54, 70, 15), (56.5, 30, 15), (56.5, -16, 16), (52, -42, 19), (43, -65, 23),
            (35, -83, 27), (24, -103, 30)]
    beam("SideRails", "NylonBlack", [(x, y, z0 + h / 2, 4.2, h) for x, y, h in path], smooth=6)
    # Top flange, wider than the wall, and the foot screwed to the plate.
    beam("SideRails", "NylonBlack", [(x - .8, y, z0 + h, 7, 2.6) for x, y, h in path], smooth=6, chamfer=.7)
    beam("SideRails", "NylonBlack", [(x - 1.5, y, z0 + 1.2, 9, 2.4) for x, y, h in path[:-1]], smooth=6, chamfer=.6)
    for y in (66, 52, 38, 24, 10, -4):
        box("SideRails", "NylonBlack", (51.5, y, z0 + 7), (7, 1.8, 13), .4)
    for x, y in ((40, -10), (36, -55), (31, -78)):
        cyl("SideRails", "NylonBlack", (x, y, z0), (x, y, z0 + 8), 3.6)
        beam("SideRails", "NylonBlack", [(x, y, z0 + 3), (x + 8, y - 1, z0 + 3)], 4, 6, smooth=1)
    # Battery hold-down
    beam("BatteryHolder", "NylonBlack", [(43, 58, 38), (51, 56, 38), (51, -1, 38), (43, -3, 38)], 7, 5, smooth=1)
    box("BatteryHolder", "NylonBlack", (45, 27.5, 41.4), (22, 9, 3), 1.2)
    for y in (49, 27.5, 6):
        cyl("BatteryHolder", "NylonBlack", (51, y, z0 + 13), (51, y, 40), 4)
        socket_screw('B', (51, y, 42.9 if y == 27.5 else 40.5), (0, 0, 1), 6)


def front_brace():
    """Moulded bridge joining both rails under the front shock tower."""
    half = [(0, -101), (12, -100), (24, -90), (30, -84), (37, -84), (36, -92), (20, -114), (15, -121), (0, -121)]
    with at(move(0, 0, 45)):
        plate("FrontBrace", "NylonBlack", symmetric(half), 4, [], .9, 3)
    for s in (-1, 1):
        box("FrontBrace", "NylonBlack", (s * 16, -117, 40), (7, 8, 12), 1.5)
        socket_screw('B', (s * 31, -87.5, 47), (0, 0, 1), 6)


def bulkhead():
    with at(KICK):
        box("Bulkhead", "Anodized", (0, -36, -3.5), (22, 8, 7), 1.2)
        box("Bulkhead", "NylonBlack", (0, -50, -3.5), (27, 34, 7), 1.2)
        # Ball-stud mount, -2 mm version: arms that carry the inner camber balls and the tower foot.
        half = [(0, -36), (13, -36), (15, -45), (25, -45, 3), (26.5, -48, 3), (26, -56, 3), (19, -59, 3), (12, -63, 2),
                (0, -63)]
        with at(move(0, 0, 6.5)):
            plate("BallstudMount", "NylonBlack", symmetric(half), 8, [], 1, 2)
        with at(move(0, -63.2, 6.2) @ rot('X', 90)):
            g.text("BallstudMount", "NylonBlack", "-2mm", 4.2, .5)
        # Sloped nose rising from the mount through the tower arch.
        g.loft("BallstudMount", "NylonBlack", [
            [(-12, -62, 9), (12, -62, 9), (12, -30, 9), (-12, -30, 9)],
            [(-8.5, -57, 15), (8.5, -57, 15), (11, -30, 15), (-11, -30, 15)],
            [(-5.5, -47, 27), (5.5, -47, 27), (9, -30, 27), (-9, -30, 27)],
            [(-4, -43, 30), (4, -43, 30), (7, -31, 30), (-7, -31, 30)]])
        for s in (-1, 1):
            box("BallstudMount", "NylonBlack", (s * 14, -37.5, 21), (11, 7, 27), 1.5)
        for x, y in ((-7, -36), (7, -36), (-7, -56), (7, -56)):
            socket_screw('F', (x, y, -7), (0, 0, -1), 4)
        # Bumper wraps the front hinge-pin ends.
        g.loft("Bumper", "NylonBlack", [
            [(x, -58, -8.5), (x, -65, -8), (x, -69, -4), (x, -69, 3), (x, -67, 3), (x, -67, -3), (x, -64, -6), (x, -58, -6.5)]
            for x in (-19, 19)])
        for s in (-1, 1):
            steering_bellcrank(s)
        front_tower()


# ---------------------------------------------------------------- steering

def steering_bellcrank(s):
    """Inside the kick frame: post, high-position bellcrank and half of the steering rack."""
    x = s * 11.5
    cyl("Steering", "NylonBlack", (x, -20, 2.5), (x, -20, 20), 5.5, .6)
    ring("Steering", "Anodized", (x, -20, 20), (x, -20, 21), 4.6, 2, 24)
    socket_screw('S', (x, -20, 21), (0, 0, 1), 10)
    beam("Steering", "NylonBlack", [(x, -20, 17, 10, 6), (x + s * 1.5, -4, 17, 7.5, 6)], smooth=1, chamfer=1.4)
    cyl("Steering", "NylonBlack", (x + s * 1.5, -3, 14), (x + s * 1.5, -3, 20), 4.2, .8)
    ring("Steering", "Anodized", (x + s * 1.5, -3, 13), (x + s * 1.5, -3, 14), 4.6, 2, 24)
    beam("Steering", "NylonBlack", [(0, -3, 10, 8, 5.5), (x + s * 1.5, -3, 10, 8, 5.5), (s * 21, -7, 10, 6, 8)], smooth=1)


SERVO_HORN = Vector((-11, -97, 33))
RACK_BALL = Vector((11, -111, 36))


def servo():
    with group("Electronics"):
        box("Servo", "ElectronicsBlack", (0, -75, 27), (40, 24, 20), 1.0)
        box("Servo", "Aluminium", (0, -75, 27), (40.3, 11, 19), .6)
        box("Servo", "ElectronicsBlack", (0, -84, 27), (39, 9, 20.3), 1.6)
        for s in (-1, 1):
            box("Servo", "ElectronicsBlack", (s * 24, -80, 27), (8, 2.8, 18), .6)
            box("ServoMounts", "NylonBlack", (s * 27, -83, 26), (8, 5, 21), 1)
            socket_screw('B', (s * 25, -86, 31), (0, -1, 0), 6)
        with at(move(0, -78, 37.25)):
            g.text("Servo", "LabelWhite", "REEDY", 6, .1, .25, .15)
        cyl("Servo", "Gold", (-11, -88, 27), (-11, -92, 27), 3, .2)
        with at(move(-11, -93.5, 0) @ rot('X', 90)):
            plate("Steering", "NylonBlack", hull([(0, 27, 5), (0, 42, 3.6)]), 5, [], .8, 0)
        socket_screw('B', (-11, -96, 27), (0, -1, 0), 5)
    with group("Steering"):
        a, b = Vector((-11, -101, 42)), Vector((13, -107, 38))
        ball_stud(a, (0, 1, 0), 1, 4)
        ball_stud(b, KICK.to_3x3() @ Vector((0, 0, -1)), 1, 4)
        for end, other in ((a, b), (b, a)):
            axis = (other - end).normalized()
            up = Vector((0, 1, 0)) if end is a else Vector((0, 0, 1))
            ring("ServoLink", "NylonLinks", end - up * 2.6, end + up * 2.6, 4.4, 2.3, 28, .7)
            cyl("ServoLink", "NylonLinks", end + axis * 3.4, end + axis * 11, 2.7)
        middle, axis = (a + b) / 2, (b - a).normalized()
        cyl("ServoLink", "Anodized", middle - axis, middle + axis, 3.3)


# ---------------------------------------------------------------- front end

def front_tower():
    """In the kick frame, a carbon plate standing perpendicular to the kicked chassis."""
    half = [(0, 57), (12, 57, 5), (29, 64.5, 4), (36, 64, 4), (37, 57, 4), (22, 46, 7), (18.5, 38, 6), (20.5, 24, 5),
            (19.5, 8, 4), (12, 7, 4), (9.5, 13, 3), (6, 24, 5), (0, 25.5)]
    window = [(-6, 50, 2), (6, 50, 2), (6.5, 44, 3), (3, 39.5, 3), (-3, 39.5, 3), (-6.5, 44, 3)]
    cover = [(0, 58), (12, 58, 5), (29, 66, 4), (37.5, 65.5, 4), (38.5, 57, 4), (31, 52.5, 4), (15, 48.5, 5), (8, 51, 3),
             (0, 51)]
    standing = rot('X', 90)
    with at(move(0, -44, 0) @ standing):
        plate("ShockTower", "CarbonFibre", symmetric(half), 4, [window], .3, 1)
    with at(move(0, -48.2, 0) @ standing):
        plate("TowerCover", "NylonBlack", symmetric(cover), 4.4, [], 1.2, 3)
    for s in (-1, 1):
        for x, z in ((12.8, 34), (15.5, 15)):
            socket_screw('F', (s * x, -46.05, z), (0, -1, 0), 8)
        socket_screw('B', (s * 10.5, -50.2, 53.8), (0, -1, 0), 6, 2.5)
        cyl("ShockMounts", "Anodized", (s * 31, -42, 60), (s * 31, -36, 60), 3.4, .4)


FRONT_AXLE = Vector((FRONT_TRACK, FRONT_Y, FRONT_TIRE_R))
FRONT_SHOCK_TOP = kick(31, 33, 60)
FRONT_SHOCK_BOTTOM = kick(64, 44, 1.5)
REAR_SHOCK_TOP = Vector((41, 128.5, 91))
REAR_SHOCK_BOTTOM = Vector((68, 111, 28))


def front_arm():
    """Left arm, in the kick frame."""
    black = "NylonBlack"
    beam("Arm", black, [(15, -61, -3.5), (40, -61, -5.5), (68, -59.5, -4), (93, -57, 0)], 5, 8.5)
    beam("Arm", black, [(15, -37.5, -3.5), (45, -36.5, -5), (75, -37.5, -3), (93, -40, 0)], 5, 7.5)
    for a, b, w, h in (((17, -37), (17, -61), 7, 7), ((27, -37), (45, -60), 3.6, 5), ((45, -37), (27, -60), 3.6, 5),
                       ((53, -37), (53, -60), 5, 6), ((76, -38), (76, -59), 5, 6), ((76, -39), (87, -58), 3.6, 5),
                       ((91, -40), (91, -57), 8, 8)):
        z = lambda x: -4.6 + 4.2 * max(0, (x - 55) / 38)
        beam("Arm", black, [(a[0], a[1], z(a[0])), (b[0], b[1], z(b[0]))], w, h, smooth=1)
    # Ribbed shock mount with its three holes
    for y in (-39.5, -48.5):
        beam("Arm", black, [(54, y, -3.5), (76, y, -2.5)], 3.2, 8, smooth=1)
        for x in (58, 64, 70):
            cyl("Arm", black, (x, y - 1.9, -.5), (x, y + 1.9, -.5), 3.3)
    cyl("Hardware", "SteelBlack", (64, -35, 1.5), (64, -53, 1.5), 1.5)
    cyl("Arm", black, (14.5, -33, -3.5), (14.5, -65, -3.5), 4.1, .6)
    cyl("Arm", black, (93, -37.5, 0), (93, -59.5, 0), 4.3, .8)
    cyl("Hardware", "Steel", (14.5, -31, -3.5), (14.5, -67, -3.5), 1.5)
    cyl("Hardware", "Steel", (93, -36, 0), (93, -61, 0), 1.5)
    socket_screw('B', (93, -59.5, 0), (0, -1, 0), 4)


def front_hub_carrier():
    """Caster block, pivoting on the arm's outer pin. World frame."""
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    pin = kick(93, 48.5, 0)
    cyl("CasterBlock", "NylonBlack", pin + KICK.to_3x3() @ Vector((0, 10, 0)), pin - KICK.to_3x3() @ Vector((0, 8.5, 0)),
        4.6, .8)
    inner = Vector((-11.5, 0, 0))
    beam("CasterBlock", "NylonBlack", [bottom - axis * 2 + inner * .3, bottom + inner, top + inner, top + axis * 2 + inner * .2],
         11, 7, up=(1, 0, 0), smooth=1, chamfer=1.5)
    for p, d in ((top + axis * 2, axis), (bottom - axis * 2, -axis)):
        cyl("CasterBlock", "NylonBlack", p - d * 2.2, p + d * 2.4, 5.4, 1)
        socket_screw('B', p + d * 2.4, d, 8)
    # Carbon camber-link plate on top of the block
    link = FRONT_CAMBER_OUTER
    seat = link - axis * 7
    with at(Matrix.Translation(seat + Vector((1.5, 4, 0))) @ rot('X', -CASTER)):
        plate("LinkPlate", "CarbonFibre", hull([(-1.5, -4, 4.5), (-7, 7, 4), (3, 7, 4)]), 2.5, [], .25, 0)
        for x in (-6.5, 2.5):
            socket_screw('B', (x, 6.8, 1.25), (0, 0, 1), 6)
    beam("CasterBlock", "NylonBlack", [top + inner - axis * 1.5, seat - axis * 3 + Vector((0, 2, 0))], 10, 5, smooth=1)
    ball_stud(link, -axis, 1, 4.6)


def kingpin():
    axle = FRONT_AXLE
    axis = rot('X', -CASTER).to_3x3() @ Vector((0, 0, 1))
    center = Vector((103, axle.y, axle.z))
    return center + axis * 11.5, center - axis * 11.5


FRONT_CAMBER_INNER = kick(22, 50, 18.5)
FRONT_CAMBER_OUTER = Vector((92, -149.5, 59))
STEER_INNER = Vector((26, -115.5, 33))
BELLCRANK_ARM = 17.0  # post to rack pin
STEER_OUTER = Vector((94, -119, 45.5))


def steering_block():
    axle = FRONT_AXLE
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    cyl("SteeringBlock", "NylonBlack", (95, axle.y, axle.z), (108, axle.y, axle.z), 8, 1)
    cyl("SteeringBlock", "NylonBlack", bottom + axis * .6, top - axis * .6, 5, .6)
    bearing((108.05, axle.y, axle.z), (104.5, axle.y, axle.z), 5, 2.5)
    beam("SteeringBlock", "NylonBlack", [(100, axle.y + 5, axle.z - 1), (100, axle.y + 14, axle.z - 1),
                                         (97, -119, axle.z - 1)], 9, 8, smooth=1, chamfer=1.2)
    with at(move(98, -122, axle.z + 4.2)):
        plate("SteeringPlate", "CarbonFibre", hull([(3, -5, 4.2), (2, 5, 4.2), (-4, 3, 4.2)]), 2.5, [], .25, 0)
        for y in (-5, 4):
            socket_screw('B', (3, y, 1.25), (0, 0, 1), 7)
    ball_stud(STEER_OUTER, (0, 0, -1), .8, 1.2)
    # Axle with its 6.5 mm hex
    y, z = axle.y, axle.z
    cyl("Axle", "Anodized", (94, y, z), (126, y, z), 2.45, .4)
    ring("Axle", "Anodized", (108.2, y, z), (110.5, y, z), 4.2, 2.4, 24)
    with at(frame((110.5, y, z), (115, y, z))):
        lathe("Axle", "Anodized", [(g.ngon(6, 11), 0), (g.ngon(6, 12), .5), (g.ngon(6, 12), 4), (g.ngon(6, 11), 4.5)], 36)


# ---------------------------------------------------------------- rear end

DIFF = (REAR_Y, 45.0)
TOP_SHAFT = (101.0, 37.0)
MOTOR = (76.0, 35.0)
SPUR_X, SPUR_R = -29.5, 19.6
PINION_R = 5.9
REAR_AXLE = Vector((REAR_TRACK, REAR_Y, REAR_TIRE_R))
TOWER_Y = 138.0


def gearbox():
    alongX = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))  # plate x,y -> car y,z
    dy, dz = DIFF
    case = hull([(dy, dz, 21), (dy - 26, dz - 2, 16), (TOP_SHAFT[0], TOP_SHAFT[1], 9), (108, 20, 4), (158, 21, 5)])
    skirt = hull([(dy, dz, 23), (dy - 26, dz - 2, 18), (TOP_SHAFT[0], TOP_SHAFT[1], 11), (106, 19.5, 4), (160, 20, 4.5)])
    with group("Drivetrain"):
        with at(alongX):
            plate("Gearbox", "NylonBlack", case, 29, [], 2, 0)
            plate("Gearbox", "NylonBlack", skirt, 7, [], .8, 0)
        for s in (-1, 1):
            cyl("Gearbox", "NylonBlack", (s * 14, dy, dz), (s * 18.5, dy, dz), 13.5, 1)
            bearing((s * 18.6, dy, dz), (s * 16, dy, dz), 9.4, 5.6)
            cyl("Gearbox", "NylonBlack", (s * 14, dy - 25, dz - 2), (s * 16.5, dy - 25, dz - 2), 9.5, .8)
            for k in range(6):  # stiffening ribs around the diff
                a = math.radians(20 + 60 * k)
                beam("Gearbox", "NylonBlack", [(s * 15.2, dy + 12 * math.cos(a), dz + 12 * math.sin(a)),
                                               (s * 14.6, dy + 20 * math.cos(a), dz + 20 * math.sin(a))], 2, 3,
                     up=(1, 0, 0), smooth=1, chamfer=.4)
            # Outdrives
            with at(frame((s * 16, dy, dz), (s * 29, dy, dz))):
                lathe("Outdrives", "SteelBlack", [(4.5, 0), (5.6, 1), (5.6, 5), (6.8, 6.5), (6.8, 13), (4.6, 13), (4.6, 6),
                                                  (0, 6)], 32)
            for y, z in ((dy - 40, 50), (dy + 14, 62), (dy - 14, 66), (dy + 19, 27)):
                cyl("Gearbox", "NylonBlack", (s * 10, y, z), (s * 15.5, y, z), 3.6, .5)
                socket_screw('B', (s * 15.5, y, z), (s, 0, 0), 6)
        # Cross tubes tying the motor plate to the case
        for y, z in ((88, 52), (112, 62)):
            cyl("Gearbox", "NylonBlack", (-24, y, z), (13, y, z), 4, .6)
            socket_screw('B', (13, y, z), (1, 0, 0), 6)
        # Upright that carries the shock tower and the wing mount
        box("Gearbox", "NylonBlack", (0, 146.5, 68), (27, 12, 32), 1.5)
        box("Gearbox", "NylonBlack", (0, 142, 63), (22, 6, 16), 1)
        # Motor plate and spur guard
        motorPlate = hull([(MOTOR[0], MOTOR[1], 18.5), (TOP_SHAFT[0], TOP_SHAFT[1], 14), (113, 58, 6), (90, 18.5, 3)])
        with at(move(-22.8, 0, 0) @ alongX):
            plate("MotorPlate", "NylonBlack", motorPlate, 3.4, [circle(MOTOR[0], MOTOR[1], 6.5)], .5, 0)
            plate("MotorPlate", "Anodized", circle(MOTOR[0], MOTOR[1], 18.9, 48), 2.2,
                  [circle(MOTOR[0], MOTOR[1], 6.6)], .3, 0)
        y, z = TOP_SHAFT
        arc = [math.radians(a) for a in range(10, 121, 10)]
        guard = [[(x, y + r * math.cos(a), z + r * math.sin(a)) for x, r in
                  ((-24, 21.2), (-37, 21.2), (-37, 23.4), (-24, 23.4))] for a in arc]
        g.loft("SpurGuard", "NylonBlack", guard)
        for a in (25, 65, 105):
            a = math.radians(a)
            beam("SpurGuard", "NylonBlack", [(-37, y + 22 * math.cos(a), z + 22 * math.sin(a)),
                                             (-37, y + 13 * math.cos(a), z + 13 * math.sin(a))], 5, 2, up=(1, 0, 0), smooth=1)
        g.loft("SpurGuard", "NylonBlack", [[(x, y + r * math.cos(a), z + r * math.sin(a)) for x, r in
                                          ((-36, 11), (-38, 11), (-38, 14), (-36, 14))] for a in arc])
        # Spur (72T 48P), slipper and pinion (21T)
        with at(frame((SPUR_X + 2, y, z), (SPUR_X - 2, y, z))):
            lathe("Spur", "NylonBlack", [(6, -.5), (15.5, -.5), (16, 0), (g.gear(72, SPUR_R, SPUR_R - 1.15), 0),
                                         (g.gear(72, SPUR_R, SPUR_R - 1.15), 4), (16, 4), (15.5, 3), (6, 3)], 720)
            lathe("Slipper", "Aluminium", [(0, 3), (13.5, 3), (14, 3.4), (14, 5), (13, 5.6), (5, 5.6), (4, 7), (0, 7)], 48)
            lathe("Slipper", "Aluminium", [(0, -3), (13, -3), (14, -2.4), (14, -.6), (0, -.6)], 48)
        cyl("Slipper", "Steel", (-35, y, z), (31, y, z), 2.5, .2)
        for x in (15.5, 27):
            cyl("Slipper", "SteelBlack", (x, y, z), (x + 1.6, y, z), 6, .4)
        coil = [(16.5 + 10.5 * i / 72, y + 5 * math.cos(i * math.pi / 12), z + 5 * math.sin(i * math.pi / 12))
                for i in range(73)]
        tube("Slipper", "SteelBlack", coil, .95, 8)
        lock_nut((28.6, y, z), (1, 0, 0), 7, 5, flange=5)
        with at(frame((SPUR_X + 4, MOTOR[0], MOTOR[1]), (SPUR_X - 6, MOTOR[0], MOTOR[1]))):
            lathe("Pinion", "Steel", [(1.6, 0), (4.6, 0), (4.6, 4), (g.gear(21, PINION_R, PINION_R - 1.2), 4),
                                      (g.gear(21, PINION_R, PINION_R - 1.2), 10), (1.6, 10)], 252)
        cyl("Pinion", "Steel", (-20, MOTOR[0], MOTOR[1]), (-37, MOTOR[0], MOTOR[1]), 1.58, .3)
        rear_mounts()


def rear_mounts():
    """Blue C and D arm mounts, camber-link mount and rear bumper-side parts."""
    for s in (-1, 1):
        box("ArmMounts", "Anodized", (s * 19, 121.5, 21), (13, 6, 12), 2.4)
        box("ArmMounts", "NylonWhite", (s * 19.5, 118.4, 21.5), (6.5, .8, 6.5), .3)
        box("ArmMounts", "Anodized", (s * 20, 164, 21), (14, 6.5, 12), 2.6)
        box("ArmMounts", "NylonWhite", (s * 20.5, 167.2, 21.5), (6.5, .8, 6.5), .3)
        cyl("Hardware", "Steel", (s * 19.5, 119, 21.5), (s * 19.5, 167, 21.5), 1.5)
        socket_screw('B', (s * 10, 160, 58.5), (0, 0, 1), 8)
        ball_stud(REAR_CAMBER_INNER if s > 0 else g.MIRROR @ REAR_CAMBER_INNER, (0, 0, -1), 3, 3)
    box("ArmMounts", "Anodized", (0, 164, 19), (28, 6.5, 6), 1.2)
    beam("LinkMount", "Anodized", [(-25, 158, 55.5), (-12, 160, 55.5), (12, 160, 55.5), (25, 158, 55.5)], 10, 5, smooth=1)
    # Anti-roll bar, 1.2 mm
    box("AntiRollBar", "NylonBlack", (0, 166, 36), (30, 9, 9), 1.5)
    for s in (-1, 1):
        cyl("AntiRollBar", "Anodized", (s * 16, 169, 36), (s * 21, 169, 36), 3.6, .5)
        cyl("AntiRollBar", "Anodized", (s * 55, 146, 37), (s * 50, 149, 37), 3.4, .5)
        tube("AntiRollBar", "NylonLinks", [(s * 53, 147.5, 37), (s * 53, 148, 31), (s * 52, 149, 27)], 2.2)
        ball("AntiRollBar", "NylonLinks", (s * 53, 147.5, 37), 4)
        ball("AntiRollBar", "NylonLinks", (s * 52, 149, 27), 3.6)
    tube("AntiRollBar", "SteelBlack", [(-56, 145.5, 37), (-24, 168, 36), (-21, 169, 36), (21, 169, 36), (24, 168, 36),
                                       (56, 145.5, 37)], .6, 10)


def rear_arm():
    """Left arm 92408 with the pin that carries the lower shock eye."""
    black = "NylonBlack"
    beam("Arm", black, [(19.5, 128, 21.5), (38, 125, 22), (56, 123.5, 23), (76, 127, 25), (95, 131, 28)], 6, 9)
    beam("Arm", black, [(19.5, 158, 21.5), (38, 153, 22), (58, 154, 23.5), (76, 158.5, 26), (95, 157, 28)], 6, 9)
    for a, b, w, h in (((21, 128, 21.5), (21, 158, 21.5), 7, 8), ((30, 128, 22), (52, 153, 23), 4, 6),
                       ((52, 125, 23), (30, 153, 22), 4, 6), ((60, 124, 23.5), (60, 154, 23.5), 5, 7),
                       ((62, 153, 24), (80, 129, 26), 4, 6), ((92, 131, 28), (92, 157, 28), 5, 7)):
        beam("Arm", black, [a, b], w, h, smooth=1)
    beam("Arm", black, [(54, 123, 24), (68, 118.5, 25.5), (79, 126, 26)], 5, 8)
    cyl("Arm", black, (19.5, 125.5, 21.5), (19.5, 160, 21.5), 4.6, .8)
    for y0, y1 in ((126.5, 134), (152, 159.5)):
        cyl("Arm", black, (95, y0, 28), (95, y1, 28), 4.6, .8)
    cyl("Hardware", "Steel", (95, 125, 28), (95, 161, 28), 1.5)
    x, y, z = REAR_SHOCK_BOTTOM
    with at(frame((x, 118, z), (x, y + 3, z))):
        lathe("ShockMounts", "Anodized", [(g.ngon(6, 7), 0), (g.ngon(6, 7), 2.6), (3, 4)], 36)
    cyl("Hardware", "SteelBlack", (x, 122, z), (x, y - 5, z), 1.5)
    lock_nut((x, y - 4.2, z), (0, -1, 0), 5.5, 4, flange=3.8)
    for p in ((95, 126.5, 28),):
        socket_screw('B', p, (0, -1, 0), 4)


REAR_CAMBER_INNER = Vector((19, 156.5, 64))
REAR_CAMBER_OUTER = Vector((89, 147, 66))


def rear_tower():
    z = 98.0
    half = [(0, z - 7), (12, z - 7, 8), (43, z, 6), (51, z + .5, 5), (52, z - 11, 5), (30, z - 24, 8), (18.5, z - 32, 6),
            (16, z - 44, 3), (6, z - 44, 3), (5, z - 36, 3), (0, z - 33)]
    slot = [(-6.5, z - 14.5, 3), (6.5, z - 14.5, 3), (6.5, z - 21, 3), (-6.5, z - 21, 3)]
    cover = [(0, z - 5.6), (12, z - 5.6, 8), (43, z + 1.5, 6), (52.5, z + 2, 6), (53.5, z - 11.5, 6), (48, z - 14, 3),
             (40, z - 9, 3), (12, z - 13, 5), (0, z - 13)]
    standing = rot('X', 90)
    with group("RearTower"):
        with at(move(0, TOWER_Y, 0) @ standing):
            plate("ShockTower", "CarbonFibre", symmetric(half), 4, [slot], .3, 1)
        with at(move(0, TOWER_Y + 3.4, 0) @ standing):
            plate("TowerCover", "NylonBlack", symmetric(cover), 3, [], .9, 1)
        for s in (-1, 1):
            for x, dz in ((12.3, 17.5), (9.2, 29.5), (9.2, 40)):
                socket_screw('B', (s * x, TOWER_Y - 2, z - dz), (0, -1, 0), 10)
            x = REAR_SHOCK_TOP.x
            with at(frame((s * x, TOWER_Y - 2, REAR_SHOCK_TOP.z), (s * x, TOWER_Y - 8.5, REAR_SHOCK_TOP.z))):
                lathe("ShockMounts", "Anodized", [(4, 0), (4, 1), (g.ngon(6, 7.5), 1.2), (g.ngon(6, 7.5), 5), (3, 6.5)], 36)
            cyl("Hardware", "SteelBlack", (s * x, TOWER_Y + 4, REAR_SHOCK_TOP.z), (s * x, 122, REAR_SHOCK_TOP.z), 1.5)
            lock_nut((s * x, 125.5, REAR_SHOCK_TOP.z), (0, -1, 0), 5.5, 4.2, flange=3.8)


# ---------------------------------------------------------------- electronics

def electronics():
    with group("Electronics"):
        base = RIDE_HEIGHT + 2.5
        with at(move(0, 27.5, base)):
            battery()
        # Weight plate, ESC, receiver
        box("WeightPlate", "ChassisHardAnodized", (0, -35, base + .8), (74, 35, 1.5), .3)
        box("ESC", "ElectronicsBlack", (13, -35, base + 9), (33, 34, 15), 1.5)
        box("ESC", "ElectronicsBlack", (34, -35, base + 6), (9, 26, 9), 1)
        lid = move(13, -35, base + 18)
        with at(lid):
            plate("ESC", "ElectronicsBlack", [(-15, -15, 3), (15, -15, 3), (15, 15, 3), (-15, 15, 3)], 4,
                  [circle(0, 0, 12.5, 32)], .5, 0)
            cyl("ESC", "ElectronicsBlack", (0, 0, -1.5), (0, 0, 2), 6)
            for k in range(7):
                with at(rot('Z', k * 360 / 7)):
                    box("ESC", "ElectronicsBlack", (9, 0, 0), (7, 5, .7), .2, rot('X', 30))
            with at(move(0, 0, 2.1)):
                g.text("ESC", "LabelWhite", "R", 8, .12, .2, .4)
        for i in range(5):
            cyl("ESC", "Gold", (3 + i * 5, -17, base + 11), (3 + i * 5, -12.5, base + 11), 2.1, .3)
        box("Receiver", "ElectronicsBlack", (-18, -35, base + 6.5), (18, 33, 10), 1.2)
        for i in range(4):
            box("Receiver", "Gold", (-24 + i * 4, -45, base + 11.7), (2.6, 7, .4), .1)
        with at(frame((-20.5, *MOTOR), (31, *MOTOR), (0, 0, 1))):
            motor()
        with at(move(40.5, 84, 47) @ rot('Z', -78) @ rot('X', 90)):
            fan()
        wires(base)


def wires(base):
    for i, (x, bend) in enumerate(((3, -4), (8, -1), (13, 2))):
        tube("Wires", "ElectronicsBlack", [(x, -14, base + 11), (x + bend, -5, base + 14), (x + bend + 32, 3, base + 25),
                                           (47 - i * 1.5, 25, base + 25.5 + i), (46 - i, 55, base + 25 + i), (32, 72, 52),
                                           (16 + i * 4.5, 85, 54.5)], 1.7, 10, 6)
    tube("Wires", "ElectronicsBlack", [(15, -64, 28), (22, -57, 22), (-6, -54, 22), (-18, -52, 26)], 1.1, 8, 6)


# ---------------------------------------------------------------- wheels


def front_wheel():
    hw, axle = FRONT_TIRE_W / 2, FRONT_AXLE
    with at(frame(axle, axle + wheel_axis(FRONT_CAMBER))):
        tire("FrontTread", FRONT_TIRE_R, hw, 9, 66, 1.9, 1.7)
        wheel(hw, 5, 8)
        lock_nut((0, 0, 7.2), (0, 0, 1), 7, 5.2, "SteelBlack", 5)


def rear_wheel():
    hw, axle = REAR_TIRE_W / 2, REAR_AXLE
    with at(frame(axle, axle + wheel_axis(REAR_CAMBER))):
        tire("RearTread", REAR_TIRE_R, hw, 23, 100, 1.25, 1.3)
        wheel(hw, 2, 12.5)
        lock_nut((0, 0, 11.7), (0, 0, 1), 7, 5.2, "SteelBlack", 5)


# ---------------------------------------------------------------- assembly

def front_roll_bar():
    with at(KICK):
        for s in (-1, 1):
            cyl("AntiRollBar", "Anodized", (s * 17, -34, 3), (s * 28, -34, 3), 3.4, .6)
            ball("AntiRollBar", "NylonLinks", (s * 34, -49, 6), 3.4)
            cyl("AntiRollBar", "NylonLinks", (s * 34, -49, 6), (s * 34, -49, -2), 2)
        tube("AntiRollBar", "SteelBlack", [(-34, -50, 6), (-33, -36, 3.5), (-29, -34, 3), (29, -34, 3), (33, -36, 3.5),
                                           (34, -50, 6)], .55, 10)


def pivots():
    p = {"Steering": tuple(RACK_BALL), "RearWing": (0, 155, 90), "RearTower": (0, TOWER_Y, 75), "Drivetrain": (0, *DIFF)}
    for suffix, s in (("L", 1), ("R", -1)):
        def put(name, v):
            p[f"{name}_{suffix}"] = (v[0] * s, v[1], v[2])
        put("FrontWheel", FRONT_AXLE)
        put("RearWheel", REAR_AXLE)
        put("FrontArm", kick(14.5, 49, -3.5))
        put("RearArm", (19.5, 143, 21.5))
        put("FrontHub", kick(93, 48.5, 0))
        put("FrontKnuckle", (103, FRONT_Y, FRONT_TIRE_R))
        put("RearHub", (95, 143, 28))
        put("FrontShock", FRONT_SHOCK_TOP)
        put("RearShock", REAR_SHOCK_TOP)
        put("FrontCamberLink", FRONT_CAMBER_INNER)
        put("SteeringLink", STEER_INNER)
        put("RearCamberLink", REAR_CAMBER_INNER)
    return p


def build():
    chassis()
    servo()
    electronics()
    gearbox()
    rear_tower()
    with group("RearWing"):
        b7.wing_mount()
        b7.rear_wing()
    with group("Chassis"):
        front_roll_bar()
        up = KICK.to_3x3() @ Vector((0, 0, 1))
        for m in (Matrix.Identity(4), g.MIRROR):
            with at(m):
                ball_stud(FRONT_CAMBER_INNER, -up, 1, 7)
    for suffix, m in sides():
        with at(m):
            with group(f"FrontArm_{suffix}"), at(KICK):
                front_arm()
            with group(f"FrontHub_{suffix}"):
                front_hub_carrier()
            with group(f"FrontKnuckle_{suffix}"):
                steering_block()
            with group(f"FrontShock_{suffix}"):
                shock(FRONT_SHOCK_TOP, FRONT_SHOCK_BOTTOM, 23, False, 5)
            with group(f"FrontCamberLink_{suffix}"):
                turnbuckle(FRONT_CAMBER_INNER, FRONT_CAMBER_OUTER, 25.7)
            with group(f"SteeringLink_{suffix}"):
                turnbuckle(STEER_INNER, STEER_OUTER, 27.0)
                ball_stud(STEER_INNER, (-.6, .25, 0), 2, 3)
            with group(f"RearArm_{suffix}"):
                rear_arm()
            with group(f"RearHub_{suffix}"):
                b7.rear_hub(REAR_AXLE, REAR_CAMBER_OUTER, Vector((25, *DIFF)), 6)
            with group(f"RearShock_{suffix}"):
                shock(REAR_SHOCK_TOP, REAR_SHOCK_BOTTOM, 27.5, True, 6)
            with group(f"RearCamberLink_{suffix}"):
                turnbuckle(REAR_CAMBER_INNER, REAR_CAMBER_OUTER, 27.2)
            with group(f"FrontWheel_{suffix}"):
                front_wheel()
            with group(f"RearWheel_{suffix}"):
                rear_wheel()


def hardpoints():
    """Left side, millimetres, for SeeD. The rack slides, so each steering ball swings about a point straight ahead of it."""
    ahead = KICK.to_3x3() @ Vector((0, -1, 0))
    up = KICK.to_3x3() @ Vector((0, 0, 1))
    kingpinTop, kingpinBottom = kingpin()
    return {
        "frontLowerInner": kick(14.5, 48.5, -3.5), "frontLowerAxis": ahead, "frontLowerOuter": kick(93, 48.5, 0),
        "frontUpperInner": FRONT_CAMBER_INNER, "frontUpperOuter": FRONT_CAMBER_OUTER,
        "frontKingpinTop": kingpinTop, "frontKingpinBottom": kingpinBottom,
        "frontTieInner": STEER_INNER, "frontTieOuter": STEER_OUTER,
        "frontBellcrankPivot": STEER_INNER + ahead * BELLCRANK_ARM, "frontBellcrankAxis": up,
        "frontWheelCenter": FRONT_AXLE, "frontAxle": wheel_axis(FRONT_CAMBER),
        "frontShockTop": FRONT_SHOCK_TOP, "frontShockBottom": FRONT_SHOCK_BOTTOM,
        "rearLowerInner": Vector((19.5, 143, 21.5)), "rearLowerAxis": Vector((0, 1, 0)), "rearLowerOuter": Vector((95, 143, 28)),
        "rearUpperInner": REAR_CAMBER_INNER, "rearUpperOuter": REAR_CAMBER_OUTER,
        "rearWheelCenter": REAR_AXLE, "rearAxle": wheel_axis(REAR_CAMBER),
        "rearShockTop": REAR_SHOCK_TOP, "rearShockBottom": REAR_SHOCK_BOTTOM,
        "driveshaftInner": Vector((25, *DIFF)),
    }
