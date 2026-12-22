"""Vacuum-formed body shell with a painted livery, rasterised straight in the shell's (y, girth) space."""
import math
from dataclasses import dataclass

import numpy as np

import geometry as g
import materials

GIRTH = 150.0  # texture height in mm for one half
ROWS_PER_SPAN = 6

TEX_W, TEX_H = 4096, 2048  # two halves stacked
SUPERSAMPLE = 2


@dataclass
class Label:
    text: str
    center: tuple  # y, girth in mm; girth None: on the centre line
    extent: tuple  # length, height in mm
    color: np.ndarray
    outline: np.ndarray = None
    tilt: float = 0  # degrees
    rightCenter: tuple = None  # on the car's right side, where the reading direction is reversed
    quarterTurn: bool = False


class Shell:
    def __init__(self, sections, rearTrim, shapes, labels, frontTrim=None):
        """sections: y -> (x, z) of the half section's feature lines, from the sill to the centre line.
        Trims: y where each feature line ends. shapes: the base colour, then (colour, polygon in (y, line) space)."""
        self.ys = np.array(list(sections), float)
        self.lines = np.array(list(sections.values()), float)  # [section][line][x z]
        self.y0, self.y1 = self.ys[0], self.ys[-1]
        self.rearTrim = rearTrim
        self.frontTrim = frontTrim or [self.y0] * len(rearTrim)
        self.shapes, self.labels = shapes, labels

    def feature_lines(self, y):
        """(x, z) of every line at y. Panels are flat between sections, creases have a 6 mm radius."""
        window = np.clip(y + np.array([-6, -3, 0, 3, 6]), self.y0, self.y1)
        return np.array([[np.interp(window, self.ys, self.lines[:, l, c]).mean() for c in range(2)]
                         for l in range(self.lines.shape[1])])

    def cross_section(self, y):
        """Rounded half section at y: points, girth from the sill, and feature-line parameter of each point."""
        lines = self.feature_lines(y)
        points, params = [], []
        for i in range(len(lines) - 1):
            a, b = lines[i], lines[i + 1]
            for k in range(ROWS_PER_SPAN):
                t = k / ROWS_PER_SPAN
                points.append(a + (b - a) * t)
                params.append(i + t)
        points.append(lines[-1])
        params.append(len(lines) - 1.0)
        points = np.array(points)
        sill, top = points[0].copy(), points[-1].copy()
        for _ in range(2):  # soft vacuum-formed corners
            points[1:-1] = points[:-2] * 0.25 + points[1:-1] * 0.5 + points[2:] * 0.25
            points[0], points[-1] = sill, (0, points[-2][1])
        girth = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))])
        return points, girth, np.array(params)

    def paint(self, folder):
        """Rasterises the livery and creates the BodyPaint material."""
        Y0, Y1 = self.y0, self.y1
        w, h = TEX_W * SUPERSAMPLE, TEX_H * SUPERSAMPLE // 2
        ys = Y0 + (np.arange(w) + 0.5) / w * (Y1 - Y0)
        girths = (np.arange(h) + 0.5) / h * GIRTH
        knots = np.linspace(Y0, Y1, 200)
        columns = np.array([np.interp(girths, *self.cross_section(k)[1:]) for k in knots])  # [knot][texel row]
        k = np.clip((ys - Y0) / (Y1 - Y0) * (len(knots) - 1), 0, len(knots) - 1.001)
        i, t = k.astype(int), (k % 1).astype(np.float32)
        lineParam = (columns[i] * (1 - t)[:, None] + columns[i + 1] * t[:, None]).T.astype(np.float32)
        yGrid = np.broadcast_to(ys.astype(np.float32), lineParam.shape)

        base = np.empty((h, w, 3), np.float32)
        base[:] = self.shapes[0]
        for color, polygon in self.shapes[1:]:
            base[_inside(polygon, yGrid, lineParam)] = color

        halves = []
        for flip in (1, -1):
            half = base.copy()
            for label in self.labels:
                center = label.rightCenter if flip < 0 and label.rightCenter else label.center
                if center[1] is None:
                    center = (center[0], self.cross_section(center[0])[1][-1])
                if label.outline is not None:
                    _stamp(half, (Y0, Y1), label, center, label.outline, label.extent[1] * 0.13, flip)
                _stamp(half, (Y0, Y1), label, center, label.color, 0, flip)
            halves.append(half)
        full = np.concatenate(halves)
        s = SUPERSAMPLE
        full = full.reshape(full.shape[0] // s, s, full.shape[1] // s, s, 3).mean((1, 3))
        display = np.where(full <= 0.0031308, full * 12.92, 1.055 * np.maximum(full, 1e-9) ** (1 / 2.4) - 0.055)
        image = materials.save_image("body_livery", display, folder)
        materials.add("BodyPaint", roughness=0.3, colorMap=image, coat=0.6)

    def build(self):
        count = 86
        params = self.cross_section(0)[2]
        lines = range(len(self.rearTrim))
        rear, front = np.interp(params, lines, self.rearTrim), np.interp(params, lines, self.frontTrim)
        sections = {}
        for side, vOffset in ((1, 0.0), (-1, 0.5)):
            grid, uv = [], []
            for t in np.linspace(0, 1, count):
                row, rowUV = [], []
                for i, (start, end) in enumerate(zip(front, rear)):
                    y = start + (end - start) * t
                    key = round(y, 2)
                    if key not in sections:
                        sections[key] = self.cross_section(key)
                    points, girth, _ = sections[key]
                    row.append((side * points[i][0], y, points[i][1]))
                    rowUV.append(((y - self.y0) / (self.y1 - self.y0), vOffset + girth[i] / GIRTH / 2))
                grid.append(row[::-side])
                uv.append(rowUV[::-side])
            g.sheet("Shell", "BodyPaint", grid, 0.8, uv)


def _inside(polygon, y, r):
    result = np.zeros(y.shape, bool)
    for (y0, r0), (y1, r1) in zip(polygon, polygon[1:] + polygon[:1]):
        if r0 == r1:
            continue
        crosses = (r0 > r) != (r1 > r)
        result ^= crosses & (y < (y1 - y0) * (r - r0) / (r1 - r0) + y0)
    return result


def _stamp(image, span, label, center, color, grow, flip):
    """Rasterises text fitted to label.extent; flip mirrors it along y so that both sides of the car read correctly."""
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
        px = (center[0] + along * flip - span[0]) * sx
        py = (center[1] + across) * sy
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
