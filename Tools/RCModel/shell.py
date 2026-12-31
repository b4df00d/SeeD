"""Vacuum-formed body shell with a painted livery, rasterised straight in the shell's (y, girth) space.
Girths are measured in mm along the section from the centre line, negative towards the sill."""
import math
from dataclasses import dataclass

import numpy as np

import geometry as g
import materials

GIRTH = 150.0  # texture height in mm for one half
MARGIN = 2.0  # mm of it past the centre line
CORNER = 1.2  # mm from a crease to where its rounding starts
CORNER_ROWS = 3  # quads around a crease
ROW = 1.8  # mm, height of the quads between two creases
COLUMN = 1.4  # mm between two cross-sections
KEEP = 0.25  # share of the triangles left once the flat panels are merged
BEVEL = 2.0  # mm, width of a recess's wall when it is not deeper than that

TEX_W, TEX_H = 4096, 2048  # two halves stacked
SUPERSAMPLE = 2


@dataclass
class Label:
    text: str
    center: tuple  # y, then mm from the sill, or negative from the centre line; None: on the centre line
    extent: tuple  # length, height in mm
    color: np.ndarray
    outline: np.ndarray = None
    tilt: float = 0  # degrees
    rightCenter: tuple = None  # on the car's right side, where the reading direction is reversed
    quarterTurn: bool = False


@dataclass
class Recess:
    polygon: list  # (y, line)
    depth: float  # mm
    ramp: bool = False  # deepens from the front of the polygon to its back, as an air scoop


@dataclass
class Bulge:
    center: tuple  # x, y in mm; x < 0: on the car's right side
    radius: tuple
    height: float


class Shell:
    def __init__(self, creases, shapes, labels, recesses=(), bulges=(), decals=()):
        """creases: line number -> its (y, x, z) points from front to rear, from the sill (0) to the centre line (6).
        The panels between them are flat, and the shell is cut where the creases end.
        shapes: the base colour, then (colour, polygon in (y, line) space).
        decals: (colour, polygon in (y, mm from the centre line, positive on the left)), over the shapes and not mirrored."""
        self.numbers = np.array(list(creases), float)
        self.creases = [np.array(points, float) for points in creases.values()]
        self.frontTrim = np.array([c[0, 0] for c in self.creases])
        self.rearTrim = np.array([c[-1, 0] for c in self.creases])
        self.y0, self.y1 = self.frontTrim.min(), self.rearTrim.max()
        longest = np.max([self.spans(y) for y in np.arange(self.y0, self.y1, 4)], axis=0)
        self.rows = np.ceil(longest / ROW).astype(int)  # quads between two creases
        self.shapes, self.labels, self.recesses, self.bulges, self.decals = shapes, labels, recesses, bulges, decals

    def feature_lines(self, y):
        """(x, z) of every crease at y; the folds across the car have a 1.5 mm radius."""
        window = y + np.array([-1.5, -0.75, 0, 0.75, 1.5])
        return np.array([[np.interp(window, c[:, 0], c[:, k]).mean() for k in (1, 2)] for c in self.creases])

    def spans(self, y):
        return np.linalg.norm(np.diff(self.feature_lines(y), axis=0), axis=1)

    def cross_section(self, y):
        """Half section at y, creases rounded: points, girth and line number of each point."""
        lines = self.feature_lines(y)
        spans = self.spans(y)
        points, numbers = [lines[0]], [self.numbers[0]]
        start = 0.0  # where the previous corner ends, as a fraction of the current span
        for i, span in enumerate(spans):
            last = i == len(spans) - 1
            corner = 0 if last else min(CORNER, span * 0.45, spans[i + 1] * 0.45)
            end = 1 - corner / max(span, 1e-6)
            for t in np.linspace(start, end, self.rows[i] + 1)[1:]:
                points.append(lines[i] + (lines[i + 1] - lines[i]) * t)
                numbers.append(self.numbers[i] + (self.numbers[i + 1] - self.numbers[i]) * t)
            if last:
                break
            start = corner / max(spans[i + 1], 1e-6)
            a, b, c = points[-1], lines[i + 1], lines[i + 1] + (lines[i + 2] - lines[i + 1]) * start
            na, nb = numbers[-1], self.numbers[i + 1]
            nc = nb + (self.numbers[i + 2] - nb) * start
            for t in np.linspace(0, 1, CORNER_ROWS + 1)[1:]:
                points.append(a * (1 - t) ** 2 + b * 2 * t * (1 - t) + c * t * t)
                numbers.append(na * (1 - t) ** 2 + nb * 2 * t * (1 - t) + nc * t * t)
        points = np.array(points)
        girth = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))])
        return points, girth - girth[-1], np.array(numbers)

    def girth_at(self, y, number):
        """Numbers above 6 are on the other half, so that a polygon can cross the centre line."""
        _, girth, numbers = self.cross_section(y)
        return np.interp(number, np.append(numbers, 12 - numbers[-2::-1]), np.append(girth, -girth[-2::-1]))

    def trimmed_ends(self, trim):
        """y where each row of the mesh is cut; a row's line number changes a little with y, hence the iterations."""
        ends = np.interp(self.cross_section(0)[2], self.numbers, trim)
        for _ in range(4):
            ends = np.array([np.interp(self.cross_section(y)[2][i], self.numbers, trim) for i, y in enumerate(ends)])
        return ends

    def surface(self, y, side):
        """The section's points with the recesses pressed in and the bulges pushed out, and its girth."""
        points, girth, _ = self.cross_section(y)
        tangent = np.gradient(points, axis=0)
        tangent /= np.maximum(np.linalg.norm(tangent, axis=1), 1e-9)[:, None]
        outward = np.stack([tangent[:, 1], -tangent[:, 0]], 1)
        for recess, polygon in zip(self.recesses, self.recessOutlines):
            ys = [p[0] for p in recess.polygon]
            depth = recess.depth * ((y - min(ys)) / (max(ys) - min(ys)) if recess.ramp else 1)
            wall = np.clip(_depth_inside(polygon, y, girth) / max(BEVEL, recess.depth), 0, 1)
            points = points - outward * (depth * wall * wall * (3 - 2 * wall))[:, None]
        for bulge in self.bulges:
            if bulge.center[0] * side > 0:
                r = (points[:, 0] * side - bulge.center[0]) ** 2 / bulge.radius[0] ** 2 + (y - bulge.center[1]) ** 2 / bulge.radius[1] ** 2
                points[:, 1] += bulge.height * np.clip(1 - r * r, 0, 1)
        return points, girth

    def paint(self, folder):
        """Rasterises the livery and creates the BodyPaint material."""
        Y0, Y1 = self.y0, self.y1
        w, h = TEX_W * SUPERSAMPLE, TEX_H * SUPERSAMPLE // 2
        ys = Y0 + (np.arange(w) + 0.5) / w * (Y1 - Y0)
        girths = (np.arange(h) + 0.5) / h * GIRTH + MARGIN - GIRTH
        knots = np.linspace(Y0, Y1, 200)
        columns = np.array([np.interp(girths, *self.cross_section(k)[1:]) for k in knots])  # [knot][texel row]
        k = np.clip((ys - Y0) / (Y1 - Y0) * (len(knots) - 1), 0, len(knots) - 1.001)
        i, t = k.astype(int), (k % 1).astype(np.float32)
        lineParam = (columns[i] * (1 - t)[:, None] + columns[i + 1] * t[:, None]).T.astype(np.float32)
        yGrid = np.broadcast_to(ys.astype(np.float32), lineParam.shape)

        base = np.empty((h, w, 3), np.float32)
        base[:] = self.shapes[0]
        for color, polygon in self.shapes[1:]:
            _fill(base, color, polygon, yGrid, lineParam)

        sill = [self.girth_at(knot, 0) for knot in knots]
        girthGrid = np.broadcast_to(girths.astype(np.float32)[:, None], lineParam.shape)
        halves = []
        for flip in (1, -1):
            half = base.copy()
            for color, polygon in self.decals:
                _fill(half, color, polygon, yGrid, girthGrid * -flip)
            for label in self.labels:
                center = label.rightCenter if flip < 0 and label.rightCenter else label.center
                fromSill = center[1] is not None and center[1] >= 0
                middle = center[0], lambda y: (center[1] or 0) + (np.interp(y, knots, sill) if fromSill else 0)
                if label.outline is not None:
                    _stamp(half, (Y0, Y1), label, middle, label.outline, label.extent[1] * 0.13, flip)
                _stamp(half, (Y0, Y1), label, middle, label.color, 0, flip)
            halves.append(half)
        full = np.concatenate(halves)
        s = SUPERSAMPLE
        full = full.reshape(full.shape[0] // s, s, full.shape[1] // s, s, 3).mean((1, 3))
        display = np.where(full <= 0.0031308, full * 12.92, 1.055 * np.maximum(full, 1e-9) ** (1 / 2.4) - 0.055)
        image = materials.save_image("body_livery", display, folder)
        materials.add("BodyPaint", roughness=0.3, colorMap=image, coat=0.6)

    def build(self):
        self.recessOutlines = [[(y, self.girth_at(y, number)) for y, number in _subdivided(recess.polygon)]
                               for recess in self.recesses]
        front, rear = self.trimmed_ends(self.frontTrim), self.trimmed_ends(self.rearTrim)
        columns = np.linspace(self.y0, self.y1, round((self.y1 - self.y0) / COLUMN) + 1)
        for side, vOffset in ((1, 0.0), (-1, 0.5)):
            sections = {}
            grid, uv = [], []
            for column in columns:
                row, rowUV = [], []
                for i, y in enumerate(np.clip(column, front, rear)):
                    if y not in sections:
                        sections[y] = self.surface(y, side)
                    points, girth = sections[y]
                    row.append((side * points[i][0], y, points[i][1]))
                    rowUV.append(((y - self.y0) / (self.y1 - self.y0), vOffset + ((girth[i] - MARGIN) / GIRTH + 1) / 2))
                grid.append(row[::-side])
                uv.append(rowUV[::-side])
            g.sheet("Shell", "BodyPaint", grid, 0.8, uv, KEEP, seam=0 if side > 0 else -1)


def _subdivided(polygon, steps=8):
    """The sides of a polygon in (y, line) space are curves on the shell."""
    return [(a[0] + (b[0] - a[0]) * k / steps, a[1] + (b[1] - a[1]) * k / steps)
            for a, b in zip(polygon, polygon[1:] + polygon[:1]) for k in range(steps)]


def _depth_inside(polygon, y, girth):
    """Distance in mm from the points (y, girth[i]) to the polygon's outline, 0 outside."""
    a = np.array(polygon)
    edge = np.roll(a, -1, axis=0) - a
    p = np.stack([np.full_like(girth, y), girth], 1)[:, None] - a
    t = np.clip((p * edge).sum(2) / np.maximum((edge ** 2).sum(1), 1e-9), 0, 1)
    distance = np.linalg.norm(p - edge * t[..., None], axis=2).min(1)
    return distance * _inside(polygon, np.full_like(girth, y), girth)


def _fill(image, color, polygon, y, r):
    """Paints the polygon of (y, r) space; y is the same all along a column of the image."""
    ends = [p[0] for p in polygon]
    columns = slice(*np.searchsorted(y[0], (min(ends), max(ends))))
    image[:, columns][_inside(polygon, y[:, columns], r[:, columns])] = color


def _inside(polygon, y, r):
    result = np.zeros(y.shape, bool)
    for (y0, r0), (y1, r1) in zip(polygon, polygon[1:] + polygon[:1]):
        if r0 == r1:
            continue
        crosses = (r0 > r) != (r1 > r)
        result ^= crosses & (y < (y1 - y0) * (r - r0) / (r1 - r0) + y0)
    return result


def _stamp(image, span, label, center, color, grow, flip):
    """Rasterises text fitted to label.extent; flip mirrors it along y so that both sides of the car read correctly.
    center: y, and the girth there as a function of y."""
    mesh = g._curve_to_bmesh(g.text_curve(label.text, 1.0, shear=0.22, bold=0.028 + grow / label.extent[1] * 0.72))
    plain = g._curve_to_bmesh(g.text_curve(label.text, 1.0, shear=0.22, bold=0.028))
    xs, ys = zip(*(v.co[:2] for v in plain.verts))
    plain.free()
    scale = np.array([label.extent[0] / (max(xs) - min(xs)), label.extent[1] / (max(ys) - min(ys))])
    middle = np.array([max(xs) + min(xs), max(ys) + min(ys)]) / 2
    h, w = image.shape[:2]
    a = math.radians(label.tilt)
    sx, sy = w / (span[1] - span[0]), h / GIRTH
    for face in mesh.faces:
        u, v = ((np.array([v.co[:2] for v in face.verts]) - middle) * scale).T
        along, across = u * math.cos(a) - v * math.sin(a), u * math.sin(a) + v * math.cos(a)
        if label.quarterTurn:
            along, across = v * flip, -u * flip
        elif label.center[1] is None:  # lengthwise on the centre line: the halves share one text
            along, across = along * flip, across * flip
        y = center[0] + along * flip
        px, py = (y - span[0]) * sx, (center[1](y) + across + GIRTH - MARGIN) * sy
        for i in range(1, len(px) - 1):
            _triangle(image, (px[0], py[0]), (px[i], py[i]), (px[i + 1], py[i + 1]), color)
    mesh.free()


def _triangle(image, a, b, c, color):
    h, w = image.shape[:2]
    x0, x1 = max(int(min(a[0], b[0], c[0])), 0), min(int(max(a[0], b[0], c[0])) + 2, w)
    y0, y1 = max(int(min(a[1], b[1], c[1])), 0), min(int(max(a[1], b[1], c[1])) + 2, h)
    if x0 >= x1 or y0 >= y1:
        return
    py, px = np.mgrid[y0:y1, x0:x1] + 0.5
    e = [(q[0] - p[0]) * (py - p[1]) - (q[1] - p[1]) * (px - p[0]) for p, q in ((a, b), (b, c), (c, a))]
    mask = (e[0] >= 0) & (e[1] >= 0) & (e[2] >= 0) | (e[0] <= 0) & (e[1] <= 0) & (e[2] <= 0)
    image[y0:y1, x0:x1][mask] = color
