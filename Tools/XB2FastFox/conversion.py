"""Willspeed's XB2 WS Fast Fox: the XB2C'26 of ..\\XB2-26 on a carbon chassis with cantilever suspension.

Frame and units are the donor's: X = car's left, -Y = front, Z = up, ground at Z = 0, millimetres. Positions come from
the kit's plan photo, scaled on the 287 mm wheelbase; the pushrods stand on the arms' own shock mounts.
"""
from mathutils import Vector

import car
import fastfox
from car import FRONT_TIRE_R, FRONT_TIRE_W, KICK, REAR_TIRE_R, REAR_TIRE_W  # noqa: F401, read by model.py
from fastfox import Corner
from geometry import at, box, cyl, group, move, plate, symmetric
from hardware import ball_stud, sides, socket_screw, turnbuckle

NAME = "XB2-FastFox"
WEIGHTS = car.WEIGHTS
FINISHES = {**car.FINISHES, **fastfox.FINISHES, "ShockBody": {"color": "c9cacb"}, "LexanClear": {}}
SHOCK_INVERTED = {"FrontShock": False, "RearShock": False}  # caps on the rails
PLATE = 2.0
BASE = car.BASE  # top of the chassis plate, where the donor's parts stand
RIDE_HEIGHT = BASE - PLATE

FRONT = Corner("front", fastfox.FRONT, (47.5, -101.3, BASE + 12.6), car.FRONT_SHOCK_BOTTOM, (54, -40.6, BASE + 7.4), car.FRONT_SHOCK)
REAR = Corner("rear", fastfox.REAR, (62, 93.9, BASE + 18.3), car.REAR_SHOCK_BOTTOM, (66, 28, BASE + 4.5), car.REAR_SHOCK)

CHASSIS_HALF = [(0, 128), (20, 128, 3), (39, 108, 6), (54, 62, 6), (56, 20, 6), (56, -31, 2), (45, -33.5, 2), (42, -68, 8),
                (33, -92, 5), (19, -106, 5), (16, car.KICK_Y - .1), (0, car.KICK_Y - .1)]
RAIL = [(-96, 36, 31.5, 11.5, 12, 6), (-81, 39.5, 30, 13, 17, 4.3), (-65, 42.5, 31.5, 13, 17.5, 1.5), (-56, 44, 33.5, 13, 17.5, 0),
        (-36, 46, 37, 13, 17, 0), (-33, 57, 48.6, 8, 12, 0), (0, 58, 48.6, 8, 11, 0), (30, 58, 48.6, 8, 11, 0),
        (58, 55, 47, 8, 13, 0), (78, 51, 43.5, 9, 14, 0), (90, 48, 43, 13, 13.5, 1)]


def pocket(x0, x1, y0, y1, r):
    return [(x0, y0, r), (x1, y0, r), (x1, y1, r), (x0, y1, r)]


def chassis():
    pockets = [pocket(x - 5, x + 5, -17, 50, 4.9) for x in (-34, -18, 18, 34)]
    pockets += [pocket(-6, 6, -20, 50, 4.9), pocket(-33, 33, -73, -24, 2), pocket(-32, 32, 62, 86, 3)]
    with group("Chassis"):
        with at(move(0, 0, RIDE_HEIGHT + .5)):
            plate("Plate", "CarbonFibre", symmetric(CHASSIS_HALF), 1, [], .15, 1)
        with at(move(0, 0, BASE - .5)):
            plate("Plate", "CarbonFibre", symmetric(CHASSIS_HALF), 1, pockets, .15, 1)
        with at(KICK @ move(0, 0, 1.25)):
            plate("KickUp", "Aluminium", symmetric([(0, 1), (16, 1), (16, -60, 3), (0, -60)]), 2.5, [], .3, 2)
        for x, y in ((50, 66), (52.5, 30), (52.5, -16), (40, -58), (30, -88), (14, 122), (10, 98), (26, -76)):
            for s in (-1, 1):
                socket_screw('F', (s * x, y, RIDE_HEIGHT), (0, 0, -1), 4)
        for _, m in sides():
            with at(m):
                fastfox.rails((FRONT, REAR), RAIL, BASE)
                cyl("Rails", "Aluminium", (32, -90, BASE), (32, -90, 41), 5)
                box("RailStraps", "NylonBlack", (58.2, -4, BASE + 4.5), (.8, 42, 7), .2)
                with at(move(39.5, 78, BASE + 1)):  # steel ballast under the motor
                    plate("WeightPlate", "Aluminium", pocket(-4, 4, -20, 20, 2), 2, [], .3, 0)
                car.upper_deck()
        fastfox.battery_hold_down(6.5, 56, BASE + 11, BASE + 26)
        car.rear_brace()
        car.front_end()


def build():
    chassis()
    car.servo()
    car.electronics()
    car.gearbox()
    with group("RearWing"):
        car.rear_wing()
    up = KICK.to_3x3() @ Vector((0, 0, 1))
    with group("Chassis"):
        car.front_roll_bar()
        for _, m in sides():
            with at(m):
                ball_stud(car.FRONT_CAMBER_INNER, -up, 1, 4)
    parts = {
        "FrontHub": car.front_hub_carrier, "FrontKnuckle": car.steering_block, "RearArm": car.rear_arm, "RearHub": car.rear_hub,
        "FrontWheel": car.front_wheel, "RearWheel": car.rear_wheel,
        "FrontCamberLink": lambda: turnbuckle(car.FRONT_CAMBER_INNER, car.FRONT_CAMBER_OUTER, 26.3),
        "RearCamberLink": lambda: turnbuckle(car.REAR_CAMBER_INNER, car.REAR_CAMBER_OUTER, 29.5),
        **FRONT.parts(), **REAR.parts(),
    }
    for suffix, m in sides():
        with at(m):
            for name, make in parts.items():
                with group(f"{name}_{suffix}"):
                    make()
            with group(f"FrontArm_{suffix}"), at(KICK):
                car.front_arm()
            with group(f"SteeringLink_{suffix}"):
                turnbuckle(car.STEER_INNER, car.STEER_OUTER, 27)
                ball_stud(car.STEER_INNER, -up, .5, 3)


def pivots():
    p = car.pivots()
    for name, (x, y, z) in {**FRONT.pivots(), **REAR.pivots()}.items():
        p[name + "_L"], p[name + "_R"] = (x, y, z), (-x, y, z)
    return p


def hardpoints():
    """Left side, millimetres, for SeeD."""
    return {**car.hardpoints(), **FRONT.hardpoints(), **REAR.hardpoints()}
