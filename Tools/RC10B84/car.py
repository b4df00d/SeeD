"""Mechanical assemblies of the RC10B84, kit carpet setup. X = car's left, -Y = front, Z = up, ground at Z = 0.

Sources: manual 90050 (9 Mar 2026) for the setup sheet, link, shock, driveshaft and hardware sizes;
its page 24 front and rear views and page 15 top views for the suspension points, towers and rear gearbox, with the rear
hinge pins at the height measured on a real B7.1; the manufacturer's plan-view photo for the rest.
"""
import math

from mathutils import Matrix, Vector

import b7
import geometry as g
from geometry import at, ball, beam, box, circle, cyl, frame, group, hull, lathe, move, plate, ring, rot, symmetric, tube
from hardware import (ball_stud, battery, bearing, fan, lock_nut, motor, shock, sides, socket_screw, turnbuckle,
                      wheel_axis)
from wheels import tire, wheel

NAME = "RC10B84"
FINISHES = {}  # Team Associated's own: blue anodizing, gold shock shafts
SHOCK_INVERTED = {"FrontShock": False, "RearShock": False}
WHEELBASE = 287.5
FRONT_Y, REAR_Y = -WHEELBASE / 2, WHEELBASE / 2
RIDE_HEIGHT = 11.0
PLATE = 2.5
BASE = RIDE_HEIGHT + PLATE  # top of the chassis plate
FRONT_TIRE_R, REAR_TIRE_R = 40.0, 41.0
FRONT_TIRE_W, REAR_TIRE_W = 27.0, 40.0
KICK_UP = 10.0
KICK_Y = -113.0
CASTER = 18.0
FRONT_CAMBER, REAR_CAMBER = -1.0, -1.0  # degrees, negative = top in
FRONT_TRACK, REAR_TRACK = 111.5, 103.0  # wheel centre from the car's centre line
STANDING = rot('X', 90)  # plate outlines drawn as (x, z)

# Chassis kick-up frame: local x = car's left, y = backwards along the kicked plate, z = plate normal.
KICK = move(0, KICK_Y, RIDE_HEIGHT) @ rot('X', -KICK_UP)
KICK_FORWARD = KICK.to_3x3() @ Vector((0, -1, 0))
KICK_NORMAL = KICK.to_3x3() @ Vector((0, 0, 1))


def kick(x, forward, up):
    return KICK @ Vector((x, -forward, up))


FRONT_AXLE = Vector((FRONT_TRACK, FRONT_Y, FRONT_TIRE_R))
FRONT_PIN = kick(92, 35, 10)  # arm to caster block
FRONT_SHOCK_TOP = kick(22, 55, 65)
FRONT_SHOCK_BOTTOM = kick(58, 57, 6)
FRONT_CAMBER_INNER = kick(18.6, 31.7, 36)
FRONT_CAMBER_OUTER = kick(87.4, 34, 40.7)
FRONT_DIFF = Vector((0, -146, 36))
KINGPIN_X, KINGPIN_HALF = 99.0, 17.5
CRANK_POST = Vector((25, -83.5, 0))
STEER_INNER = Vector((28.3, -117, 42.5))
STEER_OUTER = Vector((91, -122.5, 46))

REAR_AXLE = Vector((REAR_TRACK, REAR_Y, REAR_TIRE_R))
REAR_DIFF = Vector((0, REAR_Y, 32))
REAR_PIN_INNER = Vector((17.5, 144.25, 18.5))
REAR_PIN = Vector((93, 144.25, 31.2))  # arm to hub
REAR_SHOCK_TOP = Vector((36.2, 127, 83.7))
REAR_SHOCK_BOTTOM = Vector((69.4, 125.5, 22.3))
REAR_CAMBER_INNER = Vector((22.7, 148.3, 46.2))
REAR_CAMBER_OUTER = Vector((88.4, 146, 61.7))
REAR_TOWER_Y = 141.5
HUB = move(REAR_PIN.x - 95, REAR_PIN.y - 143, REAR_PIN.z - 28)  # places the B7.1 hub on this car's pin
WING = move(0, REAR_TOWER_Y - 147, -5)  # and its wing

SHAFT_Z = 36.0  # centre driveline
FRONT_JOINT, REAR_JOINT = 21.0, 18.0  # outdrive joints from the centre line, one 78.5 and one 69 mm bone away from the wheels


# ---------------------------------------------------------------- chassis

PLATE_HALF = [(0, 172), (13, 172, 2), (13.5, 131, 4), (17, 128, 3), (33, 124, 5), (48.5, 114, 4), (48.5, -94, 6),
              (33, KICK_Y + .1), (0, KICK_Y + .1)]
KICKED_HALF = [(0, 0), (32.8, 0), (22, -11, 4), (13.5, -14, 4), (13, -65, 2), (0, -65)]
SCREWS = [(-29.4, 121.2), (29.7, 121.3), (-17.2, 126.3), (17.1, 126.5), (-7.3, 126.2), (7.6, 126.3), (-5.2, 136), (5.2, 136),
          (-5.4, 168), (5.4, 168), (0, 115.7), (0, 72.1), (0, 36.8), (-11.4, -2.5), (11.6, -2.5), (-11.4, -9.7), (12, -9.7),
          (-11.5, -35.8), (12, -35.8), (-11.5, -43.3), (12, -43.3), (-38, -19.5), (38.4, -19.5), (0, -83.2), (0, -98.3),
          (-25, -93.3), (25.9, -93.3), (-27.4, -111), (27.4, -111)]
POCKETS = [[(-38.8, 103.3), (-19.1, 115.5), (-9.5, 105), (-4.5, 10.4), (-12.7, 7.2)],
           [(6.9, 100.6), (21.2, 115.7), (35.5, 108.1), (14.6, 8.8), (5.1, 8.6)],
           [(-36.7, 15.4), (-38, 69.9), (-33.5, 71.6), (-14.2, -34.7), (-18.9, -39.6), (-23.3, -35.3), (-32.4, -19), (-26.9, -6),
            (-25.6, 5.9)],
           [(34.8, 70.3), (39.5, 70.4), (39.3, 17.6), (33.4, 12.9), (31.2, 7.6), (20.6, -38.8), (16.9, -38.3), (18.3, -16.5)],
           [(-35.7, -26.9), (-32.2, -26.6), (-25.7, -43.7), (-29.5, -44.5), (-35.7, -39.7)],
           [(25.5, -41.5), (36.2, -26.6), (39.1, -37.3), (36.4, -42.2), (29.3, -44.7)],
           [(-7, -21.5), (7, -21.5), (7, -7.5), (-7, -7.5)]]
BATTERY_HOLES = [(-42, y) for y in (24, 31, 38, 45, 52, 59)]


def chassis():
    outline = symmetric(PLATE_HALF)
    slots = [hull([(s * 14, -104, 4.5), (s * 12, -61, 4.5)]) for s in (-1, 1)]
    window = [(-6.5, 146.5), (6.5, 146.5), (6.5, 159.5), (-6.5, 159.5)]
    holes = [circle(x, y, 1.9, 16) for x, y in BATTERY_HOLES]
    depth = .9  # machined into the top face
    with at(move(0, 0, RIDE_HEIGHT + (PLATE - depth) / 2)):
        plate("Plate", "ChassisHardAnodized", outline, PLATE - depth, holes + [window], .3, 2)
    with at(move(0, 0, BASE - depth / 2)):
        plate("Plate", "ChassisHardAnodized", outline, depth, holes + slots + POCKETS + [window], .1, 2)
    with at(KICK @ move(0, 0, PLATE / 2)):
        plate("Plate", "ChassisHardAnodized", symmetric(KICKED_HALF), PLATE,
              [[(-4.5, -37), (4.5, -37), (4.5, -54), (-4.5, -54)]], .3, 2)
        for x, y in ((-5, -61), (5, -61), (-6, -8), (6, -8), (-6, -22), (6, -22)):
            socket_screw('F', (x, y, -PLATE / 2), (0, 0, -1), 5)
    for x, y in SCREWS:
        socket_screw('F', (x, y, RIDE_HEIGHT), (0, 0, -1), PLATE - .1)
    with at(move(38, 96, BASE + .02) @ rot('Z', 90)):
        g.text("Engraving", "Aluminium", "ASSOCIATED", 5.6, .06, .2, .12)
    with at(move(42.6, 96, BASE + .02) @ rot('Z', 90)):
        g.text("Engraving", "Aluminium", "#92500 RC10B84", 3, .06, 0, .02)
    for suffix, m in sides():
        with at(m):
            side_rail()
    for s, y in ((-1, -14), (1, -14)):  # body and brace bosses standing on the trays
        beam("SideRails", "NylonBlack", [(s * 33.5, y, BASE + 3.5), (s * 54, y, BASE + 3.5)], 6.5, 7, smooth=1)
        cyl("SideRails", "NylonBlack", (s * 35, y, BASE), (s * 35, y, BASE + 9), 4, .8)
        socket_screw('B', (s * 35, y, BASE + 9), (0, 0, 1), 6)
    lower_braces()


def side_rail():
    """Left tray: floor lapping over the plate, and a raked wall."""
    outer = [(39, 122), (58.6, 114), (58.6, 5), (63, -31), (63, -90), (32, -113)]
    inner = [(33, 117), (43, 108), (43, 5), (43, -31), (42, -86), (25, -110)]
    path = []
    for (ox, oy), (ix, iy) in zip(outer, inner):
        path.append((ox, oy, ix, iy))
    def section(ox, oy, ix, iy):
        d = Vector((ox - ix, oy - iy)).normalized()
        p = lambda t, z: (ox - d.x * t, oy - d.y * t, RIDE_HEIGHT + z)
        return [(ix, iy, BASE + 1.4), (ix, iy, BASE), p(10, 2.5), p(4, .6), p(1.6, .6), p(0, 3), p(0, 13.4), p(.6, 14), p(2.2, 14),
                p(2.8, 13.4), p(3.2, 5.6), p(5, 3.9)]
    dense = []
    for a, b in zip(path, path[1:]):
        steps = max(1, round(abs(a[1] - b[1]) / 12))
        dense += [tuple(p + (q - p) * k / steps for p, q in zip(a, b)) for k in range(steps)]
    g.loft("SideRails", "NylonBlack", [section(*p) for p in dense + [path[-1]]])
    for x, y in ((29, 121), (36, 118)):  # rear body-mount blocks
        cyl("SideRails", "NylonBlack", (x, y, BASE), (x, y, BASE + 13), 4.3, .8)
        socket_screw('B', (x, y, BASE + 11), (0, 0, 1), 6, 2.5)
    box("SideRails", "NylonBlack", (32.5, 119.5, BASE + 6), (14, 6, 12), 1.5, rot('Z', -22))
    cyl("SideRails", "NylonBlack", (27.4, -105, BASE), (27.4, -105, BASE + 11), 4, .8)
    socket_screw('B', (27.4, -105, BASE + 11), (0, 0, 1), 6)
    for y in (84, 60, 36, 12, -44, -68):  # stiffening webs between floor and wall
        x = 58.6 if y > 0 else 63
        box("SideRails", "NylonBlack", (x - 4.6, y, BASE + 4), (5, 1.4, 6), .4)


def lower_braces():
    """Moulded stiffeners from the centre bulkheads to both gearboxes."""
    for y0, y1, z1 in ((-37, -109, BASE + 5), (6, 119, BASE + 5)):
        for z, w, h in ((BASE + 1.5, 11, 3), (BASE + 5, 4, 7), (BASE + 9, 11, 2.6)):
            beam("Braces", "NylonBlack", [(1, y0, z), (1, y1, z)], w, h, smooth=1, chamfer=.7)
        for k in range(1, 7):
            box("Braces", "NylonBlack", (1, y0 + (y1 - y0) * k / 7, BASE + 5), (10, 1.6, 7), .3)
    beam("Braces", "NylonBlack", [(2, 133, 59), (4, 122, 54), (8, 112, 47), (11, 101, 39), (11.5, 86, 28), (11.5, 64, 24)], 6.5, 8,
         smooth=6)
    for y, z in ((80, 26.5), (67, 24)):
        socket_screw('B', (14.7, y, z), (1, 0, 0), 8)
    socket_screw('B', (2, 130, 63.3), (0, 0, 1), 8)
    for y in (86, 30.5):  # battery stops
        cyl("Braces", "Anodized", (-1, y, 24), (-8.6, y, 24), 2.6, .4)


# ---------------------------------------------------------------- centre drive

SPUR_Y, SPUR_R, PINION_R = -10.0, 21.15, 6.05
MOTOR_X, MOTOR_Z = 26.0, 33.0


def centre_drive():
    bulkhead = symmetric([(0, BASE), (17, BASE), (17, BASE + 5, 2), (13, 26, 3), (15, 49), (0, 49)])
    mount = [(-17, BASE), (47, BASE), (47, 40, 6), (38, 49, 6), (15, 49, 2), (-15, 49, 2), (-13, 26, 3), (-17, BASE + 5, 2)]
    with at(move(0, -33, 0) @ STANDING):
        plate("Bulkheads", "ElectronicsBlack", bulkhead, 5, [circle(0, SHAFT_Z, 7.6, 32)], .5, .5)
    with at(move(0, 0, 0) @ STANDING):
        plate("Bulkheads", "ElectronicsBlack", mount, 4, [circle(0, SHAFT_Z, 7.6, 32), circle(MOTOR_X, MOTOR_Z, 6.8, 32)], .5, .5)
        with at(move(-7, 22, 2.2)):
            g.text("Bulkheads", "LabelWhite", "DSC", 4, .1)
    box("Bulkheads", "ElectronicsBlack", (41, -4, BASE + 4.5), (26, 8, 9), .9)
    for x in (33.5, 49):
        socket_screw('B', (x, -4, BASE + 9), (0, 0, 1), 6, 3.5)
    for y in (-33, 0):
        n = 1 if y else -1
        bearing((0, y - 2.6 * n, SHAFT_Z), (0, y + 1.6 * n, SHAFT_Z), 7.6, 4)
    outer = symmetric([(0, 3), (17, 3), (26.5, -1, 3), (26.5, -14, 4), (18.6, -23, 4), (18.6, -33, 3), (15, -36.5, 2), (0, -36.5)])
    window = symmetric([(0, -3.5), (12, -3.5), (20.5, -6, 2), (20.5, -13, 3), (11.5, -22, 3), (11.5, -30, 2), (0, -30)])
    with at(move(0, 0, 50.2)):
        plate("CentreBrace", "CarbonFibre", outer, 2.5, [window], .3, 1)
        for x, y in ((-11.5, 0), (11.5, 0), (-12, -33), (12, -33)):
            socket_screw('B', (x, y, 1.25), (0, 0, 1), 8)
    with at(frame((0, SPUR_Y + 2, SHAFT_Z), (0, SPUR_Y - 2, SHAFT_Z))):
        lathe("Spur", "NylonBlack", [(6, -.5), (16.5, -.5), (17, 0), (g.gear(78, SPUR_R, SPUR_R - 1.15), 0),
                                     (g.gear(78, SPUR_R, SPUR_R - 1.15), 4), (17, 4), (16.5, 3), (6, 3)], 780)
        for z in (-3.2, 3.2):
            lathe("Slipper", "Aluminium", [(0, z), (14, z), (14.6, z + .5), (14.6, z + 1.9), (13, z + 2.4), (0, z + 2.4)], 48)
        lathe("Slipper", "SteelBlack", [(0, 5.6), (7.5, 5.6), (7.5, 8), (4, 8.4), (0, 8.4)], 32)
        lathe("Slipper", "Gold", [(0, 18.6), (10, 18.6), (10.4, 19), (10.4, 20), (10, 20.4), (0, 20.4)], 48)
        lathe("Slipper", "SteelBlack", [(0, 17), (7.5, 17), (7.5, 18.6), (0, 18.6)], 32)
    tube("Slipper", "SteelBlack", [(5.2 * math.cos(i * math.pi / 12), -16.5 - 9 * i / 96, SHAFT_Z + 5.2 * math.sin(i * math.pi / 12))
                                   for i in range(97)], .95, 8)
    cyl("Slipper", "Steel", (0, 6, SHAFT_Z), (0, -38, SHAFT_Z), 3, .3)
    with at(frame((MOTOR_X, SPUR_Y + 5, MOTOR_Z), (MOTOR_X, SPUR_Y - 6, MOTOR_Z))):
        profile = g.gear(21, PINION_R, PINION_R - 1.2)
        lathe("Pinion", "Steel", [(1.6, 0), (4.8, 0), (4.8, 3), (profile, 3), (profile, 10), (1.6, 10)], 252)
    cyl("Pinion", "Steel", (MOTOR_X, 3, MOTOR_Z), (MOTOR_X, -17, MOTOR_Z), 1.58, .3)
    # Outdrives, dogbones and the blue cups on the diff pinions
    front, rear = Vector((0, -65, SHAFT_Z)), Vector((0, 9.5, SHAFT_Z))
    outdrive((0, -36, SHAFT_Z), (0, -69, SHAFT_Z), 5.6, 7)
    outdrive((0, 3, SHAFT_Z), (0, 15, SHAFT_Z), 5.6, 7)
    for start, end in ((front, front_gear(-41)), (rear, rear_gear(-34))):
        cyl("CentreShafts", "SteelBlack", start, end, 2.1, .3)
        for p in (start, end):
            ball("CentreShafts", "SteelBlack", p, 3.8)
            cyl("CentreShafts", "Steel", p - Vector((0, 0, 5)), p + Vector((0, 0, 5)), 1, .2)


def outdrive(a, b, neck, cup):
    a, b = Vector(a), Vector(b)
    length = (b - a).length
    with at(frame(a, b)):
        lathe("Outdrives", "SteelBlack", [(neck - 1, 0), (neck, .8), (neck, max(2, length - 13)), (cup, max(3, length - 11.5)),
                                          (cup, length), (4.7, length), (4.7, length - 8), (0, length - 8)], 32)


# ---------------------------------------------------------------- gearboxes

# Diff frames: origin on the diff axis, y = towards the car's end, z = normal to the chassis plate.
FRONT_GEAR = move(*FRONT_DIFF) @ rot('X', -KICK_UP) @ rot('Z', 180)
REAR_GEAR = move(*REAR_DIFF)
ALONG_X = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))  # plate x, y -> y, z


def front_gear(y, x=0, z=0):
    return FRONT_GEAR @ Vector((x, y, z))


def rear_gear(y, x=0, z=0):
    return REAR_GEAR @ Vector((x, y, z))


def gearbox(floor):
    """Case shared by both ends: split housing, pinion nose, bearings, outdrives. floor: plate top under the diff axis."""
    black = "NylonBlack"
    case = hull([(0, floor + 20.5, 20.5), (-17, 0, 12), (-20, floor + 3, 3), (18, floor + 3, 3)])
    flange = hull([(0, floor + 21.5, 21.5), (-17, 0, 14), (-23, floor + 3, 3), (21, floor + 3, 3)])
    with at(ALONG_X):
        plate("Gearbox", black, case, 29, [], 2, 0)
        plate("Gearbox", black, flange, 5, [], .8, 0)
    cyl("Gearbox", black, (0, -18, 0), (0, -29, 0), 11.5, 1.2, 32)
    bearing((0, -29.2, 0), (0, -26, 0), 9, 6)
    for x in (-12.5, 12.5):
        for z in (-9, 9):
            cyl("Gearbox", black, (x, -14, z), (x, -27.5, z), 3.7, .6)
            socket_screw('B', (x, -27.5, z), (0, -1, 0), 8)
    ring("PinionCup", "Anodized", (0, -29, 0), (0, -36, 0), 6.6, 3, 32, .5)
    ring("PinionCup", "Anodized", (0, -36.2, 0), (0, -44, 0), 7.1, 4.8, 32, .5)
    for s in (-1, 1):
        cyl("Gearbox", black, (s * 14, 0, 0), (s * 17.5, 0, 0), 13.5, 1, 32)
        bearing((s * 17.6, 0, 0), (s * 15, 0, 0), 9.4, 5.6)
        for k in range(8):  # ribs around the diff bearing
            a = math.radians(22.5 + 45 * k)
            beam("Gearbox", black, [(s * 14.8, 11 * math.cos(a), 11 * math.sin(a)), (s * 14.3, 19 * math.cos(a), 17 * math.sin(a))],
                 2, 3, up=(1, 0, 0), smooth=1, chamfer=.4)
        outdrive((s * 15.5, 0, 0), (s * 24.5, 0, 0), 5.6, 6.8)
        for y, z in ((14, 15), (-10, 18), (19, -9)):
            cyl("Gearbox", black, (s * 9, y, z), (s * 14.8, y, z), 3.6, .5)
            socket_screw('B', (s * 14.8, y, z), (s, 0, 0), 6)


def arm_mount(y, inner, half, height, insert):
    """Blue hinge-pin mount in the current frame. insert: side of the white pill, -1 towards -y."""
    box("ArmMounts", "Anodized", (0, y, height - 3), (2 * inner, 6, 6), 1)
    for s in (-1, 1):
        box("ArmMounts", "Anodized", (s * inner, y, height), (13, 6.4, 11.5), 2.4)
        box("ArmMounts", "NylonWhite", (s * inner, y + insert * 3.3, height), (6.5, .7, 6.5), .3)


def front_end():
    floor = -(FRONT_DIFF - kick(0, 0, PLATE)).dot(KICK_NORMAL)
    with at(FRONT_GEAR):
        gearbox(floor)
        # Upper housing slopes down to the nose
        g.loft("Gearbox", "NylonBlack", [
            [(-w, y, floor + 1), (w, y, floor + 1), (w, y, z - 5), (w - 5, y, z), (5 - w, y, z), (-w, y, z - 5)]
            for y, w, z in ((-8, 13, 23), (2, 14, 22.5), (12, 14.5, 17), (20, 14, 7), (24.5, 13, -3))])
        beam("NoseCover", "PaintBlue", [(0, 1, 24.6), (0, 8, 23.4), (0, 15, 18.6), (0, 20, 11.5), (0, 23.4, 2)], 14, 2.4, smooth=5, chamfer=.8)
        for s in (-1, 1):
            socket_screw('B', (s * 10.5, 14, 14.5), (0, .7, .7), 5)
        # Backing plate with the maker's name, over the front mount
        with at(move(0, 25.4, -6) @ STANDING @ rot('Y', 180)):
            plate("ArmMounts", "Anodized", [(-10, -3, 1), (10, -3, 1), (10, 3, 1), (-10, 3, 1)], 1.6, [], .3, 0)
            with at(move(0, 0, .85)):
                g.text("ArmMounts", "LabelWhite", "ASSOCIATED", 2.9, .1, .2, .05)
    with at(KICK):
        arm_mount(-63.5, 18, 24, 6, -1)
        arm_mount(-11.5, 18, 24, 6, 1)
        for s in (-1, 1):
            cyl("Hardware", "Steel", (s * 18, -9, 6), (s * 18, -66, 6), 1.5)
        # Foam bumper face
        plate_ = [(-21, 1, 3), (21, 1, 3), (21, 13, 3), (-21, 13, 3)]
        with at(move(0, -70.2, 0) @ STANDING):
            plate("Bumper", "NylonBlack", plate_, 5, [], 1.2, 0)
        front_tower()
    roll_bar([kick(15, 61, 19), kick(23, 58, 19.5), kick(36, 40, 24), Vector((49, -133, 44))], 0.9, Vector((49, -132, 29)))
    for s in (-1, 1):
        with at(g.MIRROR if s < 0 else Matrix.Identity(4)):
            ball_stud(FRONT_CAMBER_INNER, KICK_FORWARD, 1, 5.5)


def roll_bar(half, radius, linkFoot):
    """Bar bent around the gearbox on two blue collars, with a drop link to each arm."""
    half = [Vector(p) for p in half]
    mirrored = [Vector((-p.x, p.y, p.z)) for p in reversed(half)]
    tube("AntiRollBar", "SteelBlack", mirrored + half, radius, 10, 5)
    for s in (-1, 1):
        with at(g.MIRROR if s < 0 else Matrix.Identity(4)):
            p, end = half[0], half[-1]
            cyl("AntiRollBar", "Anodized", p - Vector((3, 0, 0)), p + Vector((2.5, 0, 0)), 3.6, .5)
            along = (half[-1] - half[-2]).normalized()
            cyl("AntiRollBar", "Anodized", end - along * 4, end + along * 2.5, 3.3, .5)
            ball("AntiRollBar", "NylonLinks", end + along * 5, 3.8)
            cyl("AntiRollBar", "NylonLinks", end + along * 5, linkFoot, 1.9, .4)
            ball("AntiRollBar", "NylonLinks", linkFoot, 3.6)


def front_tower():
    """In the kick frame, a carbon plate standing perpendicular to the kicked chassis, 43 mm ahead of the kick."""
    half = [(0, 64), (9, 64.5, 5), (22, 70, 4), (29.5, 69, 4), (29.5, 60, 4), (16, 50, 5), (26.6, 40.5, 3), (26.6, 29.5, 3),
            (17, 29.5, 3), (13, 42, 4), (0, 46)]
    with at(move(0, -43, 0) @ STANDING):
        plate("ShockTower", "CarbonFibre", symmetric(half), 4, [], .3, 1)
        bridge = symmetric([(0, 57), (15, 63), (30, 64), (30, 74, 4), (10, 74, 6), (0, 69)])
        with at(move(0, 0, -5.2)):
            plate("TowerCover", "NylonBlack", bridge, 6, [], 1.4, 2)
    profile = [(36, 7, 68.5), (38, 10, 71.5), (46, 11.5, 73.8), (55, 11.5, 73.4), (61, 10.5, 71), (65.5, 7.5, 66)]
    for s in (-1, 1):  # two rounded pads over the shock caps
        sections = []
        for forward, w, z in g.smooth_path(profile, 5):
            arch = [(math.cos(math.pi * k / 14), math.sin(math.pi * k / 14)) for k in range(15)]
            sections.append([(s * (21 + w * c), -forward, z - 6 + 6 * h ** .6) for c, h in arch]
                            + [(s * (21 + (w - 2) * c), -forward, z - 8.5 + 6 * h ** .6) for c, h in reversed(arch)])
        g.loft("TowerCover", "NylonBlack", sections)
        x, up = s * FRONT_SHOCK_TOP.x, 65
        with at(frame((x, -45, up), (x, -51, up))):
            lathe("ShockMounts", "Anodized", [(4, 0), (4, 1), (g.ngon(6, 7), 1.2), (g.ngon(6, 7), 4.8), (3, 5.8)], 36)
        cyl("Hardware", "SteelBlack", (x, -40, up), (x, -60, up), 1.5)
        for z in (32, 45):
            socket_screw('B', (s * 16.5, -45, z), (0, -1, 0), 8)


def front_arm():
    """Left arm, in the kick frame. Lattice moulding with the shock on its front rib."""
    black = "NylonBlack"
    z = lambda x: 6 + 4 * max(0, (x - 20) / 72)
    path = lambda points, w, h: beam("Arm", black, [(x, -f, z(x) + dz) for x, f, dz in points], w, h, smooth=5)
    path([(18, 54, 0), (34, 52.5, -1.2), (48, 50.5, -1.8), (64, 50.5, -1.5), (78, 50.5, -.7), (92, 50, 0)], 5, 9)
    path([(18, 19, 0), (40, 18, 0), (56, 22, 0), (74, 25.5, 0), (92, 21, 0)], 5, 9)
    for a, b, w in (((21, 19), (21, 54), 6), ((34, 19), (48, 51), 3.4), ((48, 20), (34, 51), 3.4), ((58, 23), (58, 50), 4.5),
                    ((60, 48), (76, 27), 3.4), ((60, 25), (76, 48), 3.4), ((80, 25), (80, 50), 4.5), ((90, 22), (90, 49), 5)):
        beam("Arm", black, [(x, -f, z(x) - (1.6 if f > 40 and 30 < x < 66 else .5)) for x, f in (a, b)], w, 6.5, smooth=1)
    for x in (58, 63):  # shock holes A and B
        cyl("Arm", black, (x, -47, 6), (x, -53.6, 6), 4.4, .8)
    x, f, up = 58, 57, 6
    cyl("Hardware", "SteelBlack", (x, -47, up), (x, -61.5, up), 1.5)
    socket_screw('S', (x, -60.5, up), (0, -1, 0), 4)
    box("Arm", black, (58, -50.5, 6), (9, 6, 7), 1.5)
    cyl("Arm", black, (18, -14.8, 6), (18, -60, 6), 4.4, .7)
    for f0, f1 in ((17, 24), (45.5, 53)):
        cyl("Arm", black, (92, -f0, 10), (92, -f1, 10), 4.4, .8)
    cyl("Hardware", "Steel", (92, -16, 10), (92, -54.5, 10), 1.5)
    socket_screw('B', (92, -53, 10), (0, -1, 0), 4)


def kingpin():
    axis = rot('X', -CASTER).to_3x3() @ Vector((0, 0, 1))
    center = Vector((KINGPIN_X, FRONT_Y, FRONT_TIRE_R))
    return center + axis * KINGPIN_HALF, center - axis * KINGPIN_HALF


def caster_block():
    """Ring around the driveshaft: hinge barrel at the bottom, kingpin bosses inside the steering block."""
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    center = (top + bottom) / 2
    black = "ElectronicsBlack"
    cyl("CasterBlock", black, FRONT_PIN + KICK_FORWARD * 10, FRONT_PIN - KICK_FORWARD * 10.5, 5, .8)
    inboard = Vector((-1, 0, 0))
    ahead = axis.cross(inboard)
    outline = [(math.cos(a), math.sin(a)) for a in (2 * math.pi * k / 16 for k in range(17))]
    beam("CasterBlock", black, [center + inboard * 6.5 + ahead * 12.5 * c + axis * 14.5 * s for c, s in outline], 7.5, 5, up=(1, 0, 0),
         smooth=2, chamfer=1)
    beam("CasterBlock", black, [FRONT_PIN + Vector((0, 0, 3)), center + inboard * 6.5 - axis * 14], 14, 8, up=(0, 1, 0), smooth=1)
    for p, d in ((top, axis), (bottom, -axis)):
        cyl("CasterBlock", black, p - d * 6, p, 5, .7)
        beam("CasterBlock", black, [p - d * 3 + inboard * 8, p - d * 3], 8, 5.4, up=axis, smooth=1)
        ring("CasterBlock", "Anodized", p, p + d * 1.6, 4.4, 1.6, 28)
    # Camber-link seat on top
    seat = FRONT_CAMBER_OUTER - axis * 7.5
    beam("CasterBlock", black, [center + inboard * 6.5 + axis * 10, seat - axis * 3.5], 11, 6, up=ahead, smooth=1, chamfer=1.2)
    cyl("CasterBlock", black, seat - axis * 5, seat, 4.8, .8)
    ball_stud(FRONT_CAMBER_OUTER, -axis, 1, 5)


def steering_block():
    axle = FRONT_AXLE
    top, bottom = kingpin()
    axis = (top - bottom).normalized()
    black = "NylonBlack"
    out = Vector((1, 0, 0))
    # C-shaped upright: ears over the kingpin, spine outboard of it
    beam("SteeringBlock", black, [top + axis * 4.4 - out * 3, top + axis * 4.4 + out * 5, top - axis * 3 + out * 8.4, axle * 1 + Vector(
        (KINGPIN_X + 8.4 - axle.x, 0, 0)), bottom + axis * 3 + out * 8.4, bottom - axis * 4.4 + out * 5, bottom - axis * 4.4 - out * 3],
         13, 5.4, up=(1, 0, .001), smooth=1, chamfer=1.3)
    for p, d in ((top, axis), (bottom, -axis)):
        cyl("SteeringBlock", black, p + d * 1.8, p + d * 7, 6.4, 1)
        socket_screw('B', p + d * 7, d, 9)
    y, z = axle.y, axle.z
    cyl("SteeringBlock", black, (KINGPIN_X + 4.5, y, z), (KINGPIN_X + 12, y, z), 10, 1.4, 32)
    bearing((KINGPIN_X + 12.1, y, z), (KINGPIN_X + 8.5, y, z), 7.5, 4)
    # Steering arm with its carbon plate
    beam("SteeringBlock", black, [(105, y + 4, 38), (105, y + 13, 38.5), (103.5, -123, 38.5)], 9, 7, smooth=2, chamfer=1.2)
    with at(move(0, 0, 43.2)):
        plate("SteeringPlate", "CarbonFibre", hull([(104, -124, 4.2), (103, -130, 4.2), (91, -122.5, 4.2)]), 2.5, [], .25, 0)
        for x, dy in ((104, -124), (103, -130)):
            socket_screw('B', (x, dy, 1.25), (0, 0, 1), 7)
    ball_stud(STEER_OUTER, (0, 0, -1), .4, 1.2)
    lock_nut((91, -122.5, 42), (0, 0, -1), 5.5, 3.6)
    # CVA: 78.5 mm bone, stub axle, 5 mm clamping hex
    joint, hub = front_gear(0, -FRONT_JOINT), Vector((KINGPIN_X + .5, y, z))
    cyl("DriveShaft", "SteelBlack", joint, hub, 2.1, .3)
    ball("DriveShaft", "SteelBlack", joint, 4.1)
    cyl("DriveShaft", "Steel", joint - Vector((0, 0, 6)), joint + Vector((0, 0, 6)), 1, .2)
    cyl("DriveShaft", "SteelBlack", hub - out * 5.5, hub + out * 4, 5.8, .8)
    cyl("Axle", "SteelBlack", (KINGPIN_X + 3, y, z), (128, y, z), 2.45, .4)
    ring("Axle", "Anodized", (111.2, y, z), (112.5, y, z), 5, 2.5, 24)
    with at(frame((112.5, y, z), (117.5, y, z))):
        lathe("Axle", "Anodized", [(g.ngon(6, 11), 0), (g.ngon(6, 12), .5), (g.ngon(6, 12), 4.5), (g.ngon(6, 11), 5)], 36)
    cyl("Axle", "SteelBlack", (115, y, z + 5.4), (115, y, z + 6.1), 1.4, .2)


# ---------------------------------------------------------------- steering

def bellcrank(s):
    """s: 1 left, -1 right. The right one also takes the servo link."""
    post = Vector((s * CRANK_POST.x, CRANK_POST.y, 0))
    end = Vector((s * STEER_INNER.x, STEER_INNER.y, 0))
    cyl("Arm", "NylonBlack", post + Vector((0, 0, 24)), post + Vector((0, 0, 39)), 6.2, .8, 32)
    bearing(post + Vector((0, 0, 39.2)), post + Vector((0, 0, 36)), 5, 2.2)
    beam("Arm", "NylonBlack", [post + Vector((0, 0, 33)), end + Vector((0, 2.5, 33))], 9.5, 6.5, smooth=1, chamfer=1.2)
    beam("Arm", "NylonBlack", [post.lerp(end, .3) + Vector((0, 0, 36.6)), post.lerp(end, .72) + Vector((0, 0, 36.6))], 4, 1, smooth=1,
         chamfer=.3)
    cyl("Arm", "NylonBlack", end + Vector((0, 0, 28.5)), end + Vector((0, 0, 36.4)), 4.7, .7)
    ball_stud((end.x, end.y, STEER_INNER.z), (0, 0, -1), 2, 4)
    if s < 0:
        cyl("Arm", "NylonBlack", (SERVO_BALL.x, SERVO_BALL.y, 30), (SERVO_BALL.x, SERVO_BALL.y, 36.6), 4.4, .7)
        ball_stud(SERVO_BALL, (0, 0, -1), .6, 4)


HORN_BALL = Vector((-43, -98, 39.8))
SERVO_BALL = Vector((-25.6, -104.5, 40.6))


def steering():
    with group("Steering"):
        for s in (-1, 1):
            x, y = s * CRANK_POST.x, CRANK_POST.y
            cyl("Posts", "SteelBlack", (x, y, BASE), (x, y, 24), 3.6, .5)
            cyl("Posts", "SteelBlack", (x, y, 24), (x, y, 45), 2.2, .3)
            beam("UpperBrace", "NylonBlack", [(x, y, 42.3, 11, 4.6), (s * 14, -96, 42.8, 10, 4.8), (s * 5, -106, 43.8, 11, 5.2),
                                              (s * 2, -118, 46, 10, 5.6)], smooth=5, chamfer=1.1)
            cyl("UpperBrace", "NylonBlack", (x, y, 39.4), (x, y, 45), 6, 1.1, 32)
            socket_screw('B', (x, y, 45), (0, 0, 1), 8)
            beam("UpperBrace", "NylonBlack", [(0, -117, 46), (s * 12.6, -121, 46)], 7, 5, smooth=1)
            cyl("UpperBrace", "NylonBlack", (s * 12.6, -120, 38), (s * 12.6, -120, 48.6), 4, .7)
            socket_screw('B', (s * 12.6, -120, 48.6), (0, 0, 1), 8)
        cyl("UpperBrace", "NylonBlack", (0, -118, 40), (0, -118, 49), 5, .9)
        socket_screw('B', (0, -118, 49), (0, 0, 1), 8)
        # Steering rack, a black strap under the pinion cup
        beam("Rack", "ElectronicsBlack", [(-28.3, -115.5, 26.8), (-17, -113, 24.5), (-9, -110, 21.8), (9, -110, 21.8), (17, -113, 24.5),
                                          (28.3, -115.5, 26.8)], 8.5, 2.6, smooth=4, chamfer=.5)
        # Servo horn and link
        socket_screw('B', (-44, -83.5, 27), (0, -1, 0), 6)
        cyl("ServoHorn", "Anodized", (-44, -75.5, 27), (-44, -79, 27), 5.2, .5)
        with at(move(-44, -81.3, 0) @ STANDING):
            plate("ServoHorn", "NylonBlack", hull([(0, 27, 5.4), (0, 39.8, 3.8)]), 5, [], .9, 0)
        ring("ServoHorn", "Anodized", (-43.8, -84, 39.8), (-43.8, -87.5, 39.8), 4.2, 1.6, 24)
        ball_stud(HORN_BALL, (0, 1, 0), 0.5, 8)
        axis = (SERVO_BALL - HORN_BALL).normalized()
        ring("ServoLink", "NylonLinks", HORN_BALL - Vector((0, 2.6, 0)), HORN_BALL + Vector((0, 2.6, 0)), 4.5, 2.3, 28, .7)
        ring("ServoLink", "NylonLinks", SERVO_BALL - Vector((0, 0, 2.6)), SERVO_BALL + Vector((0, 0, 2.6)), 4.5, 2.3, 28, .7)
        cyl("ServoLink", "NylonLinks", HORN_BALL + axis * 3.4, SERVO_BALL - axis * 3.4, 3, .5)


# ---------------------------------------------------------------- rear end

def rear_end():
    floor = BASE - REAR_DIFF.z
    with at(REAR_GEAR):
        gearbox(floor)
        box("Gearbox", "NylonBlack", (0, 6.3, 29), (27, 13, 34), 2)  # upright for tower and wing mount
        box("Gearbox", "NylonBlack", (0, 4, 24), (24, 18, 14), 2)
        for s in (-1, 1):
            beam("Gearbox", "NylonBlack", [(s * 10, 13.4, 14), (s * 10, 13.4, 42)], 4, 2.4, up=(0, 1, 0), smooth=1)
        with at(move(0, 24.4, 3) @ STANDING @ rot('Y', 180)):
            with at(move(0, 0, -2)):
                plate("Gearbox", "NylonBlack", [(-12, -6, 2), (12, -6, 2), (12, 5, 2), (-12, 5, 2)], 4.4, [], .8, 0)
            plate("ArmMounts", "Anodized", [(-10, -3, 1), (10, -3, 1), (10, 3, 1), (-10, 3, 1)], 1.6, [], .3, 0)
            with at(move(0, 0, .85)):
                g.text("ArmMounts", "LabelWhite", "ASSOCIATED", 2.9, .1, .2, .05)
    socket_screw('B', (0, 159, 72), (0, 1, 0), 8, 4)
    for s in (-1, 1):
        beam("WingBrace", "NylonBlack", [(0, 158, 71, 9, 4), (s * 6, 158.5, 75, 6, 4), (s * 12, 161, 81, 6, 4)], up=(0, 1, 0), smooth=4)
        beam("Gearbox", "NylonBlack", [(s * 15, 145, 62), (s * 21, 145, 51)], 4, 7, up=(0, 1, 0), smooth=1)
    arm_mount(124.6, 17.5, 23, REAR_PIN_INNER.z, -1)
    arm_mount(165.2, 17.5, 23, REAR_PIN_INNER.z, 1)
    plate_ = [(-15, 14.5, 2), (15, 14.5, 2), (15, 22, 2), (-15, 22, 2)]
    with at(move(0, 170.4, 0) @ STANDING):
        plate("Bumper", "NylonBlack", plate_, 4.5, [], 1, 0)
    for s in (-1, 1):
        cyl("Hardware", "Steel", (s * 17.5, 122, REAR_PIN_INNER.z), (s * 17.5, 168, REAR_PIN_INNER.z), 1.5)
        with at(g.MIRROR if s < 0 else Matrix.Identity(4)):
            ball_stud(REAR_CAMBER_INNER, (0, -1, 0), 2, 5)
    roll_bar([(18, 170, 26.5), (25, 168.5, 26.5), (38, 162, 28), (50, 154, 31)], 1.0, REAR_ARM @ Vector((54, 151, 21)))


def rear_tower():
    z = REAR_SHOCK_TOP.z + 7
    half = [(0, z - 9), (12, z - 9, 6), (30, z - 1, 6), (43, z, 5), (44, z - 11, 5), (36, z - 17, 6), (22, z - 27, 7), (18.5, z - 35, 4), (27, z - 41, 3),
            (27.5, z - 49.5, 3), (16, z - 49.5, 3), (13, z - 40, 3), (0, z - 38)]
    slot = [(-6, z - 14, 2.5), (6, z - 14, 2.5), (6, z - 20, 2.5), (-6, z - 20, 2.5)]
    cap = symmetric([(0, z - 7), (12, z - 7, 6), (30, z + 1, 6), (46, z + 2, 5), (46.5, z - 6, 4), (40, z - 7, 3), (30, z - 6, 4), (12, z - 14, 4),
                     (0, z - 14)])
    holes = [circle(s * x, z - dz, 1.7, 14) for s in (-1, 1) for x, dz in ((20, 14), (25, 19.5), (31, 6), (39, 5.5), (22.7, 40), (19, 44.5))]
    with group("RearTower"):
        with at(move(0, REAR_TOWER_Y, 0) @ STANDING):
            plate("ShockTower", "CarbonFibre", symmetric(half), 4, [slot] + holes, .3, 1)
        with at(move(0, REAR_TOWER_Y + 4.1, 0) @ STANDING):
            plate("TowerCover", "NylonBlack", cap, 4.2, [], 1, 1)
        for s in (-1, 1):
            for x, dz in ((12.3, 17.5), (9.5, 27), (9.5, 36)):
                socket_screw('B', (s * x, REAR_TOWER_Y - 2, z - dz), (0, -1, 0), 9)
            x, y, top = s * REAR_SHOCK_TOP.x, REAR_SHOCK_TOP.y, REAR_SHOCK_TOP.z
            with at(frame((x, REAR_TOWER_Y - 2, top), (x, y + 3, top))):
                lathe("ShockMounts", "Anodized", [(4, 0), (4, 1), (g.ngon(6, 7.5), 1.2), (g.ngon(6, 7.5), 4.6), (3, 6)], 36)
            cyl("Hardware", "SteelBlack", (x, REAR_TOWER_Y + 3, top), (x, y - 8, top), 1.5)
            lock_nut((x, y - 4.2, top), (0, -1, 0), 5.5, 4.2, flange=3.8)


REAR_ARM = (move(*REAR_PIN_INNER) @ rot('Y', math.degrees(math.atan2(6.5, 75.5) - math.atan2(REAR_PIN.z - REAR_PIN_INNER.z, 75.5)))
            @ move(-17.5, -144.25, -21.5))  # from the pins the arm is drawn on to the car's


def rear_arm():
    """Left arm, drawn with its pins at z = 21.5 and 28: the shock hangs on its front rail."""
    black = "NylonBlack"
    beam("Arm", black, [(17.5, 130, 21.5), (34, 131, 19), (54, 135, 18.5), (74, 135, 22), (93, 129.5, 28)], 6, 9)
    beam("Arm", black, [(17.5, 159, 21.5), (35, 156.5, 19), (55, 157, 18.5), (75, 160, 22), (93, 159, 28)], 6, 9)
    for a, b, w, h in (((20, 130, 21.5), (20, 159, 21.5), 7, 8), ((28, 131, 19.5), (50, 156, 18.5), 4, 6), ((50, 132, 18.5), (28, 156, 19.5), 4, 6),
                       ((58, 133, 18.7), (58, 157, 18.7), 5, 7), ((60, 156, 19), (78, 134, 23), 4, 6), ((90, 130, 28), (90, 158, 28), 5, 7)):
        beam("Arm", black, [a, b], w, h, smooth=1)
    beam("Arm", black, [(56, 134.5, 19), (69.5, 133, 21), (82, 133.5, 24)], 5, 9, smooth=5)
    cyl("Arm", black, (17.5, 128, 21.5), (17.5, 161.8, 21.5), 4.6, .8)
    for y0, y1 in ((126.8, 134.8), (153.6, 161.6)):
        cyl("Arm", black, (93, y0, 28), (93, y1, 28), 4.6, .8)
    cyl("Hardware", "Steel", (93, 125, 28), (93, 163, 28), 1.5)
    socket_screw('B', (93, 126.8, 28), (0, -1, 0), 4)
    x, y, z = REAR_ARM.inverted() @ REAR_SHOCK_BOTTOM
    with at(frame((x, y + 8.6, z), (x, y + 3.6, z))):
        lathe("ShockMounts", "Anodized", [(g.ngon(6, 7), 0), (g.ngon(6, 7), 3.4), (3, 5)], 36)
    cyl("Hardware", "SteelBlack", (x, y + 9, z), (x, y - 5, z), 1.5)
    lock_nut((x, y - 4.2, z), (0, -1, 0), 5.5, 4, flange=3.8)


# ---------------------------------------------------------------- electronics

def electronics():
    with group("Electronics"):
        servo()
        speed_control()
        # Receiver standing on edge, with its pins facing up
        box("Receiver", "ElectronicsBlack", (-39.5, -29.5, BASE + 13), (7, 25, 25), 1)
        box("Receiver", "ElectronicsBlack", (-31, -29.5, BASE + 8), (10, 25, 15), .8)
        for i in range(3):
            for j in range(4):
                cyl("Receiver", "Gold", (-34 + i * 3, -38 + j * 5, BASE + 15), (-34 + i * 3, -38 + j * 5, BASE + 17.2), .5, .1, 8)
        with at(frame((MOTOR_X, 2.4, MOTOR_Z), (MOTOR_X, 54, MOTOR_Z), (0, 0, 1))):
            motor()
        with at(move(30, 80, BASE + 16.5) @ STANDING):
            fan()
        for x in (15.8, 44.2):  # finned aluminium shroud
            for k in range(4):
                box("Fan", "Aluminium", (x, 80, BASE + 22 + k * 2.4), (1, 10.2, 1), .2)
        beam("FanMount", "NylonBlack", [(13, 70, BASE + 8), (17, 71.8, BASE + 6), (30, 72.2, BASE + 3.5), (45, 72.2, BASE + 3.5)], 5, 7, smooth=4)
        with at(move(-33, 53.8, BASE + .6) @ rot('Z', 90)):
            battery()
        battery_holders()
        wires()


def servo():
    x, z = -32, 25.2
    box("Servo", "ElectronicsBlack", (x, -62, z), (42, 21, 21.4), 1)
    for k in range(3):
        box("Servo", "Aluminium", (x - 6 * (k == 9), -57 - 3.6 * k, z), (42.3, 1.5, 20.4), .3)
        box("Servo", "Aluminium", (x + 8, -57 - 3.6 * k, z + 10.75), (21, 1.4, .3), .1)
    box("Servo", "ElectronicsBlack", (x, -71.5, z), (41, 4, 21.8), 1)
    for s in (-1, 1):
        box("Servo", "ElectronicsBlack", (x + s * 24, -73, z), (8, 2.8, 18), .6)
        box("ServoMounts", "NylonBlack", (x + s * 23.5, -77.5, z - 2), (7.5, 5, 20), 1)
        socket_screw('B', (x + s * 23.5, -80.5, z + 3), (0, -1, 0), 6)
    box("ServoMounts", "ElectronicsBlack", (x + .5, -74.8, z + 9.5), (55, 4.4, 5), 1)
    with at(move(x - 12, -59.5, z + 10.85) @ rot('Z', 180)):
        g.text("Servo", "LabelWhite", "R", 10, .12, .2, .5)
    with at(move(x + 3, -70, z + 10.95) @ rot('Z', 180)):
        g.text("Servo", "LabelWhite", "REEDY", 6, .12, .25, .3)
    cyl("Servo", "Aluminium", (-44, -73, 27), (-44, -76, 27), 7, .8)


def speed_control():
    x, y = 31, -60
    box("ESC", "ElectronicsBlack", (x, y, BASE + 6.5), (32, 32, 12), 1)
    box("ESC", "ElectronicsBlack", (x + 19.5, y, BASE + 5), (9, 31, 9), .8)
    box("ESC", "Aluminium", (x + 19.7, y, BASE + 9.2), (9, 31.2, .8), .2)
    box("ESC", "ElectronicsBlack", (x, y, BASE + 14), (24, 24, 5), .8)
    for k in range(5):  # cooling fins on all four sides, bright-cut edges
        d = -11 + 5.5 * k
        for turn in range(4):
            with at(move(x, y, BASE + 14.5) @ rot('Z', 90 * turn)):
                box("ESC", "ElectronicsBlack", (13.6, d, 0), (5.2, 2.8, 5.4), .4)
                box("ESC", "Aluminium", (15.9, d, 1), (.7, 2.9, 3.6), .1)
    with at(move(x, y, BASE + 17)):
        plate("ESC", "ElectronicsBlack", circle(0, 0, 10.5, 8), 1.4, [], .3, 0)
        box("ESC", "Aluminium", (0, 0, .8), (10.4, 10.4, .4), .1)
        box("ESC", "ElectronicsBlack", (0, 0, .9), (9.6, 9.6, .4), .1)
        with at(move(0, 0, 1.15) @ rot('Z', 180)):
            g.text("ESC", "Aluminium", "R", 8, .12, .2, .4)
    for sx in (-1, 1):
        for sy in (-1, 1):
            socket_screw('B', (x + sx * 13.5, y + sy * 13.5, BASE + 17), (0, 0, 1), 4, 2.5)
    for i in range(5):
        cyl("ESC", "ElectronicsBlack", (x - 10.5 + i * 5.3, -41, BASE + 7), (x - 10.5 + i * 5.3, -41, BASE + 14), 2.7, .4)
        cyl("ESC", "Aluminium", (x - 10.5 + i * 5.3, -41, BASE + 13.6), (x - 10.5 + i * 5.3, -41, BASE + 14.4), 1.9, .2)


def battery_holders():
    x, black = -33, "NylonBlack"
    box("BatteryHolder", black, (x, 3, BASE + 7), (45, 4.6, 13), 1.2)
    for s in (-1, 1):
        cyl("BatteryHolder", black, (x + s * 19, 3, BASE), (x + s * 19, 3, BASE + 13.5), 4, .8)
    with at(move(x, 6.5, 38.4)):
        plate("BatteryHolder", black, hull([(0, -5, 4.5), (-4, 6, 3), (4, 6, 3)]), 4, [], 1, 0)
    cyl("BatteryHolder", black, (x, 0.5, BASE), (x, .5, 40.5), 3.8, .6)
    socket_screw('B', (x, .5, 40.8), (0, 0, 1), 6)
    for s in (-1, 1):
        cyl("BatteryHolder", black, (x + s * 4.6, 117, BASE), (x + s * 4.6, 117, 38), 3.4, .5)
        socket_screw('B', (x + s * 4.6, 117, 40.4), (0, 0, 1), 6, 2.5)
        beam("BatteryHolder", black, [(x + s * 4.6, 117, 38), (x + s * 2.5, 107, 38.4), (x + s * 5, 96, 38.4)], 5.5, 4.6, smooth=4)
    cyl("BatteryHolder", black, (x, 106.5, BASE), (x, 106.5, 40.6), 4.6, .8)
    socket_screw('B', (x, 106.5, 40.6), (0, 0, 1), 6)


def wires():
    tube("Wires", "ElectronicsBlack", [(-52, -52, BASE + 16), (-55, -47, BASE + 20), (-48, -45.5, BASE + 22), (-30, -47, BASE + 22), (-14, -48, BASE + 21),
                                       (-12, -45, BASE + 21), (-20, -43.5, BASE + 21), (-34, -42, BASE + 18)], 1.3, 8, 6)
    for i in range(3):  # motor phases, from the speed control along the tray to the solder tabs
        x = 31 + 5.3 * i
        tube("Wires", "ElectronicsBlack", [(x, -41, BASE + 13), (x + 2, -33, BASE + 17), (47 + i * .8, -20, BASE + 14 + i * 3), (50 + i * .6, 5, BASE + 13 + i * 3.4),
                                           (50 + i * .4, 30, BASE + 17 + i * 3), (44 - i * 3, 40 + i * 4, BASE + 32 + i * 2),
                                           (19 + 2, 39 + i * 4.5, BASE + 38.5)], 1.7, 10, 6)


# ---------------------------------------------------------------- wheels

def front_wheel():
    hw, axle = FRONT_TIRE_W / 2, FRONT_AXLE
    with at(frame(axle, axle + wheel_axis(FRONT_CAMBER))):
        tire("FrontTread", FRONT_TIRE_R, hw, 13, 64, 2.0, 1.7)
        wheel(hw, 6, 9.5)
        lock_nut((0, 0, 8.7), (0, 0, 1), 7, 5.2, "SteelBlack", 5)


def rear_wheel():
    hw, axle = REAR_TIRE_W / 2, REAR_AXLE
    with at(frame(axle, axle + wheel_axis(REAR_CAMBER))):
        tire("RearTread", REAR_TIRE_R, hw, 23, 100, 1.25, 1.3)
        wheel(hw, 2, 12.5)
        lock_nut((0, 0, 11.7), (0, 0, 1), 7, 5.2, "SteelBlack", 5)


# ---------------------------------------------------------------- assembly

def pivots():
    p = {"Steering": (0, -100, 40), "RearWing": (0, REAR_TOWER_Y + 8, 85), "RearTower": (0, REAR_TOWER_Y, 75), "Drivetrain": (0, 0, SHAFT_Z),
         "FrontEnd": tuple(FRONT_DIFF), "RearEnd": tuple(REAR_DIFF)}
    left = {"FrontWheel": FRONT_AXLE, "RearWheel": REAR_AXLE, "FrontArm": kick(18, 35, 6), "RearArm": REAR_PIN_INNER,
            "FrontHub": FRONT_PIN, "FrontKnuckle": (KINGPIN_X, FRONT_Y, FRONT_TIRE_R), "RearHub": REAR_PIN,
            "FrontShock": FRONT_SHOCK_TOP, "RearShock": REAR_SHOCK_TOP, "FrontCamberLink": FRONT_CAMBER_INNER,
            "SteeringLink": STEER_INNER, "RearCamberLink": REAR_CAMBER_INNER, "Bellcrank": (CRANK_POST.x, CRANK_POST.y, 33)}
    for name, (x, y, z) in left.items():
        p[name + "_L"], p[name + "_R"] = (x, y, z), (-x, y, z)
    return p


def build():
    with group("Chassis"):
        chassis()
    with group("Drivetrain"):
        centre_drive()
    with group("FrontEnd"):
        front_end()
    with group("RearEnd"):
        rear_end()
    rear_tower()
    steering()
    electronics()
    with group("RearWing"), at(WING):
        b7.wing_mount()
        b7.rear_wing()
    for suffix, s in (("L", 1), ("R", -1)):
        with group(f"Bellcrank_{suffix}"):
            bellcrank(s)
    toHub = HUB.inverted()
    for suffix, m in sides():
        with at(m):
            with group(f"FrontArm_{suffix}"), at(KICK):
                front_arm()
            with group(f"FrontHub_{suffix}"):
                caster_block()
            with group(f"FrontKnuckle_{suffix}"):
                steering_block()
            with group(f"FrontShock_{suffix}"):
                shock(FRONT_SHOCK_TOP, FRONT_SHOCK_BOTTOM, 23, False, 5)
            with group(f"FrontCamberLink_{suffix}"):
                turnbuckle(FRONT_CAMBER_INNER, FRONT_CAMBER_OUTER, 25.2)
            with group(f"SteeringLink_{suffix}"):
                turnbuckle(STEER_INNER, STEER_OUTER, 21.2)
            with group(f"RearArm_{suffix}"), at(REAR_ARM):
                rear_arm()
            with group(f"RearHub_{suffix}"), at(HUB):
                b7.rear_hub(toHub @ REAR_AXLE, toHub @ REAR_CAMBER_OUTER, toHub @ rear_gear(0, REAR_JOINT), 7)
            with group(f"RearShock_{suffix}"):
                shock(REAR_SHOCK_TOP, REAR_SHOCK_BOTTOM, 27.5, False, 6)
            with group(f"RearCamberLink_{suffix}"):
                turnbuckle(REAR_CAMBER_INNER, REAR_CAMBER_OUTER, 25.4)
            with group(f"FrontWheel_{suffix}"):
                front_wheel()
            with group(f"RearWheel_{suffix}"):
                rear_wheel()


def hardpoints():
    """Left side, millimetres, for SeeD."""
    kingpinTop, kingpinBottom = kingpin()
    return {
        "frontLowerInner": kick(18, 35, 6), "frontLowerAxis": KICK_FORWARD, "frontLowerOuter": FRONT_PIN,
        "frontUpperInner": FRONT_CAMBER_INNER, "frontUpperOuter": FRONT_CAMBER_OUTER,
        "frontKingpinTop": kingpinTop, "frontKingpinBottom": kingpinBottom,
        "frontTieInner": STEER_INNER, "frontTieOuter": STEER_OUTER,
        "frontBellcrankPivot": Vector((CRANK_POST.x, CRANK_POST.y, STEER_INNER.z)), "frontBellcrankAxis": Vector((0, 0, 1)),
        "frontWheelCenter": FRONT_AXLE, "frontAxle": wheel_axis(FRONT_CAMBER),
        "frontShockTop": FRONT_SHOCK_TOP, "frontShockBottom": FRONT_SHOCK_BOTTOM,
        "rearLowerInner": REAR_PIN_INNER, "rearLowerAxis": Vector((0, 1, 0)), "rearLowerOuter": REAR_PIN,
        "rearUpperInner": REAR_CAMBER_INNER, "rearUpperOuter": REAR_CAMBER_OUTER,
        "rearWheelCenter": REAR_AXLE, "rearAxle": wheel_axis(REAR_CAMBER),
        "rearShockTop": REAR_SHOCK_TOP, "rearShockBottom": REAR_SHOCK_BOTTOM,
        "driveshaftInner": rear_gear(0, REAR_JOINT),
    }
