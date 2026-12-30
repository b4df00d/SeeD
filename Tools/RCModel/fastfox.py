"""What the two Willspeed Fast Fox conversion kits share: the cantilever suspension, the rails and their hardware.

Each corner's shock lies along the car. A pushrod from the lower arm turns a rocker about a post across the car,
and the rocker squeezes the shock against the side of the rail. Measured on the manual's drawings
(willspeed.co.uk: B7 Fast Fox REV 3, XB2 WS Fast Fox REV 1) and, across the car, on the kit's plan photo.
"""
import math
from dataclasses import dataclass

from mathutils import Matrix, Vector

import geometry as g
from geometry import at, ball, beam, box, circle, cyl, frame, hull, move, plate, ring, rot
from hardware import bearing, lock_nut, shock, socket_screw

PUSHROD = 27.8  # ball to ball: two 11.9 mm joints on an M3 grub screw and a 4 mm spacer
CARBON = 2.5  # rocker plate
POST_AXIS = Vector((1, 0, 0))
ALONG_X = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))  # plate x, y -> car y, z

FINISHES = {
    "ShockSpring": {"color": "c2c6c8", "metallic": 1, "roughness": 0.25},
    "ChassisHardAnodized": {"color": "b9bdc2", "roughness": 0.3},
}


@dataclass
class Rocker:
    """Points as (x, out, up) from the post: x towards the wheel from the pushrod ball, out towards that end of the car."""
    ball: tuple
    eye: tuple
    plateAtBall: float  # x of the carbon plate, which is toed in between the two
    plateAtEye: float
    mark: str


FRONT = Rocker((0, 33, 17.7), (-5, -4.8, 35.4), -5, -12, "70")
REAR = Rocker((0, 35, 6.6), (-8.5, -6.4, 35.2), -5, -15.5, "90")


class Corner:
    """The left suspension of one end, its rocker turned to where the pushrod reaches the arm."""

    def __init__(self, end, rocker, pivot, arm, cap, size):
        """pivot: on the post, level with the pushrod ball; arm: the pushrod's ball on it; cap: the shock's eye on the rail;
        size: the donor's own shock, as (body length, coils)."""
        self.end, self.rocker = end, rocker
        self.pivot, self.arm, self.cap = Vector(pivot), Vector(arm), Vector(cap)
        self.size = size
        self.outwards = -1 if end == "front" else 1
        self.frame = move(*pivot) @ Matrix.Rotation(self.turn(), 4, POST_AXIS)
        self.ball, self.eye = self.frame @ self.local(*rocker.ball), self.frame @ self.local(*rocker.eye)

    def local(self, x, out, up):
        return Vector((x, out * self.outwards, up))

    def turn(self):
        """|ball turned by t - arm| = PUSHROD, as a cos t + b sin t = c, the root nearest to the drawn position."""
        p, d = self.local(*self.rocker.ball), self.arm - self.pivot
        a, b = p.y * d.y + p.z * d.z, p.y * d.z - p.z * d.y
        c = (p.length_squared + d.length_squared - PUSHROD ** 2) / 2 - p.x * d.x
        middle, half = math.atan2(b, a), math.acos(max(-1, min(1, c / math.hypot(a, b))))
        return min(middle - half, middle + half, key=abs)

    def hardpoints(self):
        points = {"ShockTop": self.cap, "ShockBottom": self.eye, "PushrodOuter": self.arm, "PushrodInner": self.ball,
                  "RockerPivot": self.pivot, "RockerAxis": POST_AXIS}
        return {self.end + name: point for name, point in points.items()}

    def pivots(self):
        name = self.end.capitalize()
        return {name + "Shock": self.cap, name + "Rocker": self.pivot, name + "Pushrod": self.ball}

    def parts(self):
        """SeeD part -> the function that builds it."""
        name = self.end.capitalize()
        return {name + "Shock": self.build_shock, name + "Rocker": self.build_rocker, name + "Pushrod": self.build_pushrod}

    def build_shock(self):
        shock(self.cap, self.eye, *self.size, False, POST_AXIS, POST_AXIS, "SpringGreen")

    def plate_frame(self):
        """x along the plate towards the pushrod, y up, z across it; its origin is level with the post."""
        r = self.rocker
        slope = (r.plateAtBall - r.plateAtEye) / (r.ball[1] - r.eye[1])
        along = self.local(slope, 1, 0).normalized()
        m = Matrix((along, (0, 0, 1), along.cross(Vector((0, 0, 1))))).transposed().to_4x4()
        m.translation = (r.plateAtBall - slope * r.ball[1], 0, 0)
        return m

    def build_rocker(self):
        r = self.rocker
        eye, end = Vector(r.eye[1:]), Vector(r.ball[1:])
        along = (end - eye).normalized()
        normal = Vector((-along.y, along.x))
        under = lambda out: (out, (end - normal * 2.9 + along * ((out - end.x) / along.x)).y)  # the bar's lower edge

        def corner(point, a, n, radius):
            return (*(point + along * a + normal * n), radius)
        outline = [(eye.x - 4.9, eye.y + 7.4, 4.8), (eye.x + 3.6, eye.y + 7.4, 5), corner(end, 4.2, 4.2, 4.1),
                   corner(end, 4.2, -4.8, 4.1), corner(end, -5, -4.8, 3), corner(end, -7, -2.9, 2), (*under(19), 6),
                   (*under(12), 6), (4.6, 17, 7), (4.4, 5.5, 2), (-4, 5.5, 2), (-3.4, 26.5, 3), (eye.x - 3.6, eye.y - 7.2, 4.6)]
        outside = 1 if self.outwards > 0 else -1  # local z of the plate that faces the wheel
        with at(self.frame):
            with at(self.plate_frame()):
                holes = [circle(*(eye + Vector((dx, dy))), 1.5, 16) for dx, dy in ((-.4, 2.9), (.6, -2.9))]
                plate("RockerPlate", "CarbonFibre", outline, CARBON, holes, .3, 1)
                with at(move(12, 23, -outside * (CARBON / 2 + .02)) @ rot('Y', 90 - 90 * outside + 180)
                        @ rot('Z', math.degrees(math.atan2(along.y, along.x)) * -outside)):
                    g.text("RockerPlate", "NylonLinks", r.mark, 4.5, .05)
                with at(move(0, 0, outside * (CARBON / 2 + 2))):
                    plate("RockerPivot", "Aluminium", hull([(0, 7, 4.6), (-1.1, 23.6, 3)]), 4, [], .5, 0)
                    for x, y in ((-1.1, 23.6), (-.6, 10.8)):
                        socket_screw('B', (x, y, -outside * (CARBON + 2)), (0, 0, -outside), 6)
                        cyl("Hardware", "SteelBlack", (x, y, 1.6), (x, y, 2.05), 1.6)
            x = self.plate_frame().translation.x
            ring("RockerPivot", "Aluminium", (x + 1.2, 0, 0), (x + 10.6, 0, 0), 6, 4, 40, .5)
            for a in (1.1, 7.7):
                bearing((x + a, 0, 0), (x + a + 3, 0, 0), 4, 2)
            for point, seat, reach in ((r.ball, r.plateAtBall, 5), (r.eye, r.plateAtEye, 5.4)):
                p, face = self.local(*point), seat + CARBON / 2
                cyl("Hardware", "Steel", (face, *p.yz), (p.x - 2.3, *p.yz), 2.4, .2)
                cyl("Hardware", "SteelBlack", (seat - 3, *p.yz), (p.x + 2, *p.yz), 1.5)
                socket_screw('B', (p.x + 2.8, *p.yz), POST_AXIS, 2)
                lock_nut((seat - CARBON / 2, *p.yz), -POST_AXIS, 5.5, 3.6, "Steel")

    def build_pushrod(self):
        along = (self.arm - self.ball).normalized()
        for center, direction, axis in ((self.ball, along, POST_AXIS), (self.arm, -along, Vector((0, 1, 0)))):
            axis = (axis - along * axis.dot(along)).normalized()
            with at(frame(center - axis * 1.75, center + axis * 1.75, direction)):
                plate("Pushrod", "NylonBlack", hull([(0, 0, 4.6), (0, 7, 2.6)]), 3.5, [circle(0, 0, 2.6, 20)], .5, 0)
            ball("Pushrod", "Steel", center, 2.7)
            cyl("Pushrod", "Steel", center - axis * 2.4, center + axis * 2.4, 2.2, .2)
            cyl("Pushrod", "NylonBlack", center + direction * 6, center + direction * 11.9, 2.6, .3)
        middle = (self.ball + self.arm) / 2
        cyl("Pushrod", "ElectronicsBlack", middle - along * 2, middle + along * 2, 3.05, .2)

    def build_post(self, rail):
        """The ear at the end of the rail with its two holes, the post in one of them, and the boss of the shock's cap."""
        x = self.plate_frame().translation.x + self.pivot.x
        y, z = self.pivot.yz
        spare = (y + 4.8 * self.outwards, z - 1.7)
        root = (y - 13 * self.outwards, rail + 7, 5)
        with at(move(x - 1.6, 0, 0) @ ALONG_X):
            plate("Rails", "Aluminium", hull([(y, z, 5.6), (*spare, 5.6), root]), 5, [circle(*spare, 1.6, 16)], .5, 0)
        cyl("Hardware", "Steel", (x - 5, y, z), (x + 14, y, z), 2, .2)
        ring("Hardware", "Steel", (x + .9, y, z), (x + 1.2, y, z), 3, 2, 24, .05)
        lock_nut((x + 10.8, y, z), POST_AXIS, 5.5, 4, "Steel", flange=3.6)


def rails(corners, stations, base):
    """Left rail, milled from solid, with its carbon inlay.
    stations: (y, outer x, inner x, outer height, inner height, height of its underside) from front to rear."""
    g.loft("Rails", "Aluminium", [[(outer, y, base + low), (outer, y, base + high), (inner, y, base + top), (inner, y, base + low)]
                                  for y, outer, inner, high, top, low in stations])

    def inlay(y, outer, inner, high, top, low):
        inset = lambda t, lift: (outer + (inner - outer) * t, y, base + high + (top - high) * t + lift)
        edge = 1.1 / math.hypot(outer - inner, top - high)
        return [inset(edge, -.3), inset(edge, .25), inset(1 - edge, .25), inset(1 - edge, -.3)]
    g.loft("RailInlays", "CarbonFibre", [inlay(*s) for s in stations[1:-1]])
    for y, outer, inner, high, top, low in stations[2:-2:2]:
        if outer - inner < 8:
            continue
        socket_screw('B', ((outer + inner) / 2, y, base + (high + top) / 2 + .5), (0, 0, 1), 5)
    for corner in corners:
        corner.build_post(base)
        x, y, z = corner.cap
        outer = next(a[1] + (b[1] - a[1]) * (y - a[0]) / (b[0] - a[0]) for a, b in zip(stations, stations[1:]) if a[0] <= y <= b[0])
        half = 9 if corner.end == "front" else 12.5
        box("Rails", "Aluminium", ((outer - 2 + x - 5) / 2, y, max(z, base + 5)), (x - 5 - outer + 2, 2 * half, 10), .8)
        cyl("Hardware", "SteelBlack", (outer - 1, y, z), (x + 4, y, z), 1.5)
        for k in (-1, 1) if corner.end == "front" else (-3, -2, -1, 1, 2):
            cyl("Hardware", "ElectronicsBlack", (x - 5.2, y + 3.5 * k, z), (x - 4.95, y + 3.5 * k, z), 1.5, 0)


def battery_hold_down(y, railX, railTop, height):
    """Carbon hooks before and behind the pack, and the two elastic rods stretched over it from rail to rail."""
    for m in (Matrix.Identity(4), g.MIRROR):
        with at(m):
            for s in (-1, 1):
                hook = [(railX - 1, 0, 1), (railX - 1, 14 * s, 1), (railX - 6, 14 * s, 1), (railX - 6, 5 * s, 2),
                        (railX - 17, 3 * s, 1), (railX - 17, 0, 1)]
                with at(move(0, y + s * 25, railTop + 2)):
                    plate("BatteryStops", "CarbonFibre", hook if s > 0 else hook[::-1], 2.5, [], .25, 1)
                cyl("BatteryStops", "Aluminium", (railX - 3.4, y + s * 34, railTop - 4), (railX - 3.4, y + s * 34, railTop + .8), 3)
                socket_screw('B', (railX - 3.4, y + s * 34, railTop + 3.2), (0, 0, 1), 6)
            cyl("BatteryRods", "NylonBlack", (railX - 1, y, railTop - 2), (railX - 1, y, height - 1), 3, .4)
            box("BatteryRods", "NylonBlack", (railX - 1, y, height), (6, 17, 5), 1)
    for dy in (-5.5, 5.5):
        cyl("BatteryRods", "NylonBlack", (-railX + 2, y + dy, height), (railX - 2, y + dy, height), 1.9)
