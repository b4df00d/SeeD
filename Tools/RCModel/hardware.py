"""Hardware the cars are built from: screws, links, bearings, shocks, wheels, electronics. Millimetres."""
import math

from mathutils import Matrix, Vector

import geometry as g
from geometry import at, ball, beam, box, circle, cyl, frame, lathe, move, plate, ring, rot, tube


def sides():
    """Yields (suffix, matrix) for the left side as modelled, and its mirror image."""
    return (("L", Matrix.Identity(4)), ("R", g.MIRROR))


def socket_screw(kind, position, direction, length=8, d=3.0, mat="SteelBlack"):
    """kind: B button head, F countersunk (flush), S cap head. position is the seat of the head."""
    p, n = Vector(position), Vector(direction).normalized()
    hexagon = g.ngon(6, d * 0.67)
    r = d / 2
    head = {
        'B': [(r * 1.85, 0), (r * 1.85, d * .15), (r * 1.55, d * .38), (r * 1.05, d * .53), (hexagon, d * .55),
              (hexagon, d * .15), (0, d * .15)],
        'F': [(r, -d * .5), (r * 1.95, -0.05), (r * 1.9, 0.02), (hexagon, 0.02), (hexagon, -d * .35), (0, -d * .35)],
        'S': [(r * 1.8, 0), (r * 1.83, d * .1), (r * 1.83, d * .85), (r * 1.6, d), (hexagon, d), (hexagon, d * .4),
              (0, d * .4)],
    }[kind]
    with at(frame(p, p + n)):
        lathe("Hardware", mat, [(0, -length), (r, -length)] + ([(r, 0)] if kind != 'F' else []) + head, 24)


def lock_nut(position, direction, size=5.5, height=4.0, mat="SteelBlack", flange=0.0):
    p, n = Vector(position), Vector(direction).normalized()
    profile = [(size * .45, 0), (g.ngon(6, size), .3), (g.ngon(6, size), height * .7), (size * .42, height * .75),
               (size * .38, height), (size * .27, height), (size * .27, height * .6), (0, height * .6)]
    if flange:
        profile = [(flange, 0), (flange, .8), (size * .52, 1.2)] + profile[1:]
    with at(frame(p, p + n)):
        lathe("Hardware", mat, profile, 24)


def ball_stud(center, direction, shim=1.0, reach=5.5):
    """direction points from the ball to the seat."""
    c, n = Vector(center), Vector(direction).normalized()
    ball("BallStuds", "Steel", c, 2.75)
    cyl("BallStuds", "Steel", c + n * 2, c + n * 4, 1.6)
    with at(frame(c + n * 3.6, c + n * reach)):
        lathe("BallStuds", "Steel", [(g.ngon(6, 5), 0), (g.ngon(6, 5), reach - 3.6)], 24)
    ring("BallStuds", "Anodized", c + n * reach, c + n * (reach + shim), 3.6, 1.5, 24)
    cyl("BallStuds", "Steel", c + n * (reach + shim), c + n * (reach + shim + 4), 1.45)


def turnbuckle(a, b, exposed, up=(0, 0, 1)):
    """Ball-to-ball link; exposed is the visible steel length quoted by the manual."""
    a, b = Vector(a), Vector(b)
    axis = (b - a).normalized()
    middle = (a + b) / 2
    up = Vector(up)
    up = (up - axis * up.dot(axis)).normalized()
    for end, sign in ((a, 1), (b, -1)):
        ring("Ballcups", "NylonLinks", end - up * 2.6, end + up * 2.6, 4.5, 2.3, 28, 0.7)
        neck = end + axis * sign * 3.4
        tip = middle - axis * sign * exposed / 2
        with at(frame(neck, tip)):
            length = (tip - neck).length
            lathe("Ballcups", "NylonLinks", [(2.2, 0), (2.6, length * .25), (2.85, length * .45), (2.85, length - .5),
                                            (2.4, length)], 24)
    half = axis * (exposed / 2 + 1)
    cyl("Turnbuckle", "Steel", middle - half, middle + half, 1.6)
    with at(frame(middle - axis * 4, middle + axis * 4)):
        flats = g.ngon(6, 4.4)
        lathe("Turnbuckle", "Steel", [(1.6, 0), (flats, 1), (flats, 7), (1.6, 8)], 24)


def bearing(a, b, outer, inner):
    a, b = Vector(a), Vector(b)
    n = (b - a).normalized()
    ring("Bearings", "Steel", a, b, outer, outer * .84, 32, .15)
    ring("Bearings", "BearingSeal", a + n * .3, b - n * .3, outer * .84, inner * 1.25, 32, .1)
    ring("Bearings", "Steel", a, b, inner * 1.25, inner, 32, .1)


def shock(top, bottom, bodyLength, inverted, coils, topAxis=(0, 1, 0), bottomAxis=(0, 1, 0)):
    """13 mm big-bore coil-over between two eyes. Local Z starts at the shaft eye."""
    shaftEye, capEye = (top, bottom) if inverted else (bottom, top)
    capAxis, shaftAxis = (bottomAxis, topAxis) if inverted else (topAxis, bottomAxis)
    shaftEye, capEye = Vector(shaftEye), Vector(capEye)
    length = (capEye - shaftEye).length
    with at(frame(shaftEye, capEye, capAxis)):
        L = length
        # Cap: ribbed cup and eye
        ribs = g.knurl(10, 8.4, .9)
        lathe("Cap", "NylonBlack", [(4.5, L - 1.5), (7.2, L - 3.5), (ribs, L - 4.5), (ribs, L - 10.5), (7.6, L - 11)], 60)
        cyl("Cap", "NylonBlack", (0, -4, L), (0, 4, L), 4.4, .6)
        cyl("Hardware", "SteelBlack", (0, -5, L), (0, 5, L), 1.5)
        socket_screw('S', (0, 4.2, L), (0, 1, 0), 3)
        # Body: knurled lip, threads, smooth end, bottom cap
        lip = g.knurl(60, 9.0, .45)
        lathe("Body", "ShockBody", [(7, L - 11), (lip, L - 11.2), (lip, L - 13.4), (7, L - 13.6)], 240)
        threadTop, threadEnd, bodyEnd = L - 13.6, L - 11 - bodyLength * .72, L - 11 - bodyLength
        turns = int((threadTop - threadEnd) / .7)
        profile = [(7.2, threadTop)]
        for i in range(turns):
            z = threadTop - i * .7
            profile += [(7.35, z - .15), (6.95, z - .5)]
        profile += [(6.7, threadEnd), (6.7, bodyEnd + 2.5), (6, bodyEnd + 1.5), (5.2, bodyEnd)]
        lathe("Body", "ShockBody", profile, 40)
        collar = L - 18.2
        blue = g.knurl(48, 9.2, .5)
        lathe("Collar", "Anodized", [(7.2, collar + 4), (blue, collar + 3.8), (blue, collar + 1.2), (8.2, collar + 1),
                                         (8.2, collar), (7.2, collar)], 192)
        cap = g.knurl(36, 5.8, .45)
        lathe("BottomCap", "Anodized", [(5, bodyEnd + .6), (cap, bodyEnd + .3), (cap, bodyEnd - 5), (4.6, bodyEnd - 5.6),
                                            (0, bodyEnd - 5.6)], 144)
        cyl("Shaft", "ShockShaft", (0, 0, 7), (0, 0, bodyEnd - 5), 1.5, .1)
        spacer = 5 if inverted else 2
        cyl("Limiter", "NylonWhite", (0, 0, bodyEnd - 5.6 - spacer), (0, 0, bodyEnd - 5.6), 2.7, .2)
        # Eyelet and spring cup
        axis = _local_axis(shaftEye, capEye, capAxis, shaftAxis)
        ring("Eyelet", "NylonLinks", axis * -2.6, axis * 2.6, 4.3, 2.4, 28, .6)
        ball("Eyelet", "SteelBlack", (0, 0, 0), 2.7)
        cyl("EyeletPin", "SteelBlack", axis * -5, axis * 6, 1.5)
        cyl("Eyelet", "NylonLinks", (0, 0, 3.6), (0, 0, 9), 2.7, .4)
        lathe("SpringCup", "NylonBlack", [(2.7, 6.5), (4.6, 6.8), (6.4, 10.2), (9.3, 11), (9.3, 12.2), (7.2, 12.4),
                                          (7.0, 15), (6.2, 15), (5.8, 11.6), (1.7, 11)], 40)
        # Spring with closed ends
        z0, z1 = 13.0, collar - .7
        steps = coils * 24
        points = []
        for i in range(steps + 1):
            t = i / steps
            eased = min(max((t * coils - .8) / (coils - 1.6), 0), 1)
            a = 2 * math.pi * coils * t
            points.append((8.15 * math.cos(a), 8.15 * math.sin(a), z0 + (z1 - z0) * eased + .9 * (min(t * coils, .8) - .8)
                           + .9 * max(t * coils - coils + .8, 0)))
        tube("Spring", "SteelBlack", points, .62, 8)


def _local_axis(origin, target, side, worldAxis):
    m = frame(origin, target, side).to_3x3().inverted()
    v = m @ Vector(worldAxis)
    v.z = 0
    return v.normalized()


def tire(outerR, halfWidth, rows, count, pin, pinHeight, staggerRows=True, bead=30.5):
    """Lathed carcass plus real tread pins. Wheel frame: Z = outboard axis. pin: size, or one size per row."""
    pins = pin if isinstance(pin, list) else [pin] * rows
    r = outerR - pinHeight
    hw = halfWidth
    crown = lambda z: r - 1.6 * (abs(z) / hw) ** 3
    profile = [(bead, -hw * .82), (bead + 1.5, -hw * .93), (bead + (r - bead) * .5, -hw - .6), (r - 2.6, -hw * .97)]
    profile += [(crown(-hw * .9 + hw * 1.8 * i / 8), -hw * .9 + hw * 1.8 * i / 8) for i in range(9)]
    profile += [(p[0], -p[1]) for p in reversed(profile[:4])]
    lathe("Tire", "Rubber", profile, 96, closed=True)
    for i in range(rows):
        z = -hw * .92 + hw * 1.84 * i / (rows - 1)
        base = crown(z) - .4
        lean = math.degrees(math.atan2(4.8 * (abs(z) / hw) ** 2, hw)) * (1 if z > 0 else -1)
        for k in range(count):
            a = 360 * (k + (.5 if staggerRows and i % 2 else 0)) / count
            with at(rot('Z', a) @ move(base, 0, z) @ rot('Y', -lean)):
                _pin(pins[i], pinHeight + .4)


def _pin(size, height):
    s, t = size / 2, size / 2 * .72
    g.loft("Tire", "Rubber", [[(0, -s, -s), (0, s, -s), (0, s, s), (0, -s, s)],
                              [(height, -t, -t), (height, t, -t), (height, t, t), (height, -t, t)]])


def wheel(halfWidth, hubFace, dishZ, bead=30.5):
    """2.2 inch dish wheel. Outboard is +Z, hubFace is where the hex seats."""
    hw = halfWidth * .84
    white = "WheelWhite"
    lathe("Rim", white, [(bead - 2, -hw), (bead + 1.2, -hw), (bead + 1.2, -hw + 1.5), (bead, -hw + 2), (bead - 1.2, 0), (bead, hw - 2),
                         (bead + 1.2, hw - 1.5), (bead + 1.2, hw), (bead - .6, hw + .3), (bead - 2, hw - .6),
                         (22, dishZ - .2), (12, dishZ), (6, dishZ), (5.2, dishZ - .8), (2.6, dishZ - .8), (2.6, hubFace + 1),
                         (g.ngon(6, 12.4), hubFace + 1), (g.ngon(6, 12.4), hubFace - 3), (9, hubFace - 3), (10, dishZ - 2.2),
                         (22, dishZ - 2), (bead - 3.4, hw - 3), (bead - 2.6, 0)], 96, closed=True)
    for k in range(10):
        with at(rot('Z', 36 * k)):
            g.loft("Rim", white, [[(9, y, hubFace - 1), (9, y, dishZ - 1.6), (22, y, dishZ - 1.4), (bead - 3, y, hw - 2.6), (bead - 2.4, y, -1)]
                                  for y in (-.7, .7)])


def wheel_axis(camber):
    """Outward axle of the left wheel."""
    return Vector((1, 0, -math.sin(math.radians(camber))))


# ---------------------------------------------------------------- electronics

AXIAL = Matrix(((0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 0), (0, 0, 0, 1)))  # car X, Y, Z -> along the motor, sideways, up


def motor(name="SONIC", mark="R"):
    """540 brushless motor. Local Z runs from the pinion end to the endbell, Y is up, solder tabs on the +X side."""
    R = 17.9
    with at(rot('Z', -90)):
        lathe("Motor", "ElectronicsBlack", [(0, 0), (R - 1.2, 0), (R - .6, .6), (R - .6, 5), (R, 5.6), (R, 40), (R - .8, 40.6)], 64)
        lathe("Motor", "Aluminium", [(R - .8, 5.05), (R + .06, 5.15), (R + .06, 5.55), (R - .8, 5.65)], 64, closed=True)
        lathe("Motor", "Aluminium", [(R - .8, 39.7), (R + .06, 39.8), (R + .06, 40.2), (R - .8, 40.3)], 64, closed=True)
        lathe("Motor", "ElectronicsBlack", [(R - .4, 40.4), (R - .4, 47.5), (R - 1.4, 49), (11, 49), (10.6, 51.5), (0, 51.5)], 64)
        ringTicks = g.knurl(60, 14.8, .4)
        lathe("Motor", "Aluminium", [(11.4, 48.9), (11.4, 49.25), (ringTicks, 49.25), (ringTicks, 48.9)], 240, closed=True)
        with at(move(0, 0, 51.6) @ rot('Z', -90)):
            g.text("Motor", "LabelWhite", mark, 11, .12, .2, .6)
        for a in (30, 150, 270):
            a = math.radians(a)
            socket_screw('B', (14 * math.cos(a), 14 * math.sin(a), 49), (0, 0, 1), 3, 2.5)
    for z in (36.5, 41, 45.5):
        box("Motor", "Steel", (9, 17.2, z), (8, 4, 3), .5)
        cyl("Motor", "Gold", (9, 18, z), (9, 20.2, z), 1.2)
    for k in range(5):  # cooling windows seen as machined flats
        a = math.radians(72 * k + 18)
        box("Motor", "Aluminium", ((R - .25) * math.cos(a), (R - .25) * math.sin(a), 7.5), (.9, 9, 7), .3, rot('Z', math.degrees(a)))
    with at(move(-7, 16.75, 24.5) @ AXIAL @ rot('X', 23)):
        g.text("Motor", "LabelWhite", name, 7.5, .3, .3, .2)


def fan(mark="R"):
    """30 mm fan, air along local Z."""
    plate("Fan", "ElectronicsBlack", [(-15, -15, 2), (15, -15, 2), (15, 15, 2), (-15, 15, 2)], 10, [circle(0, 0, 13.2, 36)], .8, 0)
    cyl("Fan", "ElectronicsBlack", (0, 0, -4), (0, 0, 4.4), 7.2, .5)
    for k in range(7):
        with at(rot('Z', k * 360 / 7)):
            box("Fan", "ElectronicsBlack", (9.8, 0, 0), (6.4, 7.5, .9), .3, rot('X', 38))
    with at(move(0, 0, 4.5)):
        g.text("Fan", "LabelWhite", mark, 9, .12, .2, .5)
    for x in (-12, 12):
        for y in (-12, 12):
            socket_screw('B', (x, y, 5), (0, 0, 1), 4, 2.5)
    for s in (-1, 1):
        for k in range(3):
            box("Fan", "Aluminium", (s * 15, 4 + k * 3, 0), (.3, 1.2, 8), .1)


def battery(name="ZAPPERS", brand="REEDY", stripes=("LabelBlue", "LabelRed")):
    """Shorty LiPo, 96 x 47 along local X, standing on Z = 0."""
    box("Battery", "ElectronicsBlack", (0, 0, 11.5), (96, 47, 21), 1.6)
    for y, turn in ((16, 180), (-16, 0)):
        box("Battery", "LabelWhite", (0, y, 22.05), (80, 13, .3), .1)
        for x, mat in ((-34, stripes[0]), (31, stripes[0]), (-38, stripes[1])):
            box("Battery", mat, (x, y, 22.15), (5 if x == -38 else 8, 12.8, .3), .1)
        with at(move(4, y, 22.4) @ rot('Z', turn)):
            g.text("Battery", "LabelBlack", name, 11, .12, .3, .3)
    with at(move(0, 0, 22.3)):
        g.text("Battery", "NylonLinks", brand, 12, .5, .25, .4)
    for x in (-41, 41):
        for y in (17.5, -17.5):
            cyl("Battery", "Gold", (x, y, 21.5), (x, y, 22.3), 2.2)
