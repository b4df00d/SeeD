# Cars of the late sixties, no particular make. The skin is one smooth surface, cut into panels.
# The right half is modelled (front at +Z), mirrored, then bowed as a whole at both ends.
import copy, math
import numpy as np
from gltf import Mesh, unit, vec


def curve(*points):
    """Smooth through (x, y) points: a monotone cubic, flat at local extremes."""
    x, y = np.array(sorted(points), float).T
    d = np.diff(y) / np.diff(x)
    slope = np.concatenate([[d[0]], np.where(d[1:] * d[:-1] > 0, 2 * d[1:] * d[:-1] / np.where(d[1:] + d[:-1] == 0, 1, d[1:] + d[:-1]), 0), [d[-1]]])

    def at(t):
        t = np.clip(t, x[0], x[-1])
        i = np.clip(np.searchsorted(x, t, side="right") - 1, 0, len(d) - 1)
        h = x[i + 1] - x[i]
        s = (t - x[i]) / h
        return (y[i] * (1 + 2 * s) + slope[i] * h * s) * (1 - s) ** 2 + (y[i + 1] * (3 - 2 * s) - slope[i + 1] * h * (1 - s)) * s ** 2
    return at


def lerp(a, b, t):
    return a + (b - a) * t


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def stack(x, y, z):
    return np.stack(np.broadcast_arrays(x, y, z), -1).astype(float)


def oriented(m, material, P, N, uv=None):
    """The grid P with normals N, wound to face along them."""
    P, N = np.asarray(P, float), np.asarray(N, float)
    facing = np.cross(P[1:, 1:] - P[:-1, :-1], P[1:, :-1] - P[:-1, 1:])
    if (facing * N[:-1, :-1]).sum() < 0:
        P, N, uv = P[:, ::-1], N[:, ::-1], None if uv is None else np.asarray(uv)[:, ::-1]
    m.grid(material, P, uv, normals=N)


class Patch:
    """A surface fn(a, b), facing away from `inside`."""

    def __init__(self, fn, inside):
        self.fn, self.inside = fn, np.asarray(inside, float)

    def at(self, a, b, offset=0.0):
        a, b = np.broadcast_arrays(np.asarray(a, float), np.asarray(b, float))
        return self.fn(a, b) + self.normal(a, b) * offset

    def normal(self, a, b):
        e = 1e-4
        n = np.cross(self.fn(a + e, b) - self.fn(a - e, b), self.fn(a, b + e) - self.fn(a, b - e))
        n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-15)
        side = np.sign(((self.fn(a, b) - self.inside) * n).sum(-1, keepdims=True))
        return n * np.where(side == 0, 1, side)

    def sheet(self, m, material, a, b, offset=0.0, folds="", depth=0.012, back=False):
        """a: columns, b: rows (1D, or 2D for a cut-out edge). folds: the edges turned inward (a A b B, lower case is the low side)."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        if a.ndim == 1 and b.ndim == 1:
            a, b = np.meshgrid(a, b)
        P, N = self.at(a, b, offset), self.normal(*np.broadcast_arrays(a, b))
        oriented(m, material, P, -N if back else N)
        edges = {"a": (P[:, 0], P[:, 1], N[:, 0]), "A": (P[:, -1], P[:, -2], N[:, -1]), "b": (P[0], P[1], N[0]), "B": (P[-1], P[-2], N[-1])}
        for key in folds:
            edge, inner, n = edges[key]
            out = edge - inner
            out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)
            oriented(m, material, [edge, edge - n * depth], [out, out])

    def strip(self, m, material, a, b, height=0.006):
        """A moulding laid on the surface."""
        self.sheet(m, material, a, b, height, "aAbB", height)


def bar(m, material, path, profile):
    """A closed (outward, up) profile swept along a level path that turns to the right."""
    path = np.asarray(path, float)
    d = np.gradient(path, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    out = np.stack([-d[:, 2], 0 * d[:, 0], d[:, 0]], 1)
    if (out[0] * path[0]).sum() < 0:
        out = -out
    profile = np.asarray(profile, float)
    around = np.roll(profile, -1, 0) - np.roll(profile, 1, 0)
    side = np.stack([around[:, 1], -around[:, 0]], 1)
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    area = (profile[:, 0] * np.roll(profile[:, 1], -1) - np.roll(profile[:, 0], -1) * profile[:, 1]).sum()
    side *= np.sign(area)
    up = vec(0, 1, 0)
    P = [[p + o * u + up * v for u, v in profile] for p, o in zip(path, out)]
    N = [[o * u + up * v for u, v in side] for o in out]
    close = lambda rows: [r + r[:1] for r in rows]
    oriented(m, material, close(P), close(N))
    m.face(material, P[-1] if np.dot(np.cross(P[-1][1] - P[-1][0], P[-1][2] - P[-1][0]), d[-1]) > 0 else P[-1][::-1])


def rounded(w, h, r=0.35, count=5):
    """A rounded rectangle, w x h, centred."""
    r *= min(w, h)
    return [(sx * (w / 2 - r) + r * math.cos(a), sy * (h / 2 - r) + r * math.sin(a))
            for q, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))) for a in np.linspace(q, q + 1, count) * math.pi / 2]


def cushion(m, material, lo, hi, r=0.05):
    """A box with every edge rounded."""
    lo, hi = np.asarray(lo, float), np.asarray(hi, float)
    c, h = (lo + hi) / 2, (hi - lo) / 2
    r = min(r, *(h * 0.98))
    lat, lon = np.linspace(-math.pi / 2, math.pi / 2, 10), np.linspace(0, -2 * math.pi, 25)
    lat, lon = np.meshgrid(lat, lon, indexing="ij")
    n = stack(np.cos(lat) * np.cos(lon), np.sin(lat), np.cos(lat) * np.sin(lon))
    oriented(m, material, c + np.where(np.abs(n) < 1e-9, 1, np.sign(n)) * (h - r) + n * r, n)


# ---------------------------------------------------------------- parts

def car_wheel(m, x, z, radius, width, style):
    """Outer face at +X. style: "cover" (full chrome cover with fins), "steel" (painted, slotted, with a hub cap)."""
    with m.at(x, radius, z, roll=-math.pi / 2):
        w, R, rim = width / 2, radius, radius * 0.62
        tyre = [(rim, -w * 0.80), (R * 0.72, -w), (R * 0.88, -w), (R * 0.965, -w * 0.86), (R, -w * 0.66)]
        for groove in (-0.4, 0.0, 0.4):
            tyre += [(R, (groove - 0.06) * w), (R - 0.008, (groove - 0.05) * w), (R - 0.008, (groove + 0.05) * w), (R, (groove + 0.06) * w)]
        tyre += [(R, w * 0.66), (R * 0.965, w * 0.86), (R * 0.88, w), (R * 0.72, w), (rim, w * 0.80)]
        m.lathe("rubber", tyre, 48)
        for k in range(44):                                                     # the blocks of the shoulders
            a = 2 * math.pi * k / 44
            for s in (-1, 1):
                b = a + s * 0.035
                m.beam("rubber", (R * 0.955 * math.cos(b), s * w * 0.90, R * 0.955 * math.sin(b)), (R * math.cos(a), s * w * 0.52, R * math.sin(a)), 0.024, 0.009)
        m.tube("rubber", [(rim * 0.93, w * 0.86, 0), (rim * 0.86, w * 1.02, 0)], 0.004, 6)       # the valve
        if style == "cover":
            m.lathe("whitewall", [(R * 0.845, w * 1.0), (R * 0.84, w * 1.012), (R * 0.745, w * 1.012), (R * 0.74, w * 1.0)], 48)
        m.lathe("rubber", [(rim, w * 0.1), (0, w * 0.1)], 32)                     # the dark behind the slots
        m.lathe("iron", [(0, -w * 0.3), (rim * 0.55, -w * 0.3), (rim * 0.6, -w * 0.1), (rim, -w * 0.1), (rim, -w * 0.8)], 32)
        m.lathe("chrome", [(rim * 1.0, w * 0.76), (rim * 1.035, w * 0.92), (rim * 1.0, w * 0.99), (rim * 0.95, w * 0.94), (rim * 0.90, w * 0.72)], 48)
        if style == "cover":
            m.lathe("chrome", [(rim * 0.91, w * 0.74), (rim * 0.80, w * 0.90), (rim * 0.74, w * 0.90), (rim * 0.66, w * 0.76), (rim * 0.36, w * 0.80), (rim * 0.34, w * 0.98), (rim * 0.22, w * 1.10), (0, w * 1.14)], 48)
            for k in range(30):
                a = 2 * math.pi * k / 30
                m.beam("steel", (rim * 0.37 * math.cos(a), w * 0.83, rim * 0.37 * math.sin(a)), (rim * 0.66 * math.cos(a), w * 0.80, rim * 0.66 * math.sin(a)), 0.006, 0.012)
        else:
            m.lathe("wheel_paint", [(rim * 0.91, w * 0.72), (rim * 0.86, w * 0.52), (rim * 0.78, w * 0.48)], 48)
            m.lathe("wheel_paint", [(rim * 0.62, w * 0.56), (rim * 0.52, w * 0.66), (rim * 0.40, w * 0.62)], 48)
            step = math.pi / 6                                                   # slots: six gaps in the disc
            for k in range(6):
                a = np.linspace(0, step * 1.25, 6) + 2 * step * k
                rows = [[(r * math.cos(t), y, r * math.sin(t)) for t in a] for r, y in ((rim * 0.79, w * 0.482), (rim * 0.61, w * 0.565))]
                oriented(m, "wheel_paint", rows, np.broadcast_to([0.0, 1, 0], (2, 6, 3)))
                m.cylinder("steel", (rim * 0.47 * math.cos(2 * step * k), w * 0.62, rim * 0.47 * math.sin(2 * step * k)), 0.011, 0.018, 6)
            m.lathe("chrome", [(rim * 0.41, w * 0.60), (rim * 0.40, w * 0.78), (rim * 0.30, w * 0.96), (rim * 0.15, w * 1.04), (0, w * 1.06)], 32)


def headlight(m, x, y, z, r):
    with m.at(x, y, z, pitch=math.pi / 2):
        m.lathe("chrome", [(r * 1.0, 0.010), (r * 0.80, -0.035), (r * 0.40, -0.060), (0, -0.065)], 28)     # reflector
        m.lathe("chrome", [(r * 1.18, -0.02), (r * 1.18, 0.012), (r * 1.10, 0.022), (r * 1.0, 0.010)], 28)
        m.lathe("lamp_glass", [(r * 1.0, 0.011), (r * 0.8, 0.021), (r * 0.45, 0.028), (0, 0.031)], 28)
        m.sphere("lamp", (0, -0.03, 0), r * 0.18, 10)


def bezel(m, x0, x1, y0, y1, x, y, r, z):
    """The panel around a headlight: a rectangle with a round hole."""
    corners = [math.atan2(v - y, u - x) % (2 * math.pi) for u in (x0, x1) for v in (y0, y1)]
    a = np.unique(np.concatenate([np.linspace(0, 2 * math.pi, 33)[:-1], corners]))
    a = np.append(a, a[0] + 2 * math.pi)
    c, s = np.cos(a), np.sin(a)
    far = 1 / np.maximum(c / np.where(c > 0, x1 - x, x0 - x), s / np.where(s > 0, y1 - y, y0 - y))
    oriented(m, "trim", [stack(x + r * c, y + r * s, z - 0.012), stack(x + (r + 0.008) * c, y + (r + 0.008) * s, z), stack(x + far * c, y + far * s, z)], np.broadcast_to([0.0, 0, 1], (3, len(a), 3)))


def round_lamp(m, x, y, z, r, back):
    with m.at(x, y, z, pitch=-math.pi / 2 if back else math.pi / 2):
        m.lathe("chrome", [(r * 1.22, -0.02), (r * 1.22, 0.010), (r * 1.12, 0.020), (r, 0.008)], 28)
        m.lathe("lamp_red", [(r, 0.009), (r * 0.8, 0.018), (r * 0.34, 0.022)], 28)
        m.lathe("lamp", [(r * 0.34, 0.021), (r * 0.2, 0.026), (0, 0.028)], 20)


# ---------------------------------------------------------------- body

class Car:
    """width, belt, crown and sill are curves of z: half width, shoulder height, height at the centre, lower edge."""

    def __init__(self, name, paint, length, width, belt, crown, sill, wheels, radius, bow=0.10, rake=0.10):
        self.m, self.name, self.paint, self.L = Mesh(name), name, paint, length / 2
        self.width, self.belt, self.crown, self.sill = width, belt, crown, sill
        self.wheels, self.radius, self.arch = wheels, radius, radius + 0.055
        self.bow, self.rake = bow, rake
        self.skin = Patch(self._skin, (0, 0.55, 0))
        self.skin.normal = self._skin_normal

    ROUND = 0.045       # radius of the shoulder

    def _skin(self, z, u):
        """u: 0 sill, 1 shoulder, 2 edge of the deck, 3 centre line."""
        W, H, B, r = self.width(z), self.belt(z), self.sill(z), self.ROUND
        v = np.clip(u, 0, 1)
        x = W * (1 - 0.085 * np.clip(1 - v / 0.55, 0, 1) ** 2 - 0.030 * np.clip((v - 0.62) / 0.38, 0, 1) ** 2)
        y = lerp(B, H - r, v)
        for c in self.wheels:                                       # flared arches
            d = np.hypot(z - c, np.maximum(y - self.radius, 0)) - self.arch
            x = x + 0.018 * np.exp(-np.abs(d) / 0.045) * (np.abs(z - c) < self.arch + 0.3)
        q = np.clip(u - 1, 0, 1) * math.pi / 2
        x = x - r * 1.4 * (1 - np.cos(q))
        y = y + r * np.sin(q)
        w = np.clip(u - 2, 0, 1.01)
        x = x * (1 - w)
        y = y + (self.crown(z) - H) * (1 - (1 - w) ** 2.2 if np.ndim(w) == 0 else 1 - np.abs(1 - w) ** 2.2)
        return stack(x, y, z)

    def _skin_normal(self, z, u):
        """Always outward: sideways on the flanks, up on the deck."""
        e = 1e-4
        lo, hi = np.clip(u - e, 0, 2.999), np.clip(u + e, 0.0001, 3)
        n = np.cross(self._skin(z, hi) - self._skin(z, lo), self._skin(z + e, u) - self._skin(z - e, u))
        n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-15)
        return n * np.where(n[..., :1] + n[..., 1:2] < 0, -1, 1)

    def u_at(self, z, y):
        return (y - self.sill(z)) / (self.belt(z) - self.ROUND - self.sill(z))

    def deck_edge(self, z):
        return self._skin(np.asarray(z, float), np.asarray(2.0))[..., 0]

    def deck(self, z, x):
        """Height of the skin's top."""
        w = 1 - np.clip(x / self.deck_edge(z), 0, 1)
        return self.belt(z) + (self.crown(z) - self.belt(z)) * (1 - (1 - w) ** 2.2)

    # ------------------------------------------------ panels of the flank

    def flank(self, cuts, top=2.0, gap=0.006):
        """The side, from the tail to the nose, split at the wheel arches and at the door cuts. top: where the panels end in u."""
        s = self.skin
        borders = [-self.L] + sorted(cuts) + [self.L]
        for z0, z1 in zip(borders, borders[1:]):
            z0, z1 = z0 + gap / 2 * (z0 > -self.L), z1 - gap / 2 * (z1 < self.L)
            arch = [c for c in self.wheels if z0 < c < z1]
            spans = [(z0, arch[0] - self.arch), (arch[0] + self.arch, z1)] if arch else [(z0, z1)]
            for a, b in spans:
                z = np.linspace(a, b, max(3, int((b - a) / 0.07)))
                folds = "b" + ("a" if a == z0 > -self.L else "") + ("A" if b == z1 < self.L else "")
                s.sheet(self.m, self.paint, z, self._heights(z, top), folds=folds, depth=0.022)
                s.sheet(self.m, "underbody", z, self._heights(z, top)[:4], -0.022, back=True)
            if arch:
                self._arch(arch[0], top)
        for z in cuts:
            s.sheet(self.m, "rubber", [z - 0.02, z + 0.02], np.linspace(0, min(top, 2.0), 22), -0.014)

    def _heights(self, z, top):
        """Rows shared by the panels and the arches, so that they meet."""
        hub = self.u_at(z, self.radius)
        low = [hub * t for t in (0, 0.33, 0.66)]
        return np.array(low + [lerp(hub, 1.0, t) for t in np.linspace(0, 1, 11)] + [np.full_like(z, u) for u in np.linspace(1, top, 7 if top <= 2 else 12)[1:]])

    def _arch(self, c, top):
        t = np.linspace(math.pi, 0, 29)
        z, y = c + self.arch * np.cos(t), self.radius + self.arch * np.sin(t)
        cut = self.u_at(z, y)
        u = np.array([lerp(cut, 1.0, k) for k in np.linspace(0, 1, 11)] + [np.full_like(z, u) for u in np.linspace(1, top, 7 if top <= 2 else 12)[1:]])
        self.skin.sheet(self.m, self.paint, np.broadcast_to(z, u.shape), u)

        # the edge of the opening, down to the sill, then the lip and the wheel well behind it
        foot = [np.linspace(0, 1, 4)[:-1] * self.u_at(e, self.radius) for e in (z[0], z[-1])]
        ez = np.concatenate([[z[0]] * 3, z, [z[-1]] * 3])
        edge = self.skin.at(ez, np.concatenate([foot[0], cut, foot[1][::-1]]))
        toward = np.stack([0 * ez, np.minimum(self.radius - edge[:, 1], 0), c - ez], 1)
        toward /= np.linalg.norm(toward, axis=1, keepdims=True)
        lip = edge * [1, 1, 1] - [0.035, 0, 0]
        oriented(self.m, self.paint, [edge, lip], [toward, toward])
        deep = np.where([True, False, False], self.width(c) - 0.36, lip - toward * 0.03)
        oriented(self.m, "underbody", [lip - toward * 0.03, deep], [toward, toward])
        oriented(self.m, "underbody", [lip, lip - toward * 0.03], np.broadcast_to([1.0, 0, 0], (2, len(ez), 3)))
        self.m.face("underbody", deep, normals=np.broadcast_to([1.0, 0, 0], deep.shape))

    def floor(self):
        """Underbody, exhaust and axles: an RC car sees them."""
        edges = [-self.L + 0.08] + [c + s * (self.arch + 0.03) for c in self.wheels for s in (-1, 1)] + [self.L - 0.08]
        for i, (a, b) in enumerate(zip(edges, edges[1:])):
            z = np.linspace(a, b, 6)
            half = self.width(z) * 0.90 if i % 2 == 0 else self.width(z) - 0.36
            y = self.sill(z) + 0.035
            oriented(self.m, "underbody", [stack(0, y, z), stack(half, y, z)], np.broadcast_to([0.0, -1, 0], (2, 6, 3)))
        for c in self.wheels:
            self.m.tube("iron", [(0, self.radius * 0.95, c), (self.width(c) - 0.2, self.radius * 0.95, c)], 0.045, 10)
        self.m.tube("steel", [(0.40, 0.25, 0.4), (0.40, 0.25, -self.L + 1.0), (0.52, 0.27, -self.L + 0.4), (0.52, 0.27, -self.L - 0.02)], 0.026, 10)
        self.m.tube("steel", [(0.40, 0.245, -0.75), (0.40, 0.245, -0.25)], 0.075, 12)

    def lid(self, z0, z1, edge, rows=12, gap=0.007):
        """Hood or trunk between z0 and z1, with the fixed deck beside it. edge: u of the seam."""
        z = np.linspace(z0, z1, max(6, int((z1 - z0) / 0.07)))
        self.skin.sheet(self.m, self.paint, z, np.linspace(edge + gap, 3.0, rows), folds="b" + ("a" if z0 > -self.L else "") + ("A" if z1 < self.L else ""), depth=0.02)
        self.skin.sheet(self.m, "rubber", z, [edge - 0.015, edge + 0.025], -0.014)
        self.skin.sheet(self.m, self.paint, z, np.linspace(2.0, edge, 4), folds="B", depth=0.02)

    def end(self, z, sign, low, trim="chrome"):
        """The recess behind the skin's edge at the nose (sign 1) or the tail (-1): a dark panel, 7 cm deep."""
        u = np.concatenate([np.linspace(self.u_at(z, low), 1, 8), np.linspace(1, 2, 7)[1:], np.linspace(2, 3, 10)[1:]])
        edge, n = self.skin.at(np.full_like(u, z), u), self.skin.normal(np.full_like(u, z), u)
        forward = vec(0, 0, sign)
        inner = edge - n * 0.022
        oriented(self.m, trim, [edge, inner], np.broadcast_to(forward, (2, len(u), 3)))
        back = inner - forward * 0.075
        oriented(self.m, self.paint, [inner, back], [-n, -n])
        return back

    # ------------------------------------------------ greenhouse

    def cabin(self, screen, front, rear, foot, roof, top, side, crown=0.075, tuck=0.035, bow=0.14, lid=None):
        """z of the windscreen's foot, the roof's front and rear, the rear glass's foot; roof: height at its edge; top: its half width.
        side: the side windows, as (from, to) shares of the way from the windscreen to the rear pillar."""
        base_x = lambda z: self.deck_edge(z) - tuck
        curl = 0.05

        def flank(a, t):
            zb, zt = lerp(screen, foot, a), lerp(front, rear, a)
            x = lerp(base_x(zb), top, t) + 0.028 * np.sin(math.pi * np.clip(t, 0, 1))
            return stack(x, lerp(self.deck(zb, base_x(zb)) - 0.004, roof, t), lerp(zb, zt, t))

        def dome(w):
            return crown * (1 - np.abs(1 - w) ** 2.4)

        def glass(z_low, z_high, sign):
            def fn(a, t):
                xb, xt = base_x(z_low) * a, top * a
                zb, zt = z_low + sign * bow * (1 - a ** 2), z_high + sign * curl * (1 - a ** 2)
                y = lerp(self.deck(np.full_like(a, z_low), xb) - 0.004, roof + dome(1 - a), t)
                bulge = np.sin(math.pi * np.clip(t, 0, 1))              # at a = 1, the edge of the side windows' surface
                return stack(lerp(xb, xt, t) + 0.028 * bulge * a, y + 0.012 * bulge * (1 - a ** 2), lerp(zb, zt, t) + sign * 0.02 * bulge * (1 - a ** 2))
            return Patch(fn, (0, 0.6, (front + rear) / 2))

        def shell(s, w):
            x = top * (1 - w)
            bend = curl * (1 - (1 - w) ** 2)
            return stack(x, roof + dome(w) + 0.018 * np.sin(math.pi * np.clip(s, 0, 1)) * w, lerp(front + bend, rear - bend, s))

        m, paint = self.m, self.paint
        self.sides = Patch(flank, (0, 0.8, (front + rear) / 2))
        self.screen = glass(screen, front, 1)
        self.shell = Patch(shell, (0, 0.4, (front + rear) / 2))
        length = screen - foot
        s = np.linspace(0, 1, 24)
        self.shell.sheet(m, lid or paint, s, np.linspace(0, 1, 14))
        self.shell.sheet(m, "headliner", s, np.linspace(0.02, 1, 8), -0.03, back=True)

        edges = [0.0] + [e for pair in side for e in pair] + [1.0]              # pillars, then the rails above and below
        low, high = 0.045, 0.90
        for a0, a1 in zip(edges[::2], edges[1::2]):
            a = np.linspace(a0, a1, max(3, int((a1 - a0) * length / 0.06)))
            self.sides.sheet(m, paint, a, np.linspace(low, high, 9), folds="aA", depth=0.035)
            self.sides.sheet(m, "headliner", a, np.linspace(0, 1, 5), -0.035, back=True)
        a = np.linspace(0, 1, 30)
        self.sides.sheet(m, paint, a, np.linspace(high, 1.0, 3), folds="b", depth=0.035)
        self.sides.sheet(m, paint, a, np.linspace(-0.02, low, 3), folds="B", depth=0.035)
        self.sides.sheet(m, "headliner", a, np.linspace(high, 1, 3), -0.035, back=True)
        for a0, a1 in side:
            self.sides.sheet(m, "car_glass", np.linspace(a0, a1, 10), np.linspace(low, high, 7), -0.018)
            e, h = 0.018 / length, 0.03
            for a, b in (((a0, a0 + e), (low, high)), ((a1 - e, a1), (low, high)), ((a0, a1), (low, low + h)), ((a0, a1), (high - h, high))):
                self.sides.sheet(m, "chrome", np.linspace(*a, 8 if a[1] - a[0] > e * 1.5 else 2), np.linspace(*b, 7 if b[1] - b[0] > h * 1.5 else 2), -0.004, "aAbB", 0.014)
        self._pane(self.screen)
        self._pane(glass(foot, rear, -1))
        gutter = self.shell.at(np.linspace(0, 1, 24), np.zeros(24))
        m.tube("chrome", gutter + [0.006, 0.002, 0], 0.011, 8)

    def _pane(self, patch, a_edge=0.94, low=0.05, high=0.94):
        """A screen: glass, its rubber and chrome surround, painted to the edges."""
        m, a, t = self.m, np.linspace(0, a_edge, 16), np.linspace(low, high, 8)
        patch.sheet(m, "car_glass", a, t, -0.012)
        patch.sheet(m, self.paint, np.linspace(a_edge, 1, 3), np.linspace(-0.02, 1, 10), folds="a", depth=0.02)
        patch.sheet(m, self.paint, a, np.linspace(high, 1, 3), folds="b", depth=0.02)
        patch.sheet(m, self.paint, a, np.linspace(-0.03, low, 3), folds="B", depth=0.02)
        patch.sheet(m, "headliner", np.linspace(a_edge, 1, 3), np.linspace(0, 1, 6), -0.03, back=True)
        for aa, tt in ((a, (low, low + 0.03)), (a, (high - 0.03, high)), ((a_edge - 0.022, a_edge), t)):
            patch.sheet(m, "chrome", aa, tt, 0.003, "aAbB", 0.014)

    def interior(self, dash, seats, floor, back, trim):
        """dash: z of the dashboard; seats: z of the seats' backs; back: z where the cabin ends."""
        m = self.m
        z = np.linspace(back, dash + 0.25, 12)
        belt = self.belt(z) - 0.012
        x = self.deck_edge(z) - 0.10
        oriented(m, trim, [stack(x, floor, z), stack(x, belt - 0.03, z)], np.broadcast_to([-1.0, 0, 0], (2, 12, 3)))
        oriented(m, trim, [stack(x, belt - 0.03, z), stack(x + 0.02, belt, z), stack(x + 0.08, belt, z)], np.broadcast_to([0.0, 1, 0], (3, 12, 3)))
        m.box("carpet", (0, floor - 0.02, back), (float(x.max()), floor, dash + 0.25), skip="xXy")
        m.box(trim, (0, floor, back - 0.02), (float(x.min()) + 0.02, float(self.belt(back)) - 0.02, back), skip="xX")
        half = float(self.deck_edge(dash)) - 0.09
        top = float(self.belt(dash)) - 0.01
        cushion(m, "dash", (-half, top - 0.20, dash - 0.10), (half, top, dash + 0.45), 0.05)
        m.box("chrome", (0, top - 0.115, dash - 0.103), (half - 0.06, top - 0.105, dash - 0.09))
        for s in seats:
            w = half - 0.06
            cushion(m, trim, (0.02, floor + 0.12, s), (w, floor + 0.32, s + 0.52), 0.06)
            with m.at(0, floor + 0.26, s + 0.05, pitch=-0.20):
                cushion(m, trim, (0.02, 0, -0.08), (w, 0.50, 0.06), 0.06)
                for k in range(1, 5):                               # stitched pleats
                    m.tube("rubber", [(w * k / 5, 0.07, 0.061), (w * k / 5, 0.44, 0.061)], 0.003, 4)
                if s == seats[0]:
                    cushion(m, trim, (w * 0.30, 0.52, -0.05), (w * 0.75, 0.68, 0.04), 0.035)

    def steering(self, dash, floor):
        y, x = float(self.belt(dash)) - 0.06, 0.38
        with self.m.at(x, y, dash - 0.24, pitch=-1.0):
            circle = [(0.19 * math.cos(a), 0, 0.19 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 33)]
            self.m.tube("plastic_black", circle, 0.012, 8, caps=False)
            self.m.beam("chrome", (-0.185, -0.01, 0), (0.185, -0.01, 0), 0.03, 0.010)
            self.m.cylinder("plastic_black", (0, -0.25, 0), 0.03, 0.25, 12, 0.05)

    # ------------------------------------------------ trim

    def bumper(self, z, sign, y, height=0.13, wrap=0.42, guards=0.30):
        W = float(self.width(z)) + 0.035
        corner = [(W - 0.10 + 0.10 * math.sin(a), z + sign * (0.085 - 0.10 + 0.10 * math.cos(a))) for a in np.linspace(0, math.pi / 2, 8)]
        side = [(float(self.width(q)) + 0.035, q) for q in np.linspace(z - sign * 0.10, z - sign * wrap, 5)]
        path = [vec(x, y, q) for x, q in [(k * (W - 0.10) / 9, z + sign * 0.085) for k in range(9)] + corner + side]
        profile = [(-0.045, -0.5), (0.0, -0.5), (0.022, -0.36), (0.030, -0.10), (0.018, 0.02), (0.030, 0.14), (0.022, 0.36), (0.0, 0.5), (-0.045, 0.5)]
        bar(self.m, "chrome", path, [(u, v * height) for u, v in profile])
        if guards:
            cushion(self.m, "chrome", (guards - 0.028, y - 0.10, z + min(0, sign * 0.14)), (guards + 0.028, y + 0.11, z + max(0, sign * 0.14)), 0.022)

    def handle(self, z, y):
        p = self.skin.at(z, self.u_at(z, y))
        self.m.tube("chrome", [p + [-0.01, 0, 0.09], p + [0.028, 0.004, 0.075], p + [0.032, 0.004, -0.05], p + [-0.01, 0, -0.07]], [0.009, 0.010, 0.010, 0.009], 8)
        with self.m.at(*(p + [0.0, -0.035, -0.05]), roll=-math.pi / 2):
            self.m.cylinder("chrome", (0, -0.01, 0), 0.011, 0.016, 12)

    def mirror(self, z, y=0.12):
        x, base = float(self.deck_edge(z)) - 0.01, float(self.belt(z))
        self.m.tube("chrome", [(x, base - 0.01, z), (x + 0.05, base + 0.06, z), (x + 0.10, base + y - 0.02, z)], 0.008, 8)
        with self.m.at(x + 0.13, base + y, z, pitch=math.pi / 2):
            self.m.lathe("chrome", [(0.056, -0.012), (0.062, -0.004), (0.056, 0.018), (0.030, 0.034), (0, 0.040)], 24)
            self.m.lathe("mirror", [(0, -0.010), (0.056, -0.012)], 24)

    def wipers(self, x):
        for x0 in x:
            a, b = self.screen.at(x0, 0.03, 0.012), self.screen.at(x0 + 0.42, 0.13, 0.012)
            self.m.tube("steel", [self.screen.at(x0, -0.02, 0.0), a, lerp(a, b, 0.5) + [0, 0.004, 0.004]], 0.005, 6)
            self.m.beam("rubber", self.screen.at(x0 + 0.02, 0.045, 0.006), self.screen.at(x0 + 0.46, 0.11, 0.006), 0.008, 0.012)

    def cowl(self, screen, hood):
        """The deck in front of the windscreen, with its vent."""
        z = np.linspace(screen - 0.10, hood, 6)
        self.skin.sheet(self.m, self.paint, z, np.linspace(2, 3, 14), folds="A", depth=0.02)
        self.skin.sheet(self.m, "rubber", [hood - 0.01, hood + 0.02], np.linspace(2, 3, 10), -0.014)
        for k in range(16):
            self.skin.strip(self.m, "rubber", [hood - 0.045, hood - 0.012], [2.34 + k * 0.038, 2.352 + k * 0.038], 0.004)

    def side_lamp(self, z, y, glass):
        """A marker in its chrome frame."""
        rows = lambda half: np.array([self.u_at(np.array([z - half * 2.6, z + half * 2.6]), y + k * half) for k in (-1, 1)])
        self.skin.strip(self.m, "chrome", [z - 0.062, z + 0.062], rows(0.021), 0.006)
        self.skin.strip(self.m, glass, [z - 0.054, z + 0.054], rows(0.014), 0.011)

    def script(self, z0, z1, y, seed=0):
        """The model's name in chrome handwriting, too curly to be read."""
        t = np.linspace(0, 1, 60)
        z = lerp(z0, z1, t) + 0.010 * np.sin(t * 38 + seed)
        up = y + 0.012 * np.cos(t * 38 + seed) * (0.7 + 0.5 * np.sin(t * 9 + seed)) + 0.022 * np.exp(-((t - 0.04) / 0.05) ** 2)
        self.m.tube("chrome", list(self.skin.at(z, self.u_at(z, up), 0.004)), 0.0028, 5)
        z = np.linspace(z0, z1, 12)
        self.m.tube("chrome", list(self.skin.at(z, self.u_at(z, np.full(12, y - 0.022)), 0.004)), 0.0018, 4)

    def grime(self, high=0.20):
        """What the wheels throw at the sills."""
        ends = [-self.L + 0.03] + [c + s * (self.arch + 0.004) for c in self.wheels for s in (-1, 1)] + [self.L - 0.03]
        for a, b in zip(ends[::2], ends[1::2]):
            z, v = np.linspace(a, b, max(3, int((b - a) / 0.07))), np.linspace(0, 1, 5)
            u = np.array([self.u_at(z, self.sill(z) + 0.012 + high * t) for t in v])
            zz = np.broadcast_to(z, u.shape)
            oriented(self.m, "grime", self.skin.at(zz, u, 0.0025), self.skin.normal(zz, u), np.stack([np.broadcast_to(0.92 - 0.75 * v[:, None], u.shape), zz], 2))

    def fuel_door(self, z, y):
        """On the driver's far side only: called from centre()."""
        for half, material, lift in ((0.079, "rubber", 0.0008), (0.075, self.paint, 0.0035)):
            a = np.linspace(z - half, z + half, 6)
            self.skin.sheet(self.m, material, a, np.array([self.u_at(a, y + k * half * 0.9) for k in np.linspace(-1, 1, 6)]), lift)

    def plate(self, z, sign, y):
        self.m.box("steel", (-0.156, y - 0.080, z), (0.156, y + 0.080, z + sign * 0.005))
        corners = [(-0.152 * sign, y - 0.076), (0.152 * sign, y - 0.076), (0.152 * sign, y + 0.076), (-0.152 * sign, y + 0.076)]
        self.m.face("sign_plate", [(x, h, z + sign * 0.006) for x, h in corners], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
        for x in (-0.158, 0.158):
            self.m.box("chrome", (x - 0.004, y - 0.084, z), (x + 0.004, y + 0.084, z + sign * 0.009))
        for h in (y - 0.082, y + 0.082):
            self.m.box("chrome", (-0.160, h - 0.004, z), (0.160, h + 0.004, z + sign * 0.009))
        for x in (-0.09, 0.09):
            for h in (y - 0.064, y + 0.064):
                self.m.sphere("steel", (x, h, z + sign * 0.007), 0.0065, 6)
        self.m.box("plastic_red", (0.112, y + 0.040, z), (0.142, y + 0.064, z + sign * 0.0072))       # this year's sticker

    def finish(self, centre):
        """The other half, what sits off-centre, then the bow of the nose and the tail."""
        half, m = self.m, Mesh(self.name)
        m.merge(half)
        m.merge(copy.deepcopy(half).mirror_x())
        self.m = m
        centre()

        def shift(p):
            s = smoothstep(0.76 * self.L, 1.0 * self.L, np.abs(p[:, 2])) * np.sign(p[:, 2])
            return s * (-self.bow * (p[:, 0] / 0.9) ** 2 + self.rake * (p[:, 1] - 0.55))
        for part in m.parts.values():
            p, n, e = np.asarray(part[0], float), np.asarray(part[1], float), 1e-4
            gx, gy, gz = ((shift(p + d) - shift(p - d)) / (2 * e) for d in np.eye(3) * e)
            nz = n[:, 2] / (1 + gz)
            n = np.stack([n[:, 0] - gx * nz, n[:, 1] - gy * nz, nz], 1)
            part[0] = list(p + np.stack([0 * gx, 0 * gx, shift(p)], 1))
            part[1] = list(n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12))
        return m


def nose(car, z, low, lamps, r, slats=9):
    """Grille and headlights in the recess of the front end."""
    m = car.m
    back = car.end(z, 1, low)
    deep = z - 0.075
    ring = [vec(0, low - 0.03, deep), vec(back[0][0], low - 0.03, deep)] + [vec(*p) for p in back]
    m.face("grille", ring, normals=np.broadcast_to([0.0, 0, 1], (len(ring), 3)))
    y0, y1 = low + 0.01, float(car.belt(z)) - 0.045
    inner = lamps[0] - r * 1.35
    for y in np.linspace(y0 + 0.01, y1, slats):
        m.box("chrome", (0, y - 0.004, deep), (inner, y + 0.004, deep + 0.045), skip="x")
    for x in np.linspace(0.05, inner - 0.03, 8):
        m.box("iron", (x - 0.003, y0, deep), (x + 0.003, y1 + 0.02, deep + 0.032))
    m.box("chrome", (inner, y0 - 0.01, deep), (inner + 0.012, y1 + 0.02, deep + 0.06))
    for x in lamps:
        headlight(m, x, (y0 + y1) / 2 + 0.005, deep + 0.045, r)
    seams = [inner + 0.012, *((a + b) / 2 for a, b in zip(lamps, lamps[1:])), lamps[-1] + r * 1.42]
    for x, x0, x1 in zip(lamps, seams, seams[1:]):
        bezel(m, x0, x1, y0 - 0.01, y1 + 0.02, x, (y0 + y1) / 2 + 0.005, r * 1.17, deep + 0.034)


def valance(car, z, sign, y):
    """Body colour under the bumper, curling back to the floor."""
    x = np.linspace(0, float(car.width(z)) * 0.965, 14)
    b = float(car.sill(z))
    rows = [(y, 0.012), (lerp(y, b, 0.5), 0.030), (b + 0.02, 0.055), (b + 0.005, 0.10)]
    P = [stack(x, h, z - sign * back) for h, back in rows]
    N = [np.broadcast_to(unit(vec(0, -t, sign)), (14, 3)) for t in (0.05, 0.15, 0.5, 1.5)]
    oriented(car.m, car.paint, P, N)


def tail_panel(car, z, low):
    """The painted panel at the bottom of the rear recess."""
    back = car.end(z, -1, low, car.paint)
    deep = z + 0.075
    ring = [vec(0, low - 0.05, deep), vec(back[0][0], low - 0.05, deep)] + [vec(*p) for p in back]
    car.m.face(car.paint, ring[::-1], normals=np.broadcast_to([0.0, 0, -1], (len(ring), 3)))
    return deep


# ---------------------------------------------------------------- models

def sedan(name, paint):
    L = 2.35
    c = Car(name, paint, 2 * L,
            curve((-L, 0.80), (-1.9, 0.885), (-1.3, 0.905), (-0.3, 0.885), (0.6, 0.888), (1.4, 0.900), (2.0, 0.875), (L, 0.835)),
            curve((-L, 0.845), (-1.9, 0.905), (-1.25, 0.935), (-0.3, 0.905), (0.7, 0.90), (1.5, 0.885), (L, 0.835)),
            curve((-L, 0.885), (-1.9, 0.945), (-1.3, 0.965), (0, 0.95), (1.0, 0.955), (1.6, 0.930), (L, 0.865)),
            curve((-L, 0.33), (-1.8, 0.26), (-1.0, 0.215), (1.0, 0.215), (1.8, 0.24), (L, 0.31)), (-1.38, 1.42), 0.325)
    m, s = c.m, c.skin
    c.flank([-0.86, -0.02, 0.92])
    c.floor()
    c.cabin(0.98, 0.30, -0.72, -1.42, 1.325, 0.60, [(0.10, 0.42), (0.455, 0.76)])
    c.sides.strip(m, "chrome", [0.185, 0.193], [0.05, 0.88], 0.004)                 # quarter light
    c.cowl(0.98, 1.20)
    c.lid(1.207, L, 2.13)
    s.strip(m, "chrome", np.linspace(1.25, L - 0.02, 16), [2.985, 3.0], 0.010)       # hood spear
    s.sheet(m, paint, np.linspace(-1.62, -1.30, 6), np.linspace(2, 3, 14), folds="a", depth=0.02)
    s.sheet(m, "rubber", [-1.64, -1.61], np.linspace(2, 3, 10), -0.014)
    c.lid(-L, -1.627, 2.13)
    for z0, z1 in ((-L + 0.02, -1.38 - 0.41), (-0.95, 0.99), (1.86, L - 0.02)):      # side moulding, sill moulding
        z = np.linspace(z0, z1, 20)
        s.strip(m, "trim", z, np.array([c.u_at(z, 0.575), c.u_at(z, 0.592)]), 0.009)
    z = np.linspace(-0.93, 0.97, 16)
    s.strip(m, "chrome", z, np.array([c.u_at(z, 0.245), c.u_at(z, 0.275)]), 0.005)
    z = np.linspace(-1.35, 0.95, 24)
    s.strip(m, "chrome", z, [1.80, 1.95], 0.006)                                    # belt line
    for z in (0.10, -0.74):
        c.handle(z, 0.80)
    c.mirror(0.72)
    c.wipers((0.06,))
    c.interior(0.72, (0.0, -0.92), 0.30, -1.10, "seat_blue" if paint == "car_silver" else "seat_tan")
    c.side_lamp(L - 0.24, 0.655, "lamp_amber")
    c.side_lamp(-L + 0.26, 0.655, "lamp_red")
    c.script(1.98, 1.76, 0.72)
    c.grime()
    nose(c, L, 0.545, (0.535, 0.715), 0.074)
    valance(c, L - 0.01, 1, 0.52)
    valance(c, -L + 0.01, -1, 0.53)
    deep = tail_panel(c, -L, 0.55)
    for x in (0.42, 0.60):
        round_lamp(m, x, 0.70, deep - 0.018, 0.068, True)
    m.box("chrome", (0, 0.795, deep), (0.71, 0.803, deep - 0.02), skip="x")
    m.box("chrome", (0, 0.602, deep), (0.71, 0.610, deep - 0.02), skip="x")
    c.bumper(L, 1, 0.47)
    c.bumper(-L, -1, 0.48)
    for z in c.wheels:
        car_wheel(m, float(c.width(z)) - 0.115, z, c.radius, 0.20, "cover")

    def centre():
        c.fuel_door(-1.93, 0.735)
        c.steering(0.72, 0.30)
        c.plate(L + 0.122, 1, 0.47)
        c.plate(deep - 0.004, -1, 0.70)
        c.m.tube("steel", [(-0.80, 0.90, 1.30), (-0.80, 1.55, 1.18)], [0.004, 0.002], 6)
    return c.finish(centre)


def wagon(name, paint):
    L = 2.45
    c = Car(name, paint, 2 * L,
            curve((-L, 0.855), (-1.9, 0.905), (-1.3, 0.920), (-0.3, 0.905), (0.6, 0.905), (1.45, 0.915), (2.1, 0.89), (L, 0.85)),
            curve((-L, 0.93), (-1.3, 0.945), (-0.3, 0.93), (0.7, 0.925), (1.5, 0.905), (L, 0.85)),
            curve((-L, 0.96), (-1.3, 0.975), (0, 0.97), (1.0, 0.98), (1.6, 0.955), (L, 0.885)),
            curve((-L, 0.33), (-1.9, 0.27), (-1.0, 0.225), (1.0, 0.225), (1.9, 0.25), (L, 0.32)), (-1.42, 1.48), 0.335, bow=0.08, rake=0.08)
    m, s = c.m, c.skin
    c.flank([-0.84, 0.02, 0.96])
    c.floor()
    c.cabin(1.02, 0.36, -2.02, -2.32, 1.43, 0.655, [(0.075, 0.285), (0.315, 0.545), (0.585, 0.93)], crown=0.065, bow=0.09)
    c.sides.strip(m, "chrome", [0.135, 0.141], [0.05, 0.88], 0.004)
    c.cowl(1.02, 1.21)
    c.lid(1.217, L, 2.13)
    s.strip(m, "chrome", np.linspace(1.3, L - 0.02, 16), [2.985, 3.0], 0.010)
    s.sheet(m, paint, np.linspace(-L, -2.2, 5), np.linspace(2, 3, 14))
    for z0, z1, body in ((-L + 0.04, -1.84, 1), (-1.0, 1.06, 1), (1.90, L - 0.05, 1)):       # wood panels in a light frame
        z = np.linspace(z0, z1, 20)
        s.sheet(m, "car_wood", z, np.array([lerp(c.u_at(z, 0.44), c.u_at(z, 0.745), t) for t in np.linspace(0, 1, 7)]), 0.003, "aAbB", 0.003)
        for y in (0.43, 0.745):
            s.strip(m, "wood_trim", z, np.array([c.u_at(z, y), c.u_at(z, y + 0.024)]), 0.010)
    for z in (-0.84, 0.02, 0.96):
        s.sheet(m, "rubber", [z - 0.0035, z + 0.0035], np.linspace(c.u_at(z, 0.43), c.u_at(z, 0.77), 6), 0.0106)
    z = np.linspace(-L + 0.05, 0.98, 30)
    s.strip(m, "chrome", z, [1.80, 1.95], 0.006)
    for z in (0.14, -0.72):
        c.handle(z, 0.83)
    c.mirror(0.76)
    c.wipers((0.06,))
    c.interior(0.76, (0.04, -0.88), 0.31, -2.22, "seat_tan")
    cushion(m, "seat_tan", (0.02, 0.60, -2.15), (0.60, 0.64, -1.05), 0.018)            # load floor
    c.side_lamp(L - 0.24, 0.655, "lamp_amber")
    c.script(1.86, 1.62, 0.80, 2)
    c.grime()
    nose(c, L, 0.555, (0.545, 0.73), 0.076, 7)
    valance(c, L - 0.01, 1, 0.53)
    valance(c, -L + 0.01, -1, 0.53)
    deep = tail_panel(c, -L, 0.55)
    m.box("lamp_red", (0.70, 0.60, deep), (0.80, 0.86, deep - 0.045))
    m.box("lamp", (0.70, 0.555, deep), (0.80, 0.597, deep - 0.045))
    for x0, x1, y0, y1 in ((0.69, 0.70, 0.545, 0.87), (0.80, 0.81, 0.545, 0.87), (0.69, 0.81, 0.86, 0.87)):
        m.box("chrome", (x0, y0, deep), (x1, y1, deep - 0.055))
    m.box("car_wood", (0, 0.60, deep), (0.64, 0.86, deep - 0.006), skip="x")
    for y in (0.59, 0.86):
        m.box("wood_trim", (0, y, deep), (0.65, y + 0.02, deep - 0.014), skip="x")
    m.box("wood_trim", (0.64, 0.59, deep), (0.66, 0.88, deep - 0.014))
    c.bumper(L, 1, 0.48)
    c.bumper(-L, -1, 0.48)
    rack = 1.43 + 0.075
    for z in (-1.75, -1.15, -0.55, 0.05):                                             # roof rack
        m.tube("chrome", [(0, rack + 0.055, z), (0.52, rack + 0.045, z), (0.545, rack - 0.055, z)], 0.010, 8)
    m.tube("chrome", [(0.535, rack + 0.045, -1.85), (0.535, rack + 0.045, 0.15)], 0.012, 8)
    for z in c.wheels:
        car_wheel(m, float(c.width(z)) - 0.12, z, c.radius, 0.21, "cover")

    def centre():
        c.steering(0.76, 0.31)
        c.plate(L + 0.122, 1, 0.48)
        c.plate(deep - 0.012, -1, 0.73)
        cushion(c.m, "suitcase", (-0.42, rack + 0.06, -1.62), (0.30, rack + 0.27, -1.12), 0.03)
        cushion(c.m, "seat_blue", (-0.30, rack + 0.06, -1.02), (0.36, rack + 0.22, -0.60), 0.03)
        for x in (-0.25, 0.14):
            c.m.box("rubber", (x, rack + 0.055, -1.625), (x + 0.03, rack + 0.274, -1.115))
        c.m.tube("steel", [(-0.80, 0.92, 1.36), (-0.80, 1.62, 1.24)], [0.004, 0.002], 6)
    return c.finish(centre)


def pickup(name, paint):
    L, back, bed, rim = 2.60, -0.62, 0.66, 1.055
    c = Car(name, paint, 2 * L,
            curve((-L, 0.945), (-1.6, 0.955), (0, 0.955), (1.6, 0.955), (2.2, 0.945), (L, 0.915)),
            curve((-L, 1.07), (-0.6, 1.07), (0.8, 1.07), (1.6, 1.06), (L, 1.02)),
            curve((-L, 1.075), (-0.6, 1.08), (0.9, 1.125), (1.6, 1.115), (L, 1.06)),
            curve((-L, 0.42), (-1.0, 0.35), (1.0, 0.35), (L, 0.42)), (-1.55, 1.62), 0.385, bow=0.05, rake=0.03)
    m, s = c.m, c.skin
    c.flank([back, 0.98])
    c.floor()
    c.cabin(1.00, 0.64, -0.46, -0.56, 1.74, 0.72, [(0.09, 0.83)], crown=0.06, bow=0.07, lid="car_cream")
    c.sides.strip(m, "chrome", [0.27, 0.285], [0.05, 0.88], 0.004)
    c.cowl(1.00, 1.18)
    c.lid(1.187, L, 2.12)
    s.sheet(m, paint, [-0.60, -0.50], np.linspace(2, 3, 12), folds="a", depth=0.5)
    for z0, z1 in ((-L + 0.03, -1.55 - 0.47), (-1.08, back - 0.01), (back + 0.01, 0.97), (0.99, 1.15), (2.10, L - 0.03)):
        z = np.linspace(z0, z1, 20)
        for y in (0.70, 0.74):
            s.strip(m, "trim", z, np.array([c.u_at(z, y), c.u_at(z, y + 0.012)]), 0.007)
    # the bed: its rail, walls, ribbed floor and tailgate
    z = np.linspace(-L + 0.03, back - 0.03, 24)
    rail, inner = c.deck_edge(z), 0.80
    top = c.belt(z)
    oriented(m, paint, [stack(rail, top, z), stack(inner, top, z)], np.broadcast_to([0.0, 1, 0], (2, 24, 3)))
    oriented(m, paint, [stack(inner, top, z), stack(inner, bed, z)], np.broadcast_to([-1.0, 0, 0], (2, 24, 3)))
    m.box(paint, (0, bed - 0.02, back - 0.06), (0.88, rim, back - 0.03), skip="x")
    m.box(paint, (0, bed - 0.02, -L + 0.02), (inner, bed, back - 0.03), skip="x")
    for k in range(9):
        cushion(m, paint, (0.03 + k * 0.088, bed - 0.02, -L + 0.10), (0.078 + k * 0.088, bed + 0.014, back - 0.07), 0.012)
    cushion(m, paint, (0.56, bed - 0.02, -1.55 - 0.44), (inner + 0.04, bed + 0.21, -1.55 + 0.44), 0.10)
    c.handle(-0.40, 0.95)
    c.mirror(0.74, 0.17)
    c.wipers((0.06,))
    c.interior(0.78, (-0.30,), 0.50, -0.46, "seat_tan")
    c.side_lamp(L - 0.22, 0.80, "lamp_amber")
    c.script(1.10, 0.86 + 0.14, 0.87, 4)
    c.grime(0.26)
    nose(c, L, 0.68, (0.70,), 0.092, 6)
    valance(c, L - 0.01, 1, 0.66)
    valance(c, -L + 0.05, -1, 0.66)
    m.box(paint, (0, bed - 0.03, -L + 0.02), (0.785, rim, -L + 0.075), skip="x")      # tailgate
    m.box("car_cream", (0, 0.76, -L + 0.02), (0.72, 0.97, -L + 0.016), skip="x")
    for y in (0.75, 0.97):
        m.box("chrome", (0, y, -L + 0.02), (0.73, y + 0.012, -L + 0.008), skip="x")
    m.box("rubber", (0.785, bed - 0.03, -L + 0.03), (0.795, rim, -L + 0.07))
    m.box(paint, (0.795, bed - 0.06, -L + 0.004), (0.925, rim + 0.012, -L + 0.09))
    m.box("lamp_red", (0.815, 0.74, -L + 0.004), (0.900, 0.93, -L - 0.016))
    m.box("lamp", (0.815, 0.685, -L + 0.004), (0.900, 0.737, -L - 0.016))
    c.bumper(L, 1, 0.59, 0.15, guards=0.36)
    c.bumper(-L, -1, 0.56, 0.14, wrap=0.12, guards=0)
    for z in c.wheels:
        car_wheel(m, float(c.width(z)) - 0.125, z, c.radius, 0.225, "steel")

    def centre():
        c.fuel_door(-0.86, 0.88)
        c.steering(0.78, 0.50)
        c.plate(L + 0.122, 1, 0.59)
        c.plate(-L - 0.122, -1, 0.56)
        c.m.tube("steel", [(-0.86, 1.06, 1.30), (-0.86, 1.80, 1.20)], [0.004, 0.002], 6)
    return c.finish(centre)
