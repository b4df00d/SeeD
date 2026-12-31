"""Mechanical assemblies of the RC10B7.1 on the hardpoints measured on the real car ('b71 10.rcsetup').

X = car's left, -Y = front, Z = up, millimetres, in the setup's own frame and design pose: the chassis bottom is
at 22.3 and the wheels hang 5 to 7 mm above 0. Parts as in ..\\RC10B71, each carried by its hardpoints.
Chassis, gearbox, towers, servo and steering follow the views of manual 90046 measured in ..\\B71Model.
"""
import math

from mathutils import Matrix, Vector

import b7
import geometry as g
from geometry import at, ball, beam, box, circle, cyl, frame, group, hull, lathe, move, plate, ring, rot, symmetric, tube
from hardware import ball_stud, battery, bearing, fan, lock_nut, motor, shock, sides, socket_screw, turnbuckle
from wheels import tire, wheel

NAME = "RC10B7.1"
WEIGHTS = {("Chassis", "Plate"): 124}  # grams, JConcepts' standard length B7 chassis
FINISHES = {}  # Team Associated's own: blue anodizing, gold shock shafts
SHOCK_INVERTED = {"FrontShock": False, "RearShock": True}  # True: cap on the arm, shaft up

# 'b71 10.rcsetup' as it is, in SeeD's frame: x = right, y = up, z = forward.
SETUP_POINTS = {
    "frontLowerInner": (13.9276, 30.658, 163.8455),
    "frontLowerAxis": (0, 0.382683, 0.92388),
    "frontLowerOuter": (91.43651, 35.6571, 159.4828),
    "frontUpperInner": (20.9353, 55.9992, 166.4681),
    "frontUpperOuter": (90.9394, 65.0732, 158.1035),
    "frontKingpinTop": (102.8365, 57.35076, 149.1409),
    "frontKingpinBottom": (102.8365, 34.67147, 159.7164),
    "frontTieInner": (20.4044, 36.6786, 130.1031),
    "frontTieOuter": (91.8159, 41.87, 132.8884),
    "frontBellcrankPivot": (21.40743, 48.62787, 150.1074),
    "frontBellcrankAxis": (0, 0.9238797, -0.3826829),
    "frontWheelCenter": (108.096, 45.06036, 151.872),
    "frontAxle": (0.999986, 0.0046847, 0.00230207),
    "frontShockTop": (28.6554, 80.4894, 135.9908),
    "frontShockBottom": (65.7, 29.47962, 161.0317),
    "rearLowerInner": (16.8763, 29.8397, -145.4824),
    "rearLowerAxis": (0.0348942, -0.0174418, -0.999239),
    "rearLowerOuter": (92.5798, 34.8675, -126.4964),
    "rearUpperInner": (18.5639, 57.4, -136.1347),
    "rearUpperOuter": (88.4843, 71.98311, -125.2276),
    "rearWheelCenter": (97.13021, 45.6325, -124.8738),
    "rearAxle": (0.9993865, -0.002631068, 0.03492399),
    "rearShockTop": (41.8186, 93.79011, -100.5203),
    "rearShockBottom": (68.9932, 23.2034, -99.18921),
    "driveshaftInner": (17.7563, 41.8956, -127.6758),
}
POINTS = {key: Vector((x, -z, y)) for key, (x, y, z) in SETUP_POINTS.items()}

RIDE_HEIGHT = 22.3  # chassis bottom
FRONT_TIRE_R, REAR_TIRE_R = 38.5, 40.5
FRONT_TIRE_W, REAR_TIRE_W = 21.0, 40.0
KICK_UP = 22.5
KICK_Y = -134.5  # where the hinge pins lie 3.5 mm under the kicked plate, as the bulkhead carries them
CASTER = 25.0

FRONT_AXLE, REAR_AXLE = POINTS["frontWheelCenter"], POINTS["rearWheelCenter"]
FRONT_SHOCK_TOP, FRONT_SHOCK_BOTTOM = POINTS["frontShockTop"], POINTS["frontShockBottom"]
REAR_SHOCK_TOP, REAR_SHOCK_BOTTOM = POINTS["rearShockTop"], POINTS["rearShockBottom"]
FRONT_SHOCK, REAR_SHOCK = (23, 5), (27.5, 6)  # body length, coils of the spring
FRONT_CAMBER_INNER, FRONT_CAMBER_OUTER = POINTS["frontUpperInner"], POINTS["frontUpperOuter"]
REAR_CAMBER_INNER, REAR_CAMBER_OUTER = POINTS["rearUpperInner"], POINTS["rearUpperOuter"]
STEER_INNER, STEER_OUTER = POINTS["frontTieInner"], POINTS["frontTieOuter"]
FRONT_PIN, REAR_PIN = POINTS["frontLowerOuter"], POINTS["rearLowerOuter"]  # middle of the outer hinge pins
DIFF_JOINT = POINTS["driveshaftInner"]

# Kick-up frame: local x = car's left, y = backwards along the kicked plate, z = plate normal.
KICK = move(0, KICK_Y, RIDE_HEIGHT) @ rot('X', -KICK_UP)
# The front end hangs on it, with the arms' outer pins centred on y = -48.5.
FRONT = KICK @ move(0, 48.5 + (KICK.inverted() @ FRONT_PIN).y, 0)


def arm_frame(inner, outer, end):
    """Carries an arm drawn between the pins inner and outer (parallel to y) onto the car's own pins."""
    axis = POINTS[end + "LowerAxis"].normalized()
    axis = -axis if axis.y < 0 else axis
    target = POINTS[end + "LowerOuter"]
    foot = POINTS[end + "LowerInner"]
    foot = foot + axis * (target - foot).dot(axis)

    def basis(a, b, y):
        x = (b - a).normalized()
        m = Matrix((x, y, x.cross(y))).transposed().to_4x4()
        m.translation = b
        return m
    inner, outer = Vector(inner), Vector(outer)
    stretch = Matrix.Scale((target - foot).length / (outer - inner).length, 4, (1, 0, 0))
    return basis(foot, target, axis) @ stretch @ basis(inner, outer, Vector((0, 1, 0))).inverted()


FRONT_ARM = arm_frame((14.5, -48.5, -3.5), (93, -48.5, 0), "front")
REAR_ARM = arm_frame((19.5, 143, 21.5), (95, 143, 28), "rear")


# ---------------------------------------------------------------- chassis

CHASSIS_HALF = [(0, 157), (12, 157), (14, 155), (16, 112, 6), (30, 92, 8), (41, 79, 6), (51, 66, 8), (58, 16, 20),
                (58, -32, 14), (52, -58, 14), (38, -98, 12), (28, -124, 10), (20, KICK_Y - 0.1), (0, KICK_Y - 0.1)]


def chassis():
    with group("Chassis"):
        thickness = 2.5
        with at(move(0, 0, RIDE_HEIGHT + thickness / 2)):
            plate("Plate", "ChassisHardAnodized", symmetric(CHASSIS_HALF), thickness, [], .3, 2)
        with at(KICK @ move(0, 0, thickness / 2)):
            plate("Plate", "ChassisHardAnodized", symmetric([(0, 1), (20, 1), (11, -9, 3), (10, -19.7, 2), (0, -19.7)]), thickness,
                  [], .3, 2)
        for x in (-9, 9):
            box("Plate", "ChassisHardAnodized", (x, 5, RIDE_HEIGHT + thickness), (.8, 96, .5), .1)
        for x in (-33, 33):
            box("BatteryFoam", "Rubber", (x, BATTERY_Y, RIDE_HEIGHT + thickness + .7), (9, 58, 1.4), .4)
        for x, y in ((45, 62), (51, 30), (53, -8), (51, -38), (43, -70), (31, -104), (11, 104), (11, 147), (12, 86)):
            for s in (-1, 1):
                socket_screw('F', (s * x, y, RIDE_HEIGHT), (0, 0, -1), 5)
        for suffix, m in sides():
            with at(m):
                side_rail()
        front_brace()
        bulkhead()
        front_tower()


def side_rail():
    z0 = RIDE_HEIGHT + 2.5
    path = [(38, 78, 9), (46, 69, 14), (51, 55, 15), (55.3, 16, 15), (55.3, -30, 15), (50.5, -55, 15), (42, -78, 15),
            (36.5, -96, 15), (33, -107, 15)]
    beam("SideRails", "NylonBlack", [(x, y, z0 + h / 2, 4.2, h) for x, y, h in path], smooth=6)
    # Top flange, wider than the wall, and the foot screwed to the plate.
    beam("SideRails", "NylonBlack", [(x - .8, y, z0 + h, 7, 2.6) for x, y, h in path], smooth=6, chamfer=.7)
    beam("SideRails", "NylonBlack", [(x - 1.5, y, z0 + 1.2, 9, 2.4) for x, y, h in path[:-1]], smooth=6, chamfer=.6)
    for y in (38, 24, 10, -4, -18):
        box("SideRails", "NylonBlack", (50, y, z0 + 7), (6, 1.8, 13), .4)
    for x, y in ((40, -26), (38, -70), (31, -94)):
        cyl("SideRails", "NylonBlack", (x, y, z0), (x, y, z0 + 8), 3.6)
        beam("SideRails", "NylonBlack", [(x, y, z0 + 3), (x + 8, y - 1, z0 + 3)], 4, 6, smooth=1)
    # Battery hold-down
    with at(move(0, BATTERY_Y, z0)):
        beam("BatteryHolder", "NylonBlack", [(43, 30, 22.5), (51, 28, 22.5), (51, -28, 22.5), (43, -30, 22.5)], 7, 5, smooth=1)
        box("BatteryHolder", "NylonBlack", (45, 0, 25.9), (22, 9, 3), 1.2)
        for y in (21.5, 0, -21.5):
            cyl("BatteryHolder", "NylonBlack", (51, y, 13), (51, y, 24.5), 4)
            socket_screw('B', (51, y, 25 if y else 27.4), (0, 0, 1), 6)


def front_brace():
    """Moulded V joining both rails to the front shock tower, open above the steering. The shell's nose rests on it."""
    half = [(0, -141), (11, -139), (23, -117), (28, -101), (38, -101), (37, -109), (22, -139), (16, -150), (0, -150)]
    with at(move(0, -105, 44) @ rot('X', -16)):
        half = [(p[0], p[1] + 105, *p[2:]) for p in half]
        plate("FrontBrace", "NylonBlack", symmetric(half), 4, [], .9, 3)
    for s in (-1, 1):
        box("FrontBrace", "NylonBlack", (s * 14, -146, 48), (7, 7, 14), 1.5)
        socket_screw('B', (s * 33, -105, 46.1), (0, .28, .96), 6)
        cyl("SideRails", "NylonBlack", (s * 33, -105, RIDE_HEIGHT + 2.5), (s * 33, -105, 43), 4.2)


def bulkhead():
    with at(FRONT):
        box("Bulkhead", "Anodized", (0, -36, -3.5), (22, 8, 7), 1.2)
        box("Bulkhead", "NylonBlack", (0, -50, -3.5), (27, 34, 7), 1.2)
        # Ball-stud mount, -2 mm version: arms that carry the inner camber balls and the tower foot.
        half = [(0, -45), (13, -45), (15, -56), (25, -56, 3), (26.5, -59, 3), (26, -67, 3), (19, -69, 3), (0, -69)]
        with at(move(0, 0, 6.5)):
            plate("BallstudMount", "NylonBlack", symmetric(half), 8, [], 1, 2)
        with at(move(0, -69.2, 6.6) @ rot('X', 90)):
            g.text("BallstudMount", "NylonBlack", "-2mm", 4.2, .5)
        # Sloped nose rising from the mount through the tower arch.
        g.loft("BallstudMount", "NylonBlack", [
            [(-12, -68, 9), (12, -68, 9), (12, -45, 9), (-12, -45, 9)],
            [(-8.5, -64, 13), (8.5, -64, 13), (11, -45, 13), (-11, -45, 13)],
            [(-5.5, -55, 22), (5.5, -55, 22), (9, -45, 22), (-9, -45, 22)],
            [(-4, -52, 25), (4, -52, 25), (7, -45, 25), (-7, -45, 25)]])
        for s in (-1, 1):
            box("BallstudMount", "NylonBlack", (s * 14, -47, 19), (11, 6, 25), 1.5)
        for x, y in ((-7, -36), (7, -36), (-7, -56), (7, -56)):
            socket_screw('F', (x, y, -7), (0, 0, -1), 4)
        # Bumper wraps the front hinge-pin ends.
        g.loft("Bumper", "NylonBlack", [
            [(x, -58, -8.5), (x, -65, -8), (x, -69, -4), (x, -69, 3), (x, -67, 3), (x, -67, -3), (x, -64, -6), (x, -58, -6.5)]
            for x in (-19, 19)])
        for s in (-1, 1):
            steering_bellcrank(s)


# ---------------------------------------------------------------- steering

def steering_bellcrank(s):
    """Inside the front frame: post, bellcrank reaching straight back and half of the steering rack."""
    x, post, pin = s * 10.6, -36.9, -15.1
    cyl("Steering", "NylonBlack", (x, post, 2.5), (x, post, 20), 5.5, .6)
    ring("Steering", "Anodized", (x, post, 20), (x, post, 21), 4.6, 2, 24)
    socket_screw('S', (x, post, 21), (0, 0, 1), 10)
    beam("Steering", "NylonBlack", [(x, post, 17, 10, 6), (x, pin, 17, 7.5, 6)], smooth=1, chamfer=1.4)
    cyl("Steering", "NylonBlack", (x, pin, 14), (x, pin, 20), 4.2, .8)
    ring("Steering", "Anodized", (x, pin, 13), (x, pin, 14), 4.6, 2, 24)
    beam("Steering", "NylonBlack", [(0, pin, 10, 7, 5.5), (x, pin, 10, 7, 5.5), (s * 20.4, pin + .8, 13, 6, 10)], smooth=1)


SERVO = move(0, -20, 9.3)
SERVO_BALL = SERVO @ Vector((-11, -101, 42))
CRANK_BALL = FRONT @ Vector((11, -21.1, 26.7))


def servo():
    with group("Electronics"), at(SERVO):
        box("Servo", "ElectronicsBlack", (0, -75, 27), (40, 24, 20), 1.0)
        box("Servo", "Aluminium", (0, -75, 27), (40.3, 11, 19), .6)
        box("Servo", "ElectronicsBlack", (0, -84, 27), (39, 9, 20.3), 1.6)
        for s in (-1, 1):
            box("Servo", "ElectronicsBlack", (s * 24, -80, 27), (8, 2.8, 18), .6)
            box("ServoMounts", "NylonBlack", (s * 27, -83, 23.5), (8, 5, 16), 1)
            socket_screw('B', (s * 25, -86, 28), (0, -1, 0), 6)
        with at(move(0, -78, 37.25)):
            g.text("Servo", "LabelWhite", "REEDY", 6, .1, .25, .15)
        cyl("Servo", "Gold", (-11, -88, 27), (-11, -92, 27), 3, .2)
        with at(move(-11, -93.5, 0) @ rot('X', 90)):
            plate("Steering", "NylonBlack", hull([(0, 27, 5), (0, 42, 3.6)]), 5, [], .8, 0)
        socket_screw('B', (-11, -96, 27), (0, -1, 0), 5)
    with group("Steering"):
        a, b = SERVO_BALL, CRANK_BALL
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
    """A carbon plate standing perpendicular to the kicked chassis."""
    half = [(0, 57), (12, 57, 5), (26.5, 64.5, 4), (33.5, 64, 4), (34.7, 57, 4), (22, 46, 7), (18.5, 38, 6), (20.5, 24, 5),
            (19.5, 8, 4), (12, 7, 4), (9.5, 13, 3), (6, 24, 5), (0, 25.5)]
    window = [(-6, 50, 2), (6, 50, 2), (6.5, 44, 3), (3, 39.5, 3), (-3, 39.5, 3), (-6.5, 44, 3)]
    cover = [(0, 58), (12, 58, 5), (26.5, 66, 4), (35, 65.5, 4), (36, 57, 4), (28.5, 52.5, 4), (15, 48.5, 5), (8, 51, 3),
             (0, 51)]
    top = FRONT.inverted() @ FRONT_SHOCK_TOP
    with at(FRONT @ move(0, -52.3, top.z - 60) @ rot('X', 90)):  # the outline has its shock hole at 60
        plate("ShockTower", "CarbonFibre", symmetric(half), 4, [window], .3, 1)
        with at(move(0, 0, 4.2)):
            plate("TowerCover", "NylonBlack", symmetric(cover), 4.4, [], 1.2, 3)
        for s in (-1, 1):
            for x, z in ((12.8, 34), (15.5, 15)):
                socket_screw('F', (s * x, z, 2.05), (0, 0, 1), 8)
            socket_screw('B', (s * 10.5, 53.8, 6.2), (0, 0, 1), 6, 2.5)
            cyl("ShockMounts", "Anodized", (s * top.x, 60, -2), (s * top.x, 60, -5), 3.4, .4)


def front_arm():
    """Left arm, in the frame of its pins."""
    eye = FRONT_ARM.inverted() @ FRONT_SHOCK_BOTTOM
    black = "NylonBlack"
    beam("Arm", black, [(15, -61, -3.5), (40, -61, -5.5), (68, -59.5, -4), (93, -57, 0)], 5, 8.5)
    beam("Arm", black, [(15, -37.5, -3.5), (45, -36.5, -5), (75, -37.5, -3), (93, -40, 0)], 5, 7.5)
    for a, b, w, h in (((17, -37), (17, -61), 7, 7), ((27, -37), (45, -60), 3.6, 5), ((45, -37), (27, -60), 3.6, 5),
                       ((48, -37), (48, -60), 4, 6), ((76, -38), (76, -59), 5, 6), ((76, -39), (87, -58), 3.6, 5),
                       ((91, -40), (91, -57), 8, 8)):
        z = lambda x: -4.6 + 4.2 * max(0, (x - 55) / 38)
        beam("Arm", black, [(a[0], a[1], z(a[0])), (b[0], b[1], z(b[0]))], w, h, smooth=1)
    # Ribbed shock mount with its three holes
    for y in (eye.y - 4.6, eye.y + 4.6):
        beam("Arm", black, [(48, y, -7), (60, y, -5.5), (77, y, -3.5)], 3.2, 7, smooth=1)
        for dx in (-6, 0, 6):
            cyl("Arm", black, (eye.x + dx, y - 1.9, eye.z), (eye.x + dx, y + 1.9, eye.z), 3.3)
    cyl("Hardware", "SteelBlack", (eye.x, eye.y - 9, eye.z), (eye.x, eye.y + 9, eye.z), 1.5)
    cyl("Arm", black, (14.5, -33, -3.5), (14.5, -65, -3.5), 4.1, .6)
    cyl("Arm", black, (93, -37.5, 0), (93, -59.5, 0), 4.3, .8)
    cyl("Hardware", "Steel", (14.5, -31, -3.5), (14.5, -67, -3.5), 1.5)
    cyl("Hardware", "Steel", (93, -36, 0), (93, -61, 0), 1.5)
    socket_screw('B', (93, -59.5, 0), (0, -1, 0), 4)


def front_hub_carrier():
    """Caster block, pivoting on the arm's outer pin. World frame."""
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    pin = FRONT_PIN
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
    return POINTS["frontKingpinTop"], POINTS["frontKingpinBottom"]


def steering_block():
    axle = FRONT_AXLE
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    cyl("SteeringBlock", "NylonBlack", bottom + axis * .6, top - axis * .6, 5, .6)
    square = move(0, axle.y, axle.z) @ rot('X', -CASTER)
    link = square.inverted() @ STEER_OUTER
    # The steering arm runs back square to the kingpin: local y = backwards, z = along the kingpin.
    with at(square):
        beam("SteeringBlock", "NylonBlack", [(100, 4, -3), (100, 11, link.z - 10), (98.5, link.y + 1, link.z - 10)], 9, 6.5,
             smooth=1, chamfer=1.2)
        with at(move(0, link.y, link.z - 5.9)):
            plate("SteeringPlate", "CarbonFibre", hull([(101, -5, 4.2), (100, 5, 4.2), (link.x, 0, 4.2)]), 2.5, [], .25, 0)
            for y in (-5, 4):
                socket_screw('B', (101, y, 1.25), (0, 0, 1), 7)
        ball_stud(link, (0, 0, -1), .7, 4)
    # Axle with its 6.5 mm hex, drawn for a wheel centre at x = 110
    y, z = axle.y, axle.z
    with at(move(axle.x - 110, 0, 0)):
        cyl("SteeringBlock", "NylonBlack", (95, y, z), (108, y, z), 8, 1)
        bearing((108.05, y, z), (104.5, y, z), 5, 2.5)
        cyl("Axle", "Anodized", (94, y, z), (126, y, z), 2.45, .4)
        ring("Axle", "Anodized", (108.2, y, z), (110.5, y, z), 4.2, 2.4, 24)
        with at(frame((110.5, y, z), (115, y, z))):
            lathe("Axle", "Anodized", [(g.ngon(6, 11), 0), (g.ngon(6, 12), .5), (g.ngon(6, 12), 4), (g.ngon(6, 11), 4.5)], 36)


# ---------------------------------------------------------------- rear end

DIFF = (DIFF_JOINT.y, DIFF_JOINT.z)
TOP_SHAFT = (79.6, 46.3)
MOTOR = (54.6, 44.3)
SPUR_X, SPUR_R = -29.5, 19.6
PINION_R = 5.9
TOWER_Y = REAR_SHOCK_TOP.y + 9.7


def gearbox():
    alongX = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))  # plate x,y -> car y,z
    dy, dz = DIFF
    case = hull([(dy, dz, 16), (dy - 24, dz + 1, 14), (*TOP_SHAFT, 9), (87, 29.5, 4), (144, 30, 5)])
    skirt = hull([(dy, dz, 17), (dy - 24, dz + 1, 16), (*TOP_SHAFT, 11), (85, 29, 4), (146, 29.3, 4.4)])
    with group("Drivetrain"):
        with at(alongX):
            plate("Gearbox", "NylonBlack", case, 20, [], 2, 0)
            plate("Gearbox", "NylonBlack", skirt, 7, [], .8, 0)
        for s in (-1, 1):
            cyl("Gearbox", "NylonBlack", (s * 9, dy, dz), (s * 11.4, dy, dz), 12, .8)
            bearing((s * 11.5, dy, dz), (s * 9, dy, dz), 9.4, 5.6)
            cyl("Gearbox", "NylonBlack", (s * 9, dy - 24, dz + 1), (s * 12, dy - 24, dz + 1), 9.5, .8)
            for k in range(6):  # stiffening ribs around the diff
                a = math.radians(20 + 60 * k)
                beam("Gearbox", "NylonBlack", [(s * 10.6, dy + 11 * math.cos(a), dz + 11 * math.sin(a)),
                                               (s * 10, dy + 15.5 * math.cos(a), dz + 15.5 * math.sin(a))], 2, 3,
                     up=(1, 0, 0), smooth=1, chamfer=.4)
            # Outdrives, their cups around the joints of the drive shafts
            with at(frame((s * (DIFF_JOINT.x - 7), dy, dz), (s * DIFF_JOINT.x, dy, dz))):
                lathe("Outdrives", "SteelBlack", [(4.5, 0), (5.6, 1), (5.6, 3), (6.8, 4.5), (6.8, 13), (4.6, 13), (4.6, 2.6),
                                                  (0, 2.6)], 32)
            for y, z in ((dy - 41, 53), (dy + 11, 54), (dy - 12, 56), (dy + 15, 32)):
                cyl("Gearbox", "NylonBlack", (s * 8, y, z), (s * 13, y, z), 3.6, .5)
                socket_screw('B', (s * 13, y, z), (s, 0, 0), 6)
        # Cross tubes tying the motor plate to the case
        for y, z in ((66.6, 61.3), (91, 59)):
            cyl("Gearbox", "NylonBlack", (-24, y, z), (13, y, z), 4, .6)
            socket_screw('B', (13, y, z), (1, 0, 0), 6)
        # Upright that carries the shock tower and the wing mount
        box("Gearbox", "NylonBlack", (0, TOWER_Y + 8.5, 69), (27, 12, 36), 1.5)
        box("Gearbox", "NylonBlack", (0, TOWER_Y + 4, 64), (22, 6, 18), 1)
        # Motor plate and spur guard
        motorPlate = hull([(MOTOR[0], MOTOR[1], 18.5), (TOP_SHAFT[0], TOP_SHAFT[1], 14), (91, 59, 6), (69, 28, 3)])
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
    """Blue C and D arm mounts on the toed-in hinge pins, camber-link mount and anti-roll bar."""
    axis = POINTS["rearLowerAxis"].normalized()
    axis = -axis if axis.y < 0 else axis
    pin = REAR_ARM @ Vector((19.5, 143, 21.5))
    for m in (Matrix.Identity(4), g.MIRROR):
        with at(m):
            for along, depth, face in ((-21.5, 6, -24.6), (21, 6.5, 24.2)):
                box("ArmMounts", "Anodized", pin + axis * along, (13, depth, 12), 2.4)
                box("ArmMounts", "NylonWhite", pin + axis * face, (6.5, .8, 6.5), .3)
            cyl("Hardware", "Steel", pin - axis * 24, pin + axis * 24, 1.5)
            socket_screw('B', (10, REAR_CAMBER_INNER.y + 3.5, REAR_CAMBER_INNER.z - 5.5), (0, 0, 1), 8)
            ball_stud(REAR_CAMBER_INNER, (0, 0, -1), 1.5, 4)
    box("ArmMounts", "Anodized", (0, pin.y + 21, 28), (24, 6.5, 6), 1.2)
    x, y, z = REAR_CAMBER_INNER
    beam("LinkMount", "Anodized", [(-x - 6, y + 1, z - 8), (-12, y + 3.5, z - 8), (12, y + 3.5, z - 8), (x + 6, y + 1, z - 8)],
         10, 5, smooth=1)
    # Anti-roll bar, 1.2 mm
    with at(move(0, -14.5, 4)):
        box("AntiRollBar", "NylonBlack", (0, 166, 36), (26, 9, 9), 1.5)
        for s in (-1, 1):
            cyl("AntiRollBar", "Anodized", (s * 14, 169, 36), (s * 19, 169, 36), 3.6, .5)
            cyl("AntiRollBar", "Anodized", (s * 55, 146, 37), (s * 50, 149, 37), 3.4, .5)
            tube("AntiRollBar", "NylonLinks", [(s * 53, 147.5, 37), (s * 53, 148, 31), (s * 52, 149, 27)], 2.2)
            ball("AntiRollBar", "NylonLinks", (s * 53, 147.5, 37), 4)
            ball("AntiRollBar", "NylonLinks", (s * 52, 149, 27), 3.6)
        tube("AntiRollBar", "SteelBlack", [(-56, 145.5, 37), (-24, 168, 36), (-21, 169, 36), (21, 169, 36), (24, 168, 36),
                                           (56, 145.5, 37)], .6, 10)


def rear_arm():
    with at(REAR_ARM):
        rear_arm_body()
    rear_shock_mount()


def rear_arm_body():
    """Left arm 92408, in the frame of its pins."""
    black = "NylonBlack"
    beam("Arm", black, [(19.5, 128, 21.5), (38, 129.5, 22), (56, 131, 23), (76, 131, 25), (95, 131, 28)], 6, 9)
    beam("Arm", black, [(19.5, 158, 21.5), (38, 153, 22), (58, 154, 23.5), (76, 158.5, 26), (95, 157, 28)], 6, 9)
    for a, b, w, h in (((21, 128, 21.5), (21, 158, 21.5), 7, 8), ((30, 128, 22), (52, 153, 23), 4, 6),
                       ((52, 131, 23), (30, 153, 22), 4, 6), ((60, 131, 23.5), (60, 154, 23.5), 5, 7),
                       ((62, 153, 24), (80, 132, 26), 4, 6), ((92, 131, 28), (92, 157, 28), 5, 7)):
        beam("Arm", black, [a, b], w, h, smooth=1)
    cyl("Arm", black, (19.5, 125.5, 21.5), (19.5, 160, 21.5), 4.6, .8)
    for y0, y1 in ((126.5, 134), (152, 159.5)):
        cyl("Arm", black, (95, y0, 28), (95, y1, 28), 4.6, .8)
    cyl("Hardware", "Steel", (95, 125, 28), (95, 161, 28), 1.5)
    socket_screw('B', (95, 126.5, 28), (0, -1, 0), 4)


def rear_hub():
    carried = move(*(REAR_PIN - Vector((95, 143, 28))))  # b7's hub sits on that pin
    with at(carried):
        b7.rear_hub(*(carried.inverted() @ p for p in (REAR_AXLE, REAR_CAMBER_OUTER, DIFF_JOINT)), 6)
    x, y, z = REAR_CAMBER_OUTER
    box("LinkMount", "Anodized", (x - .5, y + 1.5, z - 7), (8, 11, 4), .8)


def rear_shock_mount():
    """Gull dropper on the arm's front face, the shock eye cantilevered ahead of it."""
    x, y, z = REAR_SHOCK_BOTTOM
    beam("Arm", "NylonBlack", [REAR_ARM @ Vector((48, 130, 22.5)), (x - 8, y + 12, z + 1), (x + 5, y + 12, z + 1),
                               REAR_ARM @ Vector((82, 131, 25.5))], 5, 9, smooth=1)
    with at(frame((x, y + 9.6, z), (x, y + 5, z))):
        lathe("ShockMounts", "Anodized", [(g.ngon(6, 7), 0), (g.ngon(6, 7), 2.6), (3, 4.6)], 36)
    cyl("Hardware", "SteelBlack", (x, y + 14, z), (x, y - 5, z), 1.5)
    lock_nut((x, y - 4.2, z), (0, -1, 0), 5.5, 4, flange=3.8)


def rear_tower():
    z = REAR_SHOCK_TOP.z + 7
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
            cyl("Hardware", "SteelBlack", (s * x, TOWER_Y + 4, REAR_SHOCK_TOP.z), (s * x, REAR_SHOCK_TOP.y - 6.5, REAR_SHOCK_TOP.z), 1.5)
            lock_nut((s * x, REAR_SHOCK_TOP.y - 3, REAR_SHOCK_TOP.z), (0, -1, 0), 5.5, 4.2, flange=3.8)


# ---------------------------------------------------------------- electronics

BATTERY_Y = 10.0


def electronics(wireX=47, batteryY=BATTERY_Y):
    """wireX: how far out the motor wires pass the battery."""
    base = RIDE_HEIGHT + 2.5
    with group("Electronics"):
        with at(move(0, batteryY, base)):
            battery()
        with at(frame((-20.5, *MOTOR), (31, *MOTOR), (0, 0, 1))):
            motor()
    with group("Electronics"), at(move(0, -17.5, 0)):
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
        wires(base, wireX, batteryY - 7)


def motor_fan():
    with group("Electronics"), at(move(40, 59, 41.5) @ rot('Z', -80) @ rot('X', 90)):
        fan()


def wires(base, outer, front):
    """front: y where the motor wires come over the front edge of the battery."""
    for i, (x, bend) in enumerate(((3, -4), (8, -1), (13, 2))):
        tube("Wires", "ElectronicsBlack", [(x, -14, base + 11), (x + bend, front - 8, base + 14), (x + bend + outer - 15, front, base + 25),
                                           (outer - i * 1.5, 25, base + 25 + i), (outer - 4 - i, 54, base + 24 + i), (30, 70, base + 34),
                                           (16 + i * 4.5, 81.3, base + 39.2)], 1.7, 10, 6)
    tube("Wires", "ElectronicsBlack", [(15, -68, base + 12), (22, -57, base + 6.5), (-6, -54, base + 6.5), (-18, -52, base + 10)], 1.1, 8, 6)


# ---------------------------------------------------------------- wheels


def front_wheel():
    hw, axle = FRONT_TIRE_W / 2, FRONT_AXLE
    with at(frame(axle, axle + POINTS["frontAxle"])):
        tire("FrontTread", FRONT_TIRE_R, hw, 9, 66, 1.9, 1.7)
        wheel(hw, 5, 8)
        lock_nut((0, 0, 7.2), (0, 0, 1), 7, 5.2, "SteelBlack", 5)


def rear_wheel():
    hw, axle = REAR_TIRE_W / 2, REAR_AXLE
    with at(frame(axle, axle + POINTS["rearAxle"])):
        tire("RearTread", REAR_TIRE_R, hw, 23, 100, 1.25, 1.3)
        wheel(hw, 6.5, 13.5)
        lock_nut((0, 0, 12.7), (0, 0, 1), 7, 5.2, "SteelBlack", 5)


# ---------------------------------------------------------------- assembly

def front_roll_bar():
    with at(FRONT):
        for s in (-1, 1):
            cyl("AntiRollBar", "Anodized", (s * 16, -29.5, 4), (s * 26, -29.5, 4), 3.4, .6)
            ball("AntiRollBar", "NylonLinks", (s * 36, -51, 5), 3.4)
            cyl("AntiRollBar", "NylonLinks", (s * 36, -51, 5), (s * 36, -51, -2), 2)
        tube("AntiRollBar", "SteelBlack", [(-36, -52, 5), (-31, -32, 4), (-27, -29.5, 4), (27, -29.5, 4), (31, -32, 4),
                                           (36, -52, 5)], .55, 10)


def pivots():
    p = {"Steering": tuple(CRANK_BALL), "RearWing": (0, TOWER_Y + 17, 94), "RearTower": (0, TOWER_Y, 75), "Drivetrain": (0, *DIFF)}
    for suffix, s in (("L", 1), ("R", -1)):
        def put(name, v):
            p[f"{name}_{suffix}"] = (v[0] * s, v[1], v[2])
        put("FrontWheel", FRONT_AXLE)
        put("RearWheel", REAR_AXLE)
        put("FrontArm", FRONT_ARM @ Vector((14.5, -48.5, -3.5)))
        put("RearArm", REAR_ARM @ Vector((19.5, 143, 21.5)))
        put("FrontHub", FRONT_PIN)
        put("FrontKnuckle", (kingpin()[0] + kingpin()[1]) / 2)
        put("RearHub", REAR_PIN)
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
    motor_fan()
    gearbox()
    rear_tower()
    with group("RearWing"), at(move(0, TOWER_Y - 138, 4)):
        b7.wing_mount()
        b7.rear_wing()
    with group("Chassis"):
        front_roll_bar()
        up = KICK.to_3x3() @ Vector((0, 0, 1))
        for m in (Matrix.Identity(4), g.MIRROR):
            with at(m):
                ball_stud(FRONT_CAMBER_INNER, -up, 1, 7.4)
    for suffix, m in sides():
        with at(m):
            with group(f"FrontArm_{suffix}"), at(FRONT_ARM):
                front_arm()
            with group(f"FrontHub_{suffix}"):
                front_hub_carrier()
            with group(f"FrontKnuckle_{suffix}"):
                steering_block()
            with group(f"FrontShock_{suffix}"):
                shock(FRONT_SHOCK_TOP, FRONT_SHOCK_BOTTOM, *FRONT_SHOCK, False)
            with group(f"FrontCamberLink_{suffix}"):
                turnbuckle(FRONT_CAMBER_INNER, FRONT_CAMBER_OUTER, 25.7)
            with group(f"SteeringLink_{suffix}"):
                turnbuckle(STEER_INNER, STEER_OUTER, 27.0)
                ball_stud(STEER_INNER, KICK.to_3x3() @ Vector((0, 1, 0)), .7, 4)
            with group(f"RearArm_{suffix}"):
                rear_arm()
            with group(f"RearHub_{suffix}"):
                rear_hub()
            with group(f"RearShock_{suffix}"):
                shock(REAR_SHOCK_TOP, REAR_SHOCK_BOTTOM, *REAR_SHOCK, True)
            with group(f"RearCamberLink_{suffix}"):
                turnbuckle(REAR_CAMBER_INNER, REAR_CAMBER_OUTER, 27.2)
            with group(f"FrontWheel_{suffix}"):
                front_wheel()
            with group(f"RearWheel_{suffix}"):
                rear_wheel()


def hardpoints():
    """Left side, millimetres, for SeeD."""
    return POINTS
