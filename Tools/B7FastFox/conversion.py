"""Willspeed's B7 Fast Fox: the RC10B7.1 of ..\\RC10B71Measured on a carbon chassis with cantilever suspension.

Frame and units are the donor's: X = car's left, -Y = front, Z = up, millimetres. The chassis follows the plan view of
the kit's manual, laid so that its tail carries the gearbox; the pushrods stand on the arms' own shock mounts.
"""
from mathutils import Vector

import b7
import car
import fastfox
from car import FRONT_TIRE_R, FRONT_TIRE_W, KICK, REAR_TIRE_R, REAR_TIRE_W  # noqa: F401, read by model.py
from fastfox import Corner
from geometry import at, cyl, group, move, plate, symmetric
from hardware import ball_stud, sides, socket_screw, turnbuckle

NAME = "B7-FastFox"
FINISHES = {**car.FINISHES, **fastfox.FINISHES}
SHOCK_INVERTED = {"FrontShock": False, "RearShock": False}  # caps on the rails
PLATE = 2.0
BASE = car.RIDE_HEIGHT + 2.5  # top of the chassis plate, where the donor's parts stand
RIDE_HEIGHT = BASE - PLATE
BATTERY_Y = 1.0

FRONT = Corner("front", fastfox.FRONT, (53.9, -126.5, BASE + 12.6), car.FRONT_SHOCK_BOTTOM, (57, -65.8, BASE + 7.4), car.FRONT_SHOCK)
REAR = Corner("rear", fastfox.REAR, (55.8, 63.9, BASE + 18.3), car.REAR_SHOCK_BOTTOM, (62, -1.5, BASE + 4.5), car.REAR_SHOCK)

CHASSIS_HALF = [(0, 157), (12, 157, 1), (12, 113.5, 2), (21.5, 113), (50.4, 74.5, 3), (50.4, -78.8, 3), (40.5, -115.5),
                (29.6, -131.5), (15, -134.4), (0, -134.4)]
RAIL = [(-124, 42.6, 38, 11.5, 12, 6), (-108, 44.5, 35, 13, 17, 4.3), (-92, 47.5, 35, 13, 17.5, 1.5),
        (-84.5, 49, 36, 13, 17.5, 0), (-62, 50.5, 37, 13, 17), (-59, 51, 45, 8, 13, 0), (-32, 53, 48.6, 8, 11, 0),
        (40, 53, 48.6, 8, 11, 0), (47, 51.5, 43, 8, 15, 0), (56, 46, 37.5, 9, 14, 0), (62, 42, 37, 13, 13.5, 1)]
RAIL = [(*s, 0) if len(s) == 5 else s for s in RAIL]


def pocket(x0, x1, y0, y1, r):
    return [(x0, y0, r), (x1, y0, r), (x1, y1, r), (x0, y1, r)]


def chassis():
    slots = [pocket(x - 5, x + 5, -33, 32, 4.9) for x in (-29.6, -16.2, 16.2, 29.6)]
    electronicsBay = [(-41, -81.4, 2), (41, -81.4, 2), (41, -42.1, 2), (6.6, -42.1, 1), (6.6, 44.6, 2), (-6.6, 44.6, 2),
                      (-6.6, -42.1, 1), (-41, -42.1, 2)]
    with group("Chassis"):
        with at(move(0, 0, RIDE_HEIGHT + .5)):
            plate("Plate", "CarbonFibre", symmetric(CHASSIS_HALF), 1, [], .15, 1)
        with at(move(0, 0, BASE - .5)):
            plate("Plate", "CarbonFibre", symmetric(CHASSIS_HALF), 1, slots + [electronicsBay], .15, 1)
        for x, y in ((46.5, -77), (46.5, -39), (46.5, 38), (46.5, 72), (33.8, -116.8), (17, -99.5), (9, 72), (9, 94), (9, 109.5),
                     (17.3, 109.5), (5.6, 121), (5.6, 152)):
            for s in (-1, 1):
                socket_screw('F', (s * x, y, RIDE_HEIGHT), (0, 0, -1), 4)
        kick_up()
        for _, m in sides():
            with at(m):
                fastfox.rails((FRONT, REAR), RAIL, BASE)
                cyl("Rails", "Aluminium", (33, -105, BASE), (33, -105, 43), 5)
        fastfox.battery_hold_down(BATTERY_Y, 51.5, BASE + 11, BASE + 23)
        car.front_brace()
        car.bulkhead()


def kick_up():
    """Aluminium section between the chassis and the donor's bulkhead."""
    foot = [(0, -112), (24, -112, 4), (28.5, -116.5, 3), (32, -111, 5), (39.2, -111.5, 5), (39.2, -122, 5), (24, -134.5, 2), (0, -134.5)]
    with at(move(0, 0, BASE + 1.25)):
        plate("KickUp", "Aluminium", symmetric(foot), 2.5, [], .3, 1)
    with at(KICK @ move(0, 0, 1.25)):
        plate("KickUp", "Aluminium", symmetric([(0, 2), (24, 2, 1), (11, -14, 5), (11, -45, 1), (0, -45)]), 2.5, [], .3, 1)
    for s in (-1, 1):
        socket_screw('B', (s * 33.8, -116.8, BASE + 2.5), (0, 0, 1), 5)


def build():
    chassis()
    car.servo()
    car.electronics(38, BATTERY_Y)
    car.gearbox()
    with group("RearWing"), at(move(0, car.TOWER_Y - 138, 4)):
        b7.wing_mount()
        b7.rear_wing(lettering=())
    up = KICK.to_3x3() @ Vector((0, 0, 1))
    with group("Chassis"):
        car.front_roll_bar()
        for _, m in sides():
            with at(m):
                ball_stud(car.FRONT_CAMBER_INNER, -up, 1, 7.4)
    parts = {
        "FrontHub": car.front_hub_carrier, "FrontKnuckle": car.steering_block, "RearArm": car.rear_arm, "RearHub": car.rear_hub,
        "FrontWheel": car.front_wheel, "RearWheel": car.rear_wheel,
        "FrontCamberLink": lambda: turnbuckle(car.FRONT_CAMBER_INNER, car.FRONT_CAMBER_OUTER, 25.7),
        "RearCamberLink": lambda: turnbuckle(car.REAR_CAMBER_INNER, car.REAR_CAMBER_OUTER, 27.2),
        **FRONT.parts(), **REAR.parts(),
    }
    for suffix, m in sides():
        with at(m):
            for name, make in parts.items():
                with group(f"{name}_{suffix}"):
                    make()
            with group(f"FrontArm_{suffix}"), at(car.FRONT_ARM):
                car.front_arm()
            with group(f"SteeringLink_{suffix}"):
                turnbuckle(car.STEER_INNER, car.STEER_OUTER, 27)
                ball_stud(car.STEER_INNER, KICK.to_3x3() @ Vector((0, 1, 0)), .7, 4)


def pivots():
    p = car.pivots()
    for name, (x, y, z) in {**FRONT.pivots(), **REAR.pivots()}.items():
        p[name + "_L"], p[name + "_R"] = (x, y, z), (-x, y, z)
    return p


def hardpoints():
    """Left side, millimetres, for SeeD."""
    return {**car.hardpoints(), **FRONT.hardpoints(), **REAR.hardpoints()}
