"""Wheels, in two versions: a light one whose tread is a normal map, and a detailed one with real pins for beauty shots.
Wheel frame: Z = outboard axis. Millimetres."""
import math

import bmesh
import numpy as np
from mathutils import Matrix

import geometry as g
import materials
from geometry import DETAILED, at, lathe, move, rot

# SeeD's last LOD keeps 1/64 of the triangles: with fewer, the tire's opening closes over the rim.
TIRE_SEGMENTS = 384
RIM_SEGMENTS = 256
TREAD_PIXELS = 1024


def tire(name, outerR, halfWidth, rows, count, pin, pinHeight, bead=30.5):
    """rows x count staggered pins. pin: size, or one size per row. name: the tread's material and normal map."""
    pins = pin if isinstance(pin, list) else [pin] * rows
    rowZ = [halfWidth * .92 * (2 * i / (rows - 1) - 1) for i in range(rows)]
    crown = lambda z: outerR - 1.6 * (abs(z) / halfWidth) ** 3
    _detailed_tire(crown, halfWidth, rowZ, count, pins, pinHeight, bead)
    _light_tire(name, crown, halfWidth, rowZ, count, pins, pinHeight, bead)


def _sidewall(outerR, hw, bead):
    return [(bead, -hw * .82), (bead + 1.5, -hw * .93), (bead + (outerR - bead) * .5, -hw - .6), (outerR - 2.6, -hw * .97)]


def _detailed_tire(crown, hw, rowZ, count, pins, pinHeight, bead):
    base = lambda z: crown(z) - pinHeight
    side = _sidewall(base(0), hw, bead)
    tread = [(base(z), z) for z in (hw * (-.9 + 1.8 * i / 8) for i in range(9))]
    lathe("Tire" + DETAILED, "Rubber", side + tread + [(r, -z) for r, z in reversed(side)], 96, closed=True)
    for i, (z, size) in enumerate(zip(rowZ, pins)):
        lean = math.degrees(math.atan2(4.8 * (abs(z) / hw) ** 2, hw)) * (1 if z > 0 else -1)
        for k in range(count):
            with at(rot('Z', 360 * (k + i % 2 / 2) / count) @ move(base(z) - .4, 0, z) @ rot('Y', -lean)):
                _pin(size, pinHeight + .4)


def _pin(size, height):
    s, t = size / 2, size / 2 * .72
    g.loft("Tire" + DETAILED, "Rubber", [[(0, -s, -s), (0, s, -s), (0, s, s), (0, -s, s)],
                                         [(height, -t, -t), (height, t, -t), (height, t, t), (height, -t, t)]])


def _light_tire(name, crown, hw, rowZ, count, pins, pinHeight, bead):
    """The surface through the pin tops. The texture runs from bead to bead and repeats around the tire."""
    side = _sidewall(crown(0) - pinHeight, hw, bead)
    tread = [(crown(z), z) for z in (hw * (-.95 + 1.9 * i / 8) for i in range(9))]
    profile = side + tread + [(r, -z) for r, z in reversed(side)]
    length = [0.0]
    for a, b in zip(profile, profile[1:]):
        length.append(length[-1] + math.dist(a, b))
    around = 2 * math.pi * crown(0)
    repeats = min((n for n in range(1, count + 1) if count % n == 0), key=lambda n: abs(around / n - length[-1]))
    if name not in g.materials:
        rowV = np.interp(rowZ, [z for _, z in tread], length[len(side):len(side) + len(tread)])
        height = _tread_height(rowV, pins, pinHeight, count // repeats, around / repeats, length[-1])
        materials.add_tread(name, height, around / repeats / TREAD_PIXELS, length[-1] / TREAD_PIXELS)

    bm, uv = bmesh.new(), {}
    spin = [Matrix.Rotation(2 * math.pi * i / TIRE_SEGMENTS, 4, 'Z') for i in range(TIRE_SEGMENTS)]
    rings = [[bm.verts.new(m @ g.Vector((r, 0, z))) for m in spin] for r, z in profile]
    for j in range(len(profile) - 1):
        for i in range(TIRE_SEGMENTS):
            corners = ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))
            face = bm.faces.new([rings[b][a % TIRE_SEGMENTS] for a, b in corners])
            for loop, (a, b) in zip(face.loops, corners):
                uv[loop] = (a * repeats / TIRE_SEGMENTS, length[b] / length[-1])
    g._emit(bm, "Tire", name, uv.get)


def _tread_height(rowV, pins, pinHeight, pitches, width, length):
    """Height in mm of the pins over one texture tile, width x length mm."""
    v, u = (np.mgrid[0:TREAD_PIXELS, 0:TREAD_PIXELS] + .5) / TREAD_PIXELS
    height = np.zeros_like(u)
    for i, (row, size) in enumerate(zip(rowV, pins)):
        around = np.abs((u * pitches - i % 2 / 2 + .5) % 1 - .5) * width / pitches
        edge = size / 2 - np.maximum(around, np.abs(v * length - row))
        height = np.maximum(height, np.clip(edge / (size * .14), 0, 1) * pinHeight)
    return height


def wheel(halfWidth, hubFace, dishZ, bead=30.5):
    """2.2 inch dish wheel. hubFace is where the hex seats."""
    hw = halfWidth * .84
    outside = [(bead + 1.2, -hw), (bead - 1.2, 0), (bead + 1.2, hw), (bead - .6, hw + .3), (bead - 2, hw - .6), (22, dishZ - .2)]
    inside = [(22, dishZ - 2), (bead - 3.4, hw - 3), (bead - 2.6, 0), (bead - 2, -hw)]
    hub = [(12, dishZ), (6, dishZ), (5.2, dishZ - .8), (2.6, dishZ - .8), (2.6, hubFace + 1), (g.ngon(6, 12.4), hubFace + 1),
           (g.ngon(6, 12.4), hubFace - 3), (9, hubFace - 3), (10, dishZ - 2.2)]
    seat = [(bead + 1.2, -hw + 1.5), (bead, -hw + 2), (bead - 1.2, 0), (bead, hw - 2), (bead + 1.2, hw - 1.5)]  # under the beads
    lightHub = [(2.6, dishZ - .2), (2.6, hubFace - 3), (9, hubFace - 3), (10, dishZ - 2.2)]
    lathe("Rim", "WheelWhite", outside + lightHub + inside, RIM_SEGMENTS, closed=True)
    lathe("Rim" + DETAILED, "WheelWhite", outside[:1] + seat + outside[2:] + hub + inside, RIM_SEGMENTS, closed=True)
    # The ribs have their own material, hence their own mesh in SeeD: their sharp edges would use up the rim's LODs.
    # Their name puts them after the rim and the tire, whose numbers in the file saved scenes refer to.
    for part in ("WheelRibs", "WheelRibs" + DETAILED):
        for k in range(10):
            with at(rot('Z', 36 * k)):
                g.loft(part, "NylonWhite", [[(9, y, hubFace - 1), (9, y, dishZ - 1.6), (22, y, dishZ - 1.4), (bead - 3, y, hw - 2.6),
                                             (bead - 2.4, y, -1)] for y in (-.7, .7)])
