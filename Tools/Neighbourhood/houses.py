# Three types of suburban house, assembled from the same walls, windows, doors and roofs.
# Local frame: the front looks along +Z and stands on z = 0, the house extends to -Z, x is centred.
import math
import numpy as np
from gltf import Mesh, UP, vec

LAP = 0.16          # exposed height of a siding board
BASE = 0.30         # top of the foundation


def wall(m, material, origin, along, width, top, openings=(), style="lap"):
    """A wall from origin, going right as seen from outside. top(x): its height there, concave (a gable).
    openings: (x0, x1, y0, y1) left out of it."""
    origin, along = np.asarray(origin, float), np.asarray(along, float)
    out = np.cross(along, UP)
    xs = np.linspace(0, width, 257)
    heights = np.array([top(x) for x in xs])
    peak = heights.max()

    def span(y):                            # where the wall is at least that high
        inside = xs[heights >= y - 1e-6]
        return (inside[0], inside[-1]) if len(inside) else (xs[heights.argmax()],) * 2

    cuts = {0.0, peak, heights[0], heights[-1]} | {y for o in openings for y in o[2:]}
    if style == "lap":
        cuts |= set(np.arange(0, peak, LAP))
    cuts = sorted(y for y in cuts if 0 <= y <= peak)

    def point(x, y, depth):
        return origin + along * x + UP * y + out * depth

    for y0, y1 in zip(cuts, cuts[1:]):
        if y1 - y0 < 1e-4:
            continue
        a0, b0 = span(y0)
        a1, b1 = span(y1)
        d0 = d1 = 0.0
        if style == "lap":                  # each board leans out over the one below
            f = (y0 / LAP) % 1
            f = 0 if f > 0.999 else f
            d0, d1 = 0.018 * (1 - f), 0.018 * (1 - f - (y1 - y0) / LAP)
        holes = sorted((o[0], o[1]) for o in openings if o[2] < y1 - 1e-4 and o[3] > y0 + 1e-4)
        edges = [(a0, a1)] + [(x, x) for h in holes for x in h] + [(b0, b1)]
        for (l0, l1), (r0, r1) in zip(edges[::2], edges[1::2]):
            if r0 - l0 < 1e-4 and r1 - l1 < 1e-4:
                continue
            m.face(material, [point(l0, y0, d0), point(r0, y0, d0), point(r1, y1, d1), point(l1, y1, d1)], grain=along)
            if style == "lap" and d0 > 0.017:
                m.face(material, [point(l0, y0, 0), point(r0, y0, 0), point(r0, y0, d0), point(l0, y0, d0)])
    if style == "batten":
        for x in np.arange(0.2, width, 0.40):
            stops = sorted((o[2], o[3]) for o in openings if o[0] - 0.03 < x < o[1] + 0.03)
            y = 0.0
            for low, high in stops + [(top(x), None)]:
                if low - y > 0.05:
                    with frame(m, origin, along):
                        m.box(material, (x - 0.022, y, 0), (x + 0.022, low, 0.022), skip="z")
                y = high


def frame(m, origin, along):
    """Local axes of a wall: x along it, y up, z out."""
    return m.at(*origin, yaw=math.atan2(-along[2], along[0]))


def lit_pane(m, x, y, w, h, glass):
    """A window with the lamps on behind it, one even glow per face: a texture would light the scene from its dark texels too."""
    def strip(material, u0, u1, v0, v1):
        m.face(material, [(x + w * u0, y + h * v0, -0.03), (x + w * u1, y + h * v0, -0.03), (x + w * u1, y + h * v1, -0.03), (x + w * u0, y + h * v1, -0.03)])

    if glass == "blinds_lit":
        down, slats = 0.27, 10
        strip("room_lit_low", 0, 1, 0, down)
        for i in range(slats * 2):
            strip(("blind_lit", "blind_lit_gap")[i % 2], 0, 1, down + (1 - down) * i / (slats * 2), down + (1 - down) * (i + 1) / (slats * 2))
        return
    drape, folds = 0.273, 6
    strip("room_lit_low", drape, 1 - drape, 0, 0.5)     # the step hides behind the middle rail
    strip("room_lit", drape, 1 - drape, 0.5, 1)
    for left in (0, 1 - drape):
        for i in range(folds * 2):
            strip(("curtain_lit", "curtain_lit_fold")[i % 2], left + drape * i / (folds * 2), left + drape * (i + 1) / (folds * 2), 0, 1)


def window(m, x, y, w, h, glass="curtains", trim="paint_white", panes=(2, 2), shutters=None):
    if glass.endswith("_lit"):
        lit_pane(m, x, y, w, h, glass)
    else:
        m.face(glass, [(x, y, -0.03), (x + w, y, -0.03), (x + w, y + h, -0.03), (x, y + h, -0.03)], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
    t = 0.09
    m.box(trim, (x - t, y - 0.03, -0.06), (x, y + h + t, 0.045))
    m.box(trim, (x + w, y - 0.03, -0.06), (x + w + t, y + h + t, 0.045))
    m.box(trim, (x, y + h, -0.06), (x + w, y + h + t, 0.045))
    m.box(trim, (x - t - 0.04, y + h + t, -0.02), (x + w + t + 0.04, y + h + t + 0.035, 0.075))
    m.box(trim, (x - t - 0.03, y - 0.07, -0.06), (x + w + t + 0.03, y, 0.085))
    m.box(trim, (x, y + h / 2 - 0.025, -0.045), (x + w, y + h / 2 + 0.025, 0.01))
    for i in range(1, panes[0]):
        c = x + w * i / panes[0]
        m.box(trim, (c - 0.012, y, -0.04), (c + 0.012, y + h, -0.005))
    for i in range(1, panes[1] * 2):
        c = y + h * i / (panes[1] * 2)
        m.box(trim, (x, c - 0.010, -0.04), (x + w, c + 0.010, -0.007))
    if shutters:
        s = w * 0.27 + 0.08
        for left in (x - t - s - 0.02, x + w + t + 0.02):
            m.box(shutters, (left, y - 0.02, 0.018), (left + s, y + h + 0.05, 0.05))
            for i in range(int(h / 0.065)):
                low = y + 0.05 + i * 0.065
                if low + 0.05 < y + h - 0.03 and abs(low - y - h / 2) > 0.05:
                    m.face(shutters, [(left + 0.045, low, 0.066), (left + s - 0.045, low, 0.066), (left + s - 0.045, low + 0.05, 0.051), (left + 0.045, low + 0.05, 0.051)])


def door(m, x, y, color, w=0.95, h=2.08, trim="paint_white"):
    t = 0.11
    m.box(trim, (x - t, y, -0.06), (x, y + h + t, 0.05))
    m.box(trim, (x + w, y, -0.06), (x + w + t, y + h + t, 0.05))
    m.box(trim, (x, y + h, -0.06), (x + w, y + h + t, 0.05))
    m.box(color, (x, y, -0.06), (x + w, y + h, -0.03))
    for col in (0, 1):
        for low, high in ((0.15, 0.75), (0.88, 1.42)):
            left = x + 0.10 + col * (w / 2 - 0.05)
            m.box(color, (left, y + low, -0.03), (left + w / 2 - 0.15, y + high, -0.016))
    m.face("glass", [(x + 0.12, y + 1.55, -0.028), (x + w - 0.12, y + 1.55, -0.028), (x + w - 0.12, y + 1.93, -0.028), (x + 0.12, y + 1.93, -0.028)])
    m.sphere("chrome", (x + w - 0.08, y + 1.0, 0.012), 0.032, 10)
    m.box("wood_dark", (x - 0.02, y - 0.03, -0.06), (x + w + 0.02, y, 0.08))


def porch_lamp(m, x, y):
    m.box("iron", (x - 0.05, y - 0.08, 0.02), (x + 0.05, y + 0.08, 0.045))
    m.beam("iron", (x, y + 0.05, 0.04), (x, y + 0.05, 0.14), 0.018)
    m.box("lamp", (x - 0.045, y - 0.12, 0.095), (x + 0.045, y + 0.03, 0.185))
    m.box("iron", (x - 0.06, y + 0.03, 0.08), (x + 0.06, y + 0.055, 0.20))


def garage_door(m, x, y, w, h=2.15, color="paint_white", trim="paint_white"):
    m.box(trim, (x - 0.12, y, -0.1), (x, y + h + 0.12, 0.045))
    m.box(trim, (x + w, y, -0.1), (x + w + 0.12, y + h + 0.12, 0.045))
    m.box(trim, (x, y + h, -0.1), (x + w, y + h + 0.12, 0.045))
    rows, cols = 4, max(2, round(w / 0.62))
    for r in range(rows):
        low, high = y + h * r / rows + 0.006, y + h * (r + 1) / rows - 0.006
        m.box(color, (x, low, -0.11), (x + w, high, -0.07), skip="z")
        for c in range(cols):
            l, k = x + w * c / cols + 0.06, x + w * (c + 1) / cols - 0.06
            if r == rows - 1:
                m.box("glass", (l, low + 0.10, -0.07), (k, high - 0.10, -0.064), skip="z")
            else:
                m.box(color, (l, low + 0.09, -0.07), (k, high - 0.09, -0.058), skip="z")
    m.box("chrome", (x + w / 2 - 0.08, y + 0.32, -0.06), (x + w / 2 + 0.08, y + 0.35, -0.02))


def gable_roof(m, material, x0, x1, z0, z1, eave, pitch, axis, trim, over=0.45, gutters=True):
    """axis: the direction of the ridge. eave: height of the walls."""
    if axis == "z":                         # same roof, turned: x' = z, z' = -x
        with m.at(yaw=-math.pi / 2):
            gable_roof(m, material, z0, z1, -x1, -x0, eave, pitch, "x", trim, over, gutters)
        return
    zm, half, thick = (z0 + z1) / 2, (z1 - z0) / 2, 0.13
    ridge, low = eave + half * pitch, eave - over * pitch
    l, r = x0 - over * 0.8, x1 + over * 0.8
    for side in (1, -1):
        edge = zm + side * (half + over)
        top = [(l, low + thick, edge), (r, low + thick, edge), (r, ridge + thick, zm), (l, ridge + thick, zm)]
        under = [(l, low, edge), (r, low, edge), (r, ridge, zm), (l, ridge, zm)]
        m.face(material, top if side > 0 else top[::-1])
        m.face(trim, under[::-1] if side > 0 else under)
        m.box(trim, (l, low - 0.06, edge), (r, low + thick, edge + side * 0.025))
        for x in (l, r):                    # barge boards
            m.beam(trim, (x, low + 0.02, edge), (x, ridge + 0.02, zm), 0.035, 0.22)
        if gutters:
            m.box("paint_white", (l, low + 0.02, edge + side * 0.03), (r, low + 0.12, edge + side * 0.13))
            m.tube("paint_white", [(x1 - 0.12, low + 0.04, edge + side * 0.08), (x1 - 0.12, low - 0.15, edge), (x1 - 0.12, low - 0.35, zm + side * (half + 0.07)),
                                   (x1 - 0.12, 0.12, zm + side * (half + 0.07)), (x1 - 0.12, 0.06, zm + side * (half + 0.35))], 0.036, 8)
    m.beam(material, (l, ridge + thick, zm), (r, ridge + thick, zm), 0.22, 0.05)


def hip_roof(m, material, x0, x1, z0, z1, eave, pitch, trim, over=0.5):
    x0, x1, z0, z1 = x0 - over, x1 + over, z0 - over, z1 + over
    half = (z1 - z0) / 2
    low, ridge, zm, inset = eave - 0.05, eave + half * pitch, (z0 + z1) / 2, min(half, (x1 - x0) / 2 - 0.05)
    a, b, y = (x0 + inset, ridge, zm), (x1 - inset, ridge, zm), low + 0.14
    m.face(material, [(x0, y, z1), (x1, y, z1), b, a])
    m.face(material, [(x1, y, z0), (x0, y, z0), a, b])
    m.face(material, [(x1, y, z1), (x1, y, z0), b])
    m.face(material, [(x0, y, z0), (x0, y, z1), a])
    m.box(trim, (x0, low, z0), (x1, y - 0.002, z1))
    for corner, top in (((x0, y, z1), a), ((x0, y, z0), a), ((x1, y, z1), b), ((x1, y, z0), b), (a, b)):
        m.beam(material, corner, top, 0.2, 0.05)
    for z, s in ((z1, 1), (z0, -1)):
        m.box("paint_white", (x0, low + 0.04, z), (x1, low + 0.14, z + s * 0.10))


class House:
    def __init__(self, name, siding, trim, roof, accent, style="lap"):
        self.m = Mesh(name)
        self.siding, self.trim, self.roof, self.accent, self.style = siding, trim, roof, accent, style
        self.footprint = []                 # (x0, x1, z0, z1) in the house's frame
        self.evening = np.random.default_rng(sum(map(ord, name)))

    def lit(self):
        """Somebody is home behind half of the windows."""
        return "_lit" if self.evening.random() < 0.5 else ""

    def block(self, x0, x1, z0, z1, height, axis="x", pitch=0.42, kind="gable", openings=None, siding=None, style=None, over=0.45, skirt=0.0):
        """Four walls and a roof. openings: wall name (front, back, left, right) -> list of
        (kind, x, y, width, height), x from the wall's left as seen from outside."""
        m, siding, style = self.m, siding or self.siding, style or self.style
        self.footprint.append((x0, x1, z0, z1))
        walls = {"front": ((x0, BASE, z1), vec(1, 0, 0), x1 - x0), "back": ((x1, BASE, z0), vec(-1, 0, 0), x1 - x0),
                 "right": ((x1, BASE, z1), vec(0, 0, -1), z1 - z0), "left": ((x0, BASE, z0), vec(0, 0, 1), z1 - z0)}
        gables = () if kind == "hip" else (("left", "right") if axis == "x" else ("front", "back"))
        for name, (origin, along, width) in walls.items():
            holes = (openings or {}).get(name, [])
            rise = pitch if name in gables else 0.0
            top = lambda x, w=width, r=rise: height + min(x, w - x) * r
            cut = [(o[1], o[1] + o[3], o[2], o[2] + o[4]) for o in holes]
            wall(m, siding, origin, along, width, top, cut, style)
            with frame(m, origin, along):
                x = -0.03                   # the foundation, open at the garage door
                for l, r in sorted((hole[1], hole[1] + hole[3]) for hole in holes if hole[0] == "garage") + [(width + 0.03, 0)]:
                    m.box("concrete", (x, -BASE - 0.4, -0.2), (l, 0.0, 0.03), skip="yz")
                    x = r
                for x in (0, width):
                    m.box(self.trim, (x - 0.05, 0, -0.05), (x + 0.05, top(x), 0.032), skip="yYz")
                if skirt:                   # brick up to the sills
                    x = 0.0
                    for l, r in sorted((c[0] - 0.12, c[1] + 0.12) for c in cut if c[2] < skirt) + [(width, width)]:
                        if l - x > 0.05:
                            m.box("brick", (x, 0, 0), (l, skirt, 0.07), skip="yz", grain=(1, 0, 0))
                            m.box("concrete", (x, skirt, 0), (l, skirt + 0.05, 0.10), skip="z")
                        x = r
                if rise and height + width * rise / 2 > height + 1.0:   # attic vent
                    c, y = width / 2, height + width * rise / 2 - 0.85
                    m.box(self.trim, (c - 0.25, y - 0.05, 0.0), (c + 0.25, y + 0.5, 0.035))
                    for i in range(6):
                        m.box(self.trim, (c - 0.2, y + 0.02 + i * 0.07, 0.03), (c + 0.2, y + 0.055 + i * 0.07, 0.055))
                for what, x, y, w, h in holes:
                    if what == "door":
                        door(m, x, y, self.accent, w, h, self.trim)
                        porch_lamp(m, x + w + 0.33, y + 1.75)
                    elif what == "garage":
                        garage_door(m, x, y - BASE + 0.005, w, h + BASE - 0.005, self.trim, self.trim)
                    elif what == "slider":
                        window(m, x, y, w, h, "curtains" + self.lit(), self.trim, (2, 1))
                    else:
                        window(m, x, y, w, h, ("blinds" if (round(x * 7) + round(y)) % 3 == 0 else "curtains") + self.lit(), self.trim,
                               (max(2, round(w / 0.55)), 1), self.accent if what == "shutters" else None)
        if kind == "hip":
            hip_roof(m, self.roof, x0, x1, z0, z1, BASE + height, pitch, self.trim, over)
        else:
            gable_roof(m, self.roof, x0, x1, z0, z1, BASE + height, pitch, axis, self.trim, over)

    def steps(self, x, z, w=1.7, depth=1.3):
        m = self.m
        m.box("concrete", (x - w / 2, -0.4, z), (x + w / 2, BASE - 0.02, z + depth))
        m.box("concrete", (x - w / 2, -0.4, z + depth), (x + w / 2, BASE / 2, z + depth + 0.32))
        m.box("rubber", (x - 0.38, BASE - 0.02, z + 0.12), (x + 0.38, BASE - 0.005, z + 0.62))

    def railing(self, a, b, height=0.85):
        m, a, b = self.m, np.asarray(a, float), np.asarray(b, float)
        for y in (0.10, height):
            m.beam(self.trim, a + UP * y, b + UP * y, 0.07, 0.05)
        count = max(2, int(np.linalg.norm(b - a) / 0.12))
        for i in range(count + 1):
            p = a + (b - a) * i / count
            post = i in (0, count)
            m.beam(self.trim, p, p + UP * (height + 0.08 if post else height), 0.09 if post else 0.032)

    def column(self, x, z, y0, y1, r=0.10):
        with self.m.at(x, y0, z):
            h = y1 - y0
            self.m.box(self.trim, (-r * 1.5, 0, -r * 1.5), (r * 1.5, 0.12, r * 1.5))
            self.m.lathe(self.trim, [(r * 1.3, 0.12), (r * 1.3, 0.16), (r, 0.20), (r * 1.03, h * 0.4), (r * 0.85, h - 0.18), (r * 1.2, h - 0.12)], 16)
            self.m.box(self.trim, (-r * 1.4, h - 0.12, -r * 1.4), (r * 1.4, h, r * 1.4))

    def chimney(self, x, z, top, w=0.95, d=0.62):
        m = self.m
        m.box("brick", (x - w / 2, 0, z - d / 2), (x + w / 2, top, z + d / 2), grain=(1, 0, 0))
        m.box("concrete", (x - w / 2 - 0.07, top, z - d / 2 - 0.07), (x + w / 2 + 0.07, top + 0.10, z + d / 2 + 0.07))
        for dx in (-0.2, 0.2):
            m.cylinder("paint_clay", (x + dx, top + 0.1, z), 0.11, 0.32, 12)

    def roof_bits(self, spots, antenna):
        """Vent pipes and hoods through the roof, spots: (x, z, height there); an old aerial."""
        m = self.m
        for k, (x, z, y) in enumerate(spots):
            if k % 2:
                m.box("steel", (x - 0.20, y - 0.10, z - 0.20), (x + 0.20, y + 0.14, z + 0.20))
                m.box("steel", (x - 0.24, y + 0.14, z - 0.24), (x + 0.24, y + 0.17, z + 0.24))
            else:
                m.cylinder("plastic_white", (x, y - 0.12, z), 0.045, 0.46, 10)
                m.lathe_at("rubber", (x, y - 0.02, z), [(0.13, -0.05), (0.06, 0.05), (0.046, 0.09)], 12)
        x, z, y = antenna
        m.tube("steel", [(x, y, z), (x, y + 1.7, z)], 0.016, 6)
        m.tube("steel", [(x - 0.55, y + 1.62, z), (x + 0.55, y + 1.62, z)], 0.010, 5)
        for k in range(7):
            half = 0.52 - 0.045 * k
            m.tube("steel", [(x - 0.5 + k * 0.165, y + 1.62, z - half), (x - 0.5 + k * 0.165, y + 1.62, z + half)], 0.006, 4)

    def window_box(self, x, y, w):
        """Geraniums under a front window whose left is x."""
        m, rng = self.m, np.random.default_rng(int(x * 100) % 997)
        m.box(self.trim, (x - 0.05, y - 0.26, 0.03), (x + w + 0.05, y - 0.07, 0.25))
        for _ in range(26):
            p = vec(x + rng.uniform(0, w), y - 0.09, rng.uniform(0.07, 0.22))
            top = p + vec(rng.uniform(-0.04, 0.04), rng.uniform(0.07, 0.17), rng.uniform(-0.01, 0.08))
            m.tube("stem", [p, top], 0.004, 4, caps=False)
            for _ in range(3):
                q = p + (top - p) * rng.uniform(0.3, 0.9)
                a, b = rng.uniform(-0.05, 0.05, 3), rng.uniform(-0.05, 0.05, 3)
                m.face("leaves_small", [q - a - b, q + a - b, q + a + b, q - a + b], uv=[(0.2, 0.8), (0.8, 0.8), (0.8, 0.2), (0.2, 0.2)])
            m.sphere(("plastic_red", "plastic_pink")[int(rng.integers(2))], top, (0.027, 0.018, 0.027), 7)

    def fittings(self, x, z, side):
        """Air conditioner, meter and hose reel along a side wall."""
        m = self.m
        with m.at(x + side * 0.65, 0, z):
            m.box("concrete", (-0.5, -0.1, -0.5), (0.5, 0.20, 0.5))
            m.box("paint_grey", (-0.38, 0.20, -0.38), (0.38, 0.95, 0.38))
            for i in range(9):
                m.box("paint_grey", (-0.40, 0.27 + i * 0.07, -0.40), (0.40, 0.29 + i * 0.07, 0.40))
            m.lathe("iron", [(0.30, 0.95), (0.30, 0.975), (0.05, 0.99), (0, 0.99)], 20)
        m.box("steel", (x, 1.2, z - 1.3), (x + side * 0.14, 1.65, z - 1.0))
        m.sphere("glass", (x + side * 0.14, 1.5, z - 1.15), 0.09, 12)
        m.tube("steel", [(x + side * 0.05, 1.65, z - 1.15), (x + side * 0.05, 2.7, z - 1.15)], 0.022, 6)


def ranch(name, *look):
    h = House(name, *look)
    h.block(-7.5, 2.5, -8.2, 0, 2.55, "x", 0.38, openings={
        "front": [("shutters", 0.9, 0.9, 1.3, 1.25), ("shutters", 4.0, 0.9, 1.0, 1.25), ("door", 6.0, 0, 0.95, 2.08), ("window", 7.6, 0.75, 1.9, 1.45)],
        "back": [("slider", 1.0, 0.05, 2.2, 2.05), ("window", 4.2, 1.0, 1.4, 1.1), ("window", 7.2, 1.0, 1.4, 1.1)],
        "left": [("window", 1.6, 1.0, 1.1, 1.1), ("window", 5.0, 1.0, 1.1, 1.1)]}, skirt=0.72)
    h.block(2.5, 8.7, -6.8, 1.6, 2.55, "z", 0.38, openings={
        "front": [("garage", 0.65, 0, 4.9, 2.15)], "right": [("window", 4.8, 1.1, 0.9, 0.9)], "back": [("door", 0.8, 0, 0.95, 2.08)]})
    h.steps(-1.02, 0)
    for x in (-2.1, 0.1):
        h.column(x, 1.15, BASE - 0.02, BASE + 2.22, 0.07)
    gable_roof(h.m, h.roof, -2.3, 0.3, -0.6, 1.3, BASE + 2.35, 0.42, "z", h.trim, 0.2, False)
    h.chimney(-7.85, -4.2, 5.2)
    slope = lambda z: BASE + 2.55 + (4.1 - abs(z + 4.1)) * 0.38 + 0.13
    h.roof_bits([(x, z, slope(z)) for x, z in ((-5.0, -5.4), (-3.2, -5.0), (0.8, -5.8), (1.4, -4.9))], (-7.6, -4.2, 5.3))
    h.window_box(-6.6, BASE + 0.9, 1.3)
    h.window_box(-3.5, BASE + 0.9, 1.0)
    h.fittings(-7.5, -1.6, -1)
    return h


def colonial(name, *look):
    h = House(name, *look)
    upper = [("shutters", x, 3.55, 0.95, 1.35) for x in (0.95, 3.0, 5.05, 7.1, 9.15)]
    h.block(-7.0, 4.0, -8.2, 0, 5.3, "x", 0.5, openings={
        "front": [("shutters", 0.95, 0.75, 0.95, 1.5), ("shutters", 3.0, 0.75, 0.95, 1.5), ("door", 5.05, 0, 0.95, 2.08), ("shutters", 7.1, 0.75, 0.95, 1.5), ("shutters", 9.15, 0.75, 0.95, 1.5)] + upper,
        "back": [("slider", 1.2, 0.05, 2.2, 2.05), ("window", 5.2, 0.9, 1.3, 1.3), ("window", 8.2, 0.9, 1.3, 1.3)] + [("window", x, 3.6, 1.0, 1.25) for x in (1.5, 5.2, 8.4)],
        "left": [("window", 1.6, 0.9, 1.0, 1.3), ("window", 5.4, 0.9, 1.0, 1.3), ("window", 1.6, 3.6, 1.0, 1.25), ("window", 5.4, 3.6, 1.0, 1.25)],
        "right": [("window", 0.45, 3.6, 0.9, 1.25), ("window", 6.85, 3.6, 0.9, 1.25)]})
    h.block(4.0, 10.0, -6.9, -0.7, 2.6, "x", 0.5, openings={"front": [("garage", 0.55, 0, 4.9, 2.15)], "back": [("window", 2.2, 1.0, 1.4, 1.1)]})
    h.steps(-1.47, 0, 2.4, 1.5)
    for x in (-2.5, -0.45):
        h.column(x, 1.25, BASE - 0.02, BASE + 2.45, 0.11)
    gable_roof(h.m, h.roof, -2.7, -0.25, -0.1, 1.45, BASE + 2.55, 0.5, "z", h.trim, 0.12, False)
    h.m.box(h.trim, (-2.7, BASE + 2.45, 0), (-0.25, BASE + 2.62, 1.45))
    h.chimney(-7.35, -4.1, 8.4)
    slope = lambda z: BASE + 5.3 + (4.1 - abs(z + 4.1)) * 0.5 + 0.13
    h.roof_bits([(x, z, slope(z)) for x, z in ((-4.4, -5.6), (-2.0, -5.1), (1.2, -6.0), (2.4, -5.0))], (-7.1, -4.1, 8.5))
    for x in (-6.05, -4.0, 0.1, 2.15):
        h.window_box(x, BASE + 0.75, 0.95)
    h.fittings(10.0, -3.4, 1)
    return h


def midcentury(name, *look):
    h = House(name, *look, style="batten")
    h.block(-8.5, 2.5, -8.0, 0, 2.6, "z", 0.13, openings={
        "front": [("window", 0.5, 1.55, 2.4, 0.75), ("window", 3.3, 1.55, 2.4, 0.75), ("window", 6.4, 0.25, 1.0, 2.05), ("door", 7.65, 0, 1.0, 2.2), ("window", 8.95, 0.25, 1.5, 2.05)],
        "back": [("slider", 0.8, 0.05, 2.6, 2.2), ("slider", 4.0, 0.05, 2.6, 2.2), ("window", 8.0, 1.2, 1.6, 1.0)],
        "left": [("window", 2.0, 1.5, 2.0, 0.8)]}, skirt=0.95, over=1.0)
    h.block(2.5, 8.6, -6.8, -0.9, 2.45, "z", 0.13, openings={"front": [("garage", 0.6, 0, 4.9, 2.15)], "right": [("window", 1.4, 1.5, 2.0, 0.7)]}, over=0.8)
    h.steps(-0.35, 0, 2.6, 1.6)
    m = h.m
    for i in range(7):                      # breeze-block screen by the door
        for j in range(8):
            with m.at(-2.9 + i * 0.30, BASE + 0.14 + j * 0.28, 1.35):
                for a, b in (((-0.14, -0.13, 0), (0.14, -0.13, 0)), ((-0.14, 0.13, 0), (0.14, 0.13, 0)), ((-0.14, -0.13, 0), (-0.14, 0.13, 0)), ((0.14, -0.13, 0), (0.14, 0.13, 0)),
                             ((-0.14, 0, 0), (0, 0.13, 0)), ((0, 0.13, 0), (0.14, 0, 0)), ((0.14, 0, 0), (0, -0.13, 0)), ((0, -0.13, 0), (-0.14, 0, 0))):
                    m.beam("paint_white", a, b, 0.09, 0.028)
    m.box("concrete", (-3.1, -0.3, 1.2), (-0.95, BASE, 1.5))
    h.chimney(-3.5, -5.5, 4.4, 1.6, 0.7)
    slope = lambda x: BASE + 2.6 + (5.5 - abs(x + 3.0)) * 0.13 + 0.13
    h.roof_bits([(x, z, slope(x)) for x, z in ((-5.4, -4.4), (-0.6, -5.8), (-6.2, -6.4), (0.4, -3.2))], (-3.0, -5.5, 4.5))
    h.fittings(-8.5, -1.6, -1)
    return h


TYPES = {"ranch": (ranch, 5.6), "colonial": (colonial, 7.0), "midcentury": (midcentury, 5.55)}
GARAGE_FRONT = {"ranch": 1.6, "colonial": -0.7, "midcentury": -0.9}
DOOR = {"ranch": (-1.02, 1.6), "colonial": (-1.47, 1.8), "midcentury": (-0.35, 1.9)}


def build(kind, name, siding, trim, roof, accent):
    return TYPES[kind][0](name, siding, trim, roof, accent)
