# Trees, shrubs, flowers and grass. Every function returns a Mesh standing on the origin.
import math
import numpy as np
from gltf import Mesh, UP, cross, unit, vec


def card(m, material, centre, direction, normal, size, outward=None):
    """A leaf card held by its stem: V runs along direction. outward: the side its front faces."""
    d = unit(direction)
    side = unit(cross(d, normal))
    c, w, h = np.asarray(centre, float), side * size / 2, d * size
    if outward is not None and np.dot(cross(w, h), outward) < 0:
        w = -w
    m.face(material, [c - w, c + w, c + w + h, c - w + h], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])


def random_direction(rng):
    v = rng.standard_normal(3)
    return v / np.linalg.norm(v)


def root_angles(kind):
    """Where the roots leave the trunk of a kind of tree, in its own frame."""
    rng, count = np.random.default_rng(sum(map(ord, kind))), 5 if "young" in kind else 7
    return [2 * math.pi * (k + rng.uniform(-0.28, 0.28)) / count for k in range(count)]


def trunk(m, name, bark, path, radii, seed):
    """Bark in relief: braided ridges, a foot that spreads into the roots, moss on one side, a knot or two."""
    rng, path = np.random.default_rng(seed), np.array(path)
    top, sides = path[-1, 1], 88
    ys = np.concatenate([np.linspace(-0.15, 0.6, 30), np.linspace(0.63, 1.6, 22), np.linspace(1.7, top, 14)])
    centre, r = np.stack([np.interp(ys, path[:, 1], path[:, 0]), ys, np.interp(ys, path[:, 1], path[:, 2])], 1), np.interp(ys, path[:, 1], radii)
    a, wave = -2 * math.pi * np.arange(sides) / sides, rng.uniform(0, 6.28, 8)
    A, Y = np.meshgrid(a, ys)
    foot = np.exp(-np.maximum(Y, 0) / 0.17)
    lobes = sum(np.exp(-(((A - b + math.pi) % (2 * math.pi) - math.pi) / (0.20 + 0.10 * foot)) ** 2) for b in root_angles(name))
    braid = np.abs(np.sin(9 * A + 1.1 * np.sin(2.6 * Y + wave[0]) + 0.6 * np.sin(8 * Y + 2 * A + wave[1]))) ** 0.7
    braid = 0.6 * braid + 0.4 * np.abs(np.sin(14 * A - 1.3 * np.sin(3.4 * Y + wave[2]) + 0.5 * np.sin(13 * Y + wave[3]))) ** 0.7
    lumps = np.sin(2 * A + 1.4 * Y + wave[4]) + 0.7 * np.sin(3 * A - 2.3 * Y + wave[5])
    R = r[:, None] * (1 + 0.25 * foot + 0.045 * lumps) + 0.17 * (radii[0] / 0.19) * foot * lobes + 0.016 * (braid - 0.6) * (1 if bark == "bark" else 0.45)
    for _ in range(2):                      # where a branch was
        b, y, wide = rng.uniform(0, 6.28), rng.uniform(0.7, 1.7), rng.uniform(0.05, 0.08)
        d = np.hypot(((A - b + math.pi) % (2 * math.pi) - math.pi) * r[0], Y - y) / wide
        R += 0.030 * np.exp(-((d - 0.9) / 0.4) ** 2) - 0.012 * np.exp(-(d / 0.5) ** 2)
    P = centre[:, None] + np.stack([np.cos(A) * R, np.zeros_like(A), np.sin(A) * R], 2)
    around_ = np.arange(sides + 1) / sides * 0.9 * max(1, round(2 * math.pi * radii[0] / 0.9))     # whole tiles: no seam
    m.grid(bark, P, [[(u, -y) for u in around_] for y in ys], closed=True)
    half, low = slice(0, sides // 2 + 1), ys < 1.0
    out = np.stack([np.cos(A), np.zeros_like(A), np.sin(A)], 2)
    m.grid("moss", (P + 0.005 * out)[low][:, half], [[(k / (sides // 2), 1 - (y + 0.15) / 1.15) for k in range(sides // 2 + 1)] for y in ys[low]])


def tree(name, leaves, seed, height=8.0, spread=1.0, cards=2600, size=0.55, girth=0.19, bark="bark"):
    m, rng = Mesh(name), np.random.default_rng(seed)
    tips = []

    def branch(start, direction, length, radius, level):
        points, radii, p, d = [start], [radius], start, unit(direction)
        steps = 5 if level < 2 else 3
        for i in range(steps):
            d = unit(d + random_direction(rng) * 0.16 + UP * 0.07)
            p = p + d * length / steps
            points.append(p)
            radii.append(radius * (1 - 0.55 * (i + 1) / steps))
            if level >= 2:
                tips.append(p)
        if level == 0:
            trunk(m, name, bark, points, radii, seed)
        else:
            m.tube(bark, points, radii, sides=(12, 8, 5, 4)[level], caps=False)
        if level == 3:
            return
        for i in range((6, 5, 4)[level]):
            t = rng.uniform(0.80, 1.0) if level == 0 else rng.uniform(0.3, 1.0)
            k = min(int(t * (len(points) - 1)), len(points) - 2)
            at = points[k] + (points[k + 1] - points[k]) * (t * (len(points) - 1) - k)
            turn = i * 2.4 + rng.uniform(-0.4, 0.4)
            out = unit(cross(d, [math.cos(turn), 0.1, math.sin(turn)])) * spread
            branch(at, d * (1.15 if level == 0 else 0.7) + out, length * rng.uniform(0.52, 0.72), radii[min(k + 1, len(radii) - 1)] * 0.72, level + 1)

    branch(vec(0, -0.15, 0), UP, height * 0.46, girth, 0)
    tips = np.array(tips)
    middle = tips.mean(0) - [0, height * 0.12, 0]
    for _ in range(cards):
        at = tips[rng.integers(len(tips))] + random_direction(rng) * rng.uniform(0, 0.38)
        out = unit(at - middle)
        card(m, leaves, at, out * 0.5 + random_direction(rng) + UP * -0.15, random_direction(rng), size * rng.uniform(0.7, 1.2), out + random_direction(rng) * 0.35)
    return m


def bough(m, start, out, long, width, rise, droop, hollow=0.42):
    """A spray of needles that leaves the trunk, sags, lifts its tip and hangs on both sides."""
    side = unit(cross(out, UP))
    rows, uv, normals = [], [], []
    for t in np.linspace(0, 1, 4):
        spine = start + out * long * t + UP * long * (rise * t - droop * t * t + 0.35 * droop * t ** 4)
        rows.append([spine + side * width * c / 2 - UP * abs(c) ** 1.4 * hollow * width for c in (-1, 0, 1)])
        uv.append([(0.5 + c / 2, 1 - t) for c in (-1, 0, 1)])
        normals.append([unit(UP * 0.7 + out * (0.3 + 0.5 * t) + side * c * 0.6) for c in (-1, 0, 1)])
    m.grid("pine_spray", rows, uv, normals=normals)


def conifer(name, seed, height=9.0, radius=2.1):
    """Whorls of boughs around a straight trunk, bare below, each year's shorter than the last."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    lean = rng.uniform(-0.012, 0.012, 2)
    trunk = lambda y: vec(lean[0] * y, y, lean[1] * y)
    m.tube("bark", [trunk(-0.15), trunk(0.12), trunk(0.5), trunk(height * 0.5), trunk(height * 0.985)], [0.30, 0.215, 0.18, 0.105, 0.012], 12, caps=False)
    for _ in range(14):                     # dead twigs under the crown
        a, y = rng.uniform(0, 2 * math.pi), rng.uniform(0.5, 1.3)
        out = vec(math.cos(a), -0.15, math.sin(a))
        m.tube("bark", [trunk(y), trunk(y) + out * rng.uniform(0.3, 0.7)], [0.014, 0.003], 4, caps=False)
    y, turn = 0.95, 0.0
    while y < height * 0.965:
        t = y / height
        reach = radius * (1 - t) ** 0.78 * (0.75 + 0.25 * min(1, (y - 0.6) / 1.2)) + 0.16
        count = 7 if t < 0.6 else 6 if t < 0.85 else 5
        turn += 0.55
        for k in range(count):
            a = turn + 2 * math.pi * (k + rng.uniform(-0.18, 0.18)) / count
            out, long = vec(math.cos(a), 0, math.sin(a)), reach * rng.uniform(0.82, 1.14)
            rise, droop = -0.10 + 0.75 * t + rng.uniform(-0.06, 0.06), 0.42 * (1 - 0.6 * t)
            start = trunk(y + rng.uniform(-0.07, 0.07)) + out * 0.05
            spine = lambda f: start + out * long * f + UP * long * (rise * f - droop * f * f + 0.35 * droop * f ** 4)
            if long > 0.5:
                m.tube("bark", [spine(f) - UP * 0.012 for f in (0, 0.3, 0.6)], [0.028 * (1 - t) + 0.008, 0.014, 0.005], 5, caps=False)
            bough(m, start + out * long * 0.10, out, long * 0.95, long * 0.62 + 0.12, rise, droop)
            for f, s in ((0.18, 1), (0.30, -1), (0.48, 1), (0.60, -1)):         # side shoots, one above the other
                if long > 0.7:
                    along = unit(out + cross(UP, out) * s * rng.uniform(0.65, 0.95))
                    bough(m, spine(f) + UP * rng.uniform(-0.05, 0.03), along, long * (0.62 - 0.35 * f), long * 0.36 + 0.10, rise * 0.8, droop, 0.55)
        y += (0.36 - 0.15 * t) * (height / 9.0) ** 0.5
    for k in range(3):                      # the leader
        a = k * 2.1
        bough(m, trunk(height * 0.93), unit(vec(math.cos(a) * 0.25, 1, math.sin(a) * 0.25)), 0.55, 0.30, 0, 0, 0.05)
    return m


def shrub(name, leaves, seed, radius=(0.55, 0.5, 0.55), cards=420, size=0.24, square=2.0):
    """Leaves on a superellipsoid: square 2 is a ball, higher a clipped hedge."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    r = np.array(radius)
    for k in range(6):
        a = k * 1.05
        m.tube("bark", [vec(0, -0.05, 0), vec(math.cos(a) * r[0] * 0.5, r[1] * 1.1, math.sin(a) * r[2] * 0.5)], [0.018, 0.008], 4, caps=False)
    for _ in range(cards):
        n = random_direction(rng)
        k = (np.abs(n) ** square).sum() ** (-1 / square)
        at = n * k * r * rng.uniform(0.72, 0.98) + [0, r[1], 0]
        out = unit(np.sign(n) * np.abs(n * k) ** (square - 1) / r)
        card(m, leaves, at, out * 0.6 + random_direction(rng) + UP * 0.3, random_direction(rng), size * rng.uniform(0.75, 1.2), out + random_direction(rng) * 0.3)
    return m


def cypress(name, seed, height=3.2):
    m, rng = Mesh(name), np.random.default_rng(seed)
    m.cylinder("bark", (0, -0.05, 0), 0.06, height * 0.5, 6)
    for _ in range(1700):
        y, a = rng.random() ** 1.2, rng.uniform(0, 2 * math.pi)
        out = vec(math.cos(a), 0, math.sin(a))
        r = 0.46 * math.sin(math.pi * min(1, 0.22 + 0.78 * y)) ** 0.8 + 0.03
        card(m, "cypress", out * r * rng.uniform(0.6, 1) + UP * (y * height * 0.92), UP + out * 0.35 + random_direction(rng) * 0.2, out + random_direction(rng) * 0.4, 0.27, out + UP * 0.2)
    return m


def flowers(name, seed, petal, count=22, height=0.3, spread=0.32, head=0.045, centre="plastic_yellow"):
    m, rng = Mesh(name), np.random.default_rng(seed)
    for _ in range(count):
        a, d = rng.uniform(0, 2 * math.pi), spread * math.sqrt(rng.random())
        foot = vec(math.cos(a) * d, -0.01, math.sin(a) * d)
        top = foot + vec(math.cos(a) * 0.06, height * rng.uniform(0.7, 1.15), math.sin(a) * 0.06)
        m.tube("stem", [foot, (foot + top) / 2 + random_direction(rng) * 0.012, top], 0.0028, 3, caps=False)
        for k in range(3):
            t, turn = rng.uniform(0.1, 0.6), rng.uniform(0, 6.28)
            p, out = foot + (top - foot) * t, vec(math.cos(turn), 0.7, math.sin(turn))
            w = cross(UP, out) * 0.14
            leaf = height * 0.4
            m.face("stem", [p, p + out * leaf * 0.5 + w * leaf, p + out * leaf, p + out * leaf * 0.5 - w * leaf])
        n = unit(UP + random_direction(rng) * 0.5)
        x = unit(cross(n, [1, 0.1, 0]))
        z = cross(x, n)
        for k in range(7):
            b = 2 * math.pi * k / 7
            r, s = x * math.cos(b) + z * math.sin(b), -x * math.sin(b) + z * math.cos(b)
            points = [top, top + r * head * 0.6 - s * head * 0.33 + n * 0.006, top + r * head * 1.1 + n * 0.002, top + r * head * 0.6 + s * head * 0.33 + n * 0.006]
            m.face(petal, points)
            m.face(petal, points[::-1])
        m.sphere(centre, top + n * 0.004, head * 0.28, 6)
    return m


def sunflower(name, seed, height=1.7):
    m, rng = Mesh(name), np.random.default_rng(seed)
    m.tube("stem", [(0, -0.02, 0), (0.02, height * 0.6, 0), (0.0, height, 0.05)], [0.016, 0.013, 0.010], 7)
    for k in range(9):
        a, y = k * 2.4, height * (0.15 + 0.075 * k)
        out = vec(math.cos(a), 0.25, math.sin(a))
        side, p = cross(UP, out) * 0.10, vec(0, y, 0)
        m.face("stem", [p, p + out * 0.17 + side, p + out * 0.34 - UP * 0.06, p + out * 0.17 - side])
    with m.at(0, height, 0.05, pitch=1.15):
        for ring in (0, 1):
            for k in range(20):
                b = 2 * math.pi * (k + ring * 0.5) / 20
                r, s = vec(math.cos(b), 0, math.sin(b)), vec(-math.sin(b), 0, math.cos(b))
                points = [r * 0.08, r * 0.13 + s * 0.02, r * 0.20 + UP * (0.02 + ring * 0.02), r * 0.13 - s * 0.02]
                m.face("plastic_yellow", points[::-1])
                m.face("plastic_yellow", points)
        m.lathe("soil", [(0.02, -0.03), (0.09, -0.01), (0.092, 0.012), (0.05, 0.026), (0, 0.028)], 18)
    return m


def vegetable(name, seed, kind):
    m, rng = Mesh(name), np.random.default_rng(seed)
    if kind == "lettuce":
        for k in range(26):
            a, r = k * 2.4, 0.03 + 0.0045 * k
            out = vec(math.cos(a), 0, math.sin(a))
            side = cross(UP, out) * (0.03 + 0.0018 * k)
            lift = 0.13 - 0.003 * k
            p = out * r * 0.4
            m.face("plastic_green" if k % 4 == 0 else "blade", [p, p + out * r * 0.8 + side + UP * lift * 0.7, p + out * r * 1.3 + UP * lift, p + out * r * 0.8 - side + UP * lift * 0.7])
    elif kind == "tomato":
        for a in (0, 2.09, 4.19):
            m.cylinder("steel", (0.16 * math.cos(a), 0, 0.16 * math.sin(a)), 0.003, 1.0, 5)
        for y in (0.3, 0.62, 0.95):
            m.tube("steel", [(0.16 * math.cos(a), y, 0.16 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 17)], 0.003, 4, caps=False)
        m.tube("stem", [(0, 0, 0), (0.02, 0.5, 0), (0, 1.0, 0.02)], 0.008, 5)
        for _ in range(90):
            a, y = rng.uniform(0, 6.28), rng.uniform(0.12, 1.05)
            out = vec(math.cos(a), 0, math.sin(a))
            card(m, "leaves_small", UP * y + out * 0.03, out + UP * rng.uniform(-0.5, 0.4), random_direction(rng), 0.22, out + UP * 0.4)
        for _ in range(11):
            a = rng.uniform(0, 6.28)
            m.sphere("plastic_red", (0.13 * math.cos(a), rng.uniform(0.2, 0.85), 0.13 * math.sin(a)), 0.030, 10)
    else:                                   # pumpkin
        rows = [[((1 + 0.10 * abs(math.cos(5 * a))) * 0.17 * math.sin(b) * math.cos(-a), 0.12 - 0.12 * math.cos(b), (1 + 0.10 * abs(math.cos(5 * a))) * 0.17 * math.sin(b) * math.sin(-a))
                 for a in np.linspace(0, 2 * math.pi, 40, endpoint=False)] for b in np.linspace(0.05, math.pi - 0.15, 10)]
        m.grid("plastic_orange", rows, closed=True)
        m.tube("stem", [(0, 0.21, 0), (0.01, 0.27, 0), (0.04, 0.30, 0)], 0.014, 6)
    return m


def blade(foot, half, middle, tip):
    """A bent blade for Mesh.face, which fans from the first point: from the bend, or the triangles would fill its curve."""
    return [middle - half * 0.8, foot - half, foot + half, middle + half * 0.8, tip]


SHADES = ("blade", "blade_lush", "blade_dry", "straw")     # the columns of the grass_blade texture


def grass_blade(m, shade, foot, half, middle, tip, normal):
    """One material for all of them: a patch of grass is a single instance."""
    u = (SHADES.index(shade) + 0.5) / 4
    m.face("grass_blade", blade(foot, half, middle, tip), [(u, 0.4), (u, 1), (u, 1), (u, 0.4), (u, 0)], [normal] * 5)


def grass_patch(name, seed, side=1.0, blades=1150, dry=0.13, lush=0.0):
    """Mown lawn at RC scale: every blade is there, in clumps, over the dead ones that lie flat."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    clumps = [(rng.uniform(-side / 2, side / 2, 2), rng.uniform(0.85, 1.55), rng.random()) for _ in range(int(26 * side * side))]
    for i in range(blades):
        a, kind = rng.uniform(0, 2 * math.pi), rng.random()
        across, along = vec(math.cos(a), 0, math.sin(a)), vec(-math.sin(a), 0, math.cos(a))
        x, z = rng.uniform(-side / 2, side / 2, 2)
        tall, tint = rng.uniform(0.8, 1.1), 0.5
        if i % 5 < 2:
            (cx, cz), tall, tint = clumps[i % len(clumps)]
            x, z = np.clip((cx + rng.normal(0, 0.035), cz + rng.normal(0, 0.035)), -side / 2, side / 2)
        p, w = vec(x, -0.012, z), across * rng.uniform(0.0018, 0.0034)
        if kind < 0.13:                     # thatch
            q, long = p + UP * rng.uniform(0.013, 0.022), along * rng.uniform(0.025, 0.05)
            grass_blade(m, "straw", q, w, q + long * 0.6 + UP * 0.003, q + long + UP * 0.004, UP)
            continue
        height, lean = rng.uniform(0.032, 0.060) * tall, along * rng.uniform(0.004, 0.034)
        if kind > 0.994:                    # gone to seed
            top = p + UP * rng.uniform(0.075, 0.12) + lean
            for wide in (across, along):
                grass_blade(m, "straw", p, wide * 0.0009, (p + top) / 2, top, UP)
                grass_blade(m, "straw", top - UP * 0.022, wide * 0.0008, top - UP * 0.010 + wide * 0.0012, top, UP)
            continue
        middle, tip = p + UP * height * 0.6 + lean * 0.35, p + UP * height * (1 - 0.25 * (kind > 0.8)) + lean * (1 + 0.8 * (kind > 0.8))
        n = unit(UP + lean * 12)
        pick = rng.random() * 0.75 + tint * 0.25
        grass_blade(m, "blade_dry" if pick < dry else "blade_lush" if pick > 1 - lush else "blade", p, w, middle, tip, n)
    return m


def fringe(name, seed, long=0.5, blades=105):
    """The edge of a lawn, along X: grass that hangs over towards +Z."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    for _ in range(blades):
        x, reach, high = rng.uniform(-long / 2, long / 2), rng.uniform(0.02, 0.085), rng.uniform(0.018, 0.045)
        p = vec(x, -0.012, rng.uniform(-0.05, 0.008))
        lean = vec(rng.normal(0, 0.5), 0, 1)
        w = unit(cross(UP, lean)) * rng.uniform(0.0018, 0.0034)
        middle, tip = p + UP * (high + 0.012) + lean * reach * 0.4, p + UP * (0.012 + high * rng.uniform(0.2, 0.9)) + lean * reach
        pick = rng.random()
        grass_blade(m, "straw" if pick < 0.2 else "blade", p, w, middle, tip, unit(UP + lean * 0.5))
    return m


def pair(name, one, other, x=0.0, z=0.0):
    """Two of them end to end in one mesh, each x and z from the middle: half the objects."""
    m = Mesh(name)
    m.stamp(one, x, 0, z)
    m.stamp(other, -x, 0, -z)
    return m


def reeds(name, seed, count=34, height=1.0):
    """Cattails: long blades in a clump, a few brown heads."""
    m, rng = Mesh(name), np.random.default_rng(300 + seed)
    for k in range(count):
        a, d = rng.uniform(0, 6.28), 0.16 * math.sqrt(rng.random())
        foot, lean = vec(math.cos(a) * d, -0.06, math.sin(a) * d), vec(math.cos(a), 0, math.sin(a)) * rng.uniform(0.05, 0.38)
        h = height * rng.uniform(0.55, 1.0)
        if k % 7 == 0:
            top = foot + lean * 0.35 + UP * h * 1.12
            m.tube("stem", [foot, (foot + top) / 2 + lean * 0.03, top], 0.004, 4, caps=False)
            m.tube("acorn", [top - UP * 0.15, top - UP * 0.145, top - UP * 0.03, top - UP * 0.02], [0.004, 0.014, 0.014, 0.004], 8)
            continue
        side = cross(UP, unit(lean)) * rng.uniform(0.007, 0.012)
        middle, tip = foot + lean * 0.35 + UP * h * 0.6, foot + lean + UP * h * rng.uniform(0.85, 1.0)
        grass_blade(m, SHADES[int(rng.integers(3))], foot, side, middle, tip, unit(UP + lean))
    return m


def pebble(m, material, at, r, rng):
    """Half buried, no two alike."""
    a = -np.arange(5) * math.pi / 2.5 + rng.uniform(0, 1)
    wide = r * rng.uniform(0.75, 1.25, 5)
    ring = lambda f, y: at + np.stack([np.cos(a) * wide * f, np.full(5, y), np.sin(a) * wide * f], 1)
    high = r * rng.uniform(0.38, 0.65)
    tone = rng.random(2) * 10               # its own spot of the texture
    uv = [[tone + (f * math.cos(b) * r, f * math.sin(b) * r) for b in np.linspace(0, 2 * math.pi, 6)] for f in (1, 0.8, 0.02)]
    m.grid(material, [ring(1, -0.3 * r), ring(0.82, 0.65 * high), ring(0.02, high)], uv, closed=True)


def gravel_patch(name, seed, side=0.5, count=120):
    """The stones of the lane that stand out, on half a metre."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    for _ in range(count):
        x, z = rng.uniform(-side / 2, side / 2, 2)
        pebble(m, "pebbles", vec(x, 0, z), 0.0035 + 0.011 * rng.random() ** 3, rng)
    return m


def fallen_leaf(name, material, seed, size=0.085):
    """One dead leaf, curled, lying on the origin."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    curl, cup, twist = rng.uniform(0.10, 0.28), rng.uniform(0.05, 0.22), rng.uniform(-0.12, 0.12)
    grid = np.linspace(-0.5, 0.5, 4)
    rows = [[(x * size, (cup * (2 * x) ** 2 + curl * (2 * z) ** 2 * (0.4 if z > 0 else 1) + twist * 4 * x * z) * size * 0.8, -z * size) for x in grid] for z in grid]
    m.grid(material, rows, [[(x + 0.5, 0.5 - z) for x in grid] for z in grid])
    return m


def leaf_drift(name, colors, seed, count, long=1.3, wide=0.30):
    """Blown against a kerb that stands on the side of +X, thicker there."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    for _ in range(count):
        near = rng.random() ** 0.6
        x, z = (near - 0.62) * wide, rng.normal(0, 0.27) * long
        n = unit(random_direction(rng) * 0.55 + UP - vec(0.35 * near, 0, 0))
        d, size = unit(cross(n, random_direction(rng))), rng.uniform(0.07, 0.115)
        thick = max(0, 1 - (z / long * 1.7) ** 2)
        card(m, colors[0] if rng.random() < 0.6 else colors[1], vec(x, 0.008 + 0.055 * near ** 2 * thick * rng.random(), z) - d * size / 2, d, n, size, UP)
    return m


def grit(name, seed, long=0.9, wide=0.26):
    """Pebbles, bits of twig, an acorn."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    spot = lambda: (rng.uniform(-wide / 2, wide / 2), rng.normal(0, 0.25) * long)
    for _ in range(26):
        (x, z), r = spot(), rng.uniform(0.0025, 0.007)
        pebble(m, "pebbles", vec(x, 0.1 * r, z), 1.25 * r, rng)
    for _ in range(5):
        (x, z), a, l = spot(), rng.uniform(0, 6.28), rng.uniform(0.03, 0.09)
        d = vec(math.cos(a), 0, math.sin(a)) * l
        m.tube("bark", [vec(x, 0.005, z) - d, vec(x, 0.008, z) + d * 0.1 + UP * 0.003, vec(x, 0.004, z) + d], [0.0025, 0.0022, 0.001], 4, caps=False)
    for _ in range(2):
        x, z = spot()
        with m.at(x, 0.008, z, rng.uniform(0, 6), pitch=1.4):
            m.lathe("bark", [(0.001, -0.012), (0.007, -0.008), (0.0085, 0.0), (0.008, 0.006)], 8)
            m.lathe("bark", [(0.0095, 0.004), (0.009, 0.010), (0.003, 0.014), (0.001, 0.018)], 8)
    return m


def twig(name, seed):
    """Fallen from a tree, forked."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    def stick(p, a, long, r, depth):
        points = [p]
        for _ in range(4):
            a += rng.normal(0, 0.22)
            points.append(points[-1] + vec(math.cos(a), rng.uniform(-0.03, 0.05), math.sin(a)) * long / 4)
        m.tube("bark", points, np.linspace(r, r * 0.35, 5), 5, caps=False)
        if depth:
            for k in (1, 2, 3)[:depth + 1]:
                stick(points[k], a + rng.choice([-1, 1]) * rng.uniform(0.5, 0.9), long * rng.uniform(0.3, 0.55), r * 0.55, depth - 1)
    long = rng.uniform(0.22, 0.48)
    stick(vec(-long / 2, 0.012, 0), 0.0, long, rng.uniform(0.004, 0.007), 1)
    return m


def tuft(name, seed, blades=46, radius=0.055):
    """Grass that escaped the mower."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    for _ in range(blades):
        a, r = rng.uniform(0, 6.28), radius * math.sqrt(rng.random())
        out = vec(math.cos(a), 0, math.sin(a))
        foot, high, lean = out * r - UP * 0.01, rng.uniform(0.07, 0.17), rng.uniform(0.02, 0.09)
        w = cross(UP, out) * rng.uniform(0.0016, 0.0028)
        p, q, tip = foot, foot + UP * high * 0.62 + out * lean * 0.35, foot + UP * high * 0.9 + out * lean
        n = unit(UP * 0.8 + out * 0.6)
        grass_blade(m, "blade_dry" if rng.random() < 0.3 else "blade", p, w, q, tip, n)
    return m


def clover(name, seed, count=170, radius=0.42):
    m, rng = Mesh(name), np.random.default_rng(seed)
    for k in range(count):
        a, r = rng.uniform(0, 6.28), radius * math.sqrt(rng.random())
        c, turn, size = vec(math.cos(a) * r, rng.uniform(0.030, 0.052), math.sin(a) * r), rng.uniform(0, 6.28), rng.uniform(0.009, 0.014)
        if k % 11 == 0:                     # in flower
            m.sphere("plastic_white" if k % 22 else "clover_flower", c + UP * 0.016, 0.0075, 6)
            continue
        for leaf in range(3):
            b = turn + leaf * 2.094
            out = vec(math.cos(b), 0.22, math.sin(b))
            side = unit(cross(UP, out)) * size * 0.55
            m.face("blade_lush", [c, c + out * size * 0.6 + side, c + out * size * 1.25, c + out * size * 0.6 - side][::-1])
    return m


def dandelion(name, seed):
    """A flat rosette, a few flowers, one gone to seed."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    for k in range(11):
        a, long = k * 2.4, rng.uniform(0.07, 0.12)
        out = vec(math.cos(a), 0, math.sin(a))
        side = cross(UP, out) * 0.011
        m.face("stem", [UP * 0.006, out * long * 0.6 + side + UP * 0.030, out * long + UP * 0.012, out * long * 0.6 - side + UP * 0.030])
    for k in range(int(rng.integers(2, 5))):
        a = rng.uniform(0, 6.28)
        top = vec(math.cos(a) * 0.03, rng.uniform(0.06, 0.12), math.sin(a) * 0.03)
        m.tube("stem", [(0, 0, 0), top * [0.4, 0.6, 0.4], top], 0.0016, 4, caps=False)
        if k == 0:
            m.sphere("seed_head", top, 0.016, 8)
        else:
            m.lathe_at("plastic_yellow", top, [(0.004, -0.004), (0.015, 0.002), (0.012, 0.007), (0, 0.008)], 10)
    return m


def mushrooms(name, seed):
    m, rng = Mesh(name), np.random.default_rng(seed)
    for _ in range(7):
        x, z, h = rng.normal(0, 0.05), rng.normal(0, 0.05), rng.uniform(0.03, 0.07)
        r = h * rng.uniform(0.35, 0.55)
        m.lathe_at("paint_cream", (x, 0, z), [(h * 0.11, -0.01), (h * 0.09, h * 0.85)], 8)
        m.lathe_at("mushroom", (x, 0, z), [(h * 0.08, h * 0.80), (r, h * 0.78), (r * 0.9, h * 0.95), (r * 0.5, h * 1.12), (0, h * 1.17)], 12)
    return m


def wreath(name, seed, radius=0.19):
    """Autumn leaves around a ring, for a door."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    m.tube("bark", [vec(radius * math.cos(a), radius * math.sin(a), 0.03) for a in np.linspace(0, 2 * math.pi, 25)], 0.022, 6, caps=False)
    for k in range(95):
        a = rng.uniform(0, 6.28)
        out = vec(math.cos(a), math.sin(a), 0)
        round_ = vec(-math.sin(a), math.cos(a), 0)
        side = rng.uniform(-1, 1)
        at = out * (radius + side * 0.035) + vec(0, 0, 0.045 + 0.02 * rng.random())
        card(m, ("leaf_red", "leaf_orange", "leaf_yellow", "leaf_brown")[rng.integers(4)], at, round_ + out * side, unit(vec(0, 0, 1) + random_direction(rng) * 0.5), rng.uniform(0.06, 0.09), vec(0, 0, 1))
    for k in range(9):
        a = rng.uniform(0, 6.28)
        m.sphere("plastic_red", (radius * math.cos(a), radius * math.sin(a), 0.07), 0.009, 6)
    return m


ROOFS = {"ranch": ((-7.5, 2.5, -8.2, 0.0), "x", 2.85, 0.38, 0.45), "colonial": ((-7.0, 4.0, -8.2, 0.0), "x", 5.6, 0.5, 0.45), "midcentury": ((-8.5, 2.5, -8.0, 0.0), "z", 2.9, 0.13, 1.0)}      # walls, ridge, eave, pitch, overhang


def roof_leaves(name, kind, seed, count=260):
    """What fell on the roof and slid towards the gutter."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    (x0, x1, z0, z1), ridge, eave, pitch, over = ROOFS[kind]
    if ridge == "z":
        x0, x1, z0, z1 = z0, z1, x0, x1
    middle, half = (z0 + z1) / 2, (z1 - z0) / 2 + over
    for _ in range(count):
        down, side, along = rng.random() ** 0.35, rng.choice([-1, 1]), rng.uniform(x0, x1)
        across = middle + side * half * down * 0.985
        y = eave + ((z1 - z0) / 2 - abs(across - middle)) * pitch + 0.142
        p, n = vec(along, y, across), unit(vec(0, 1, side * pitch))
        if ridge == "z":
            p, n = vec(across, y, along), unit(vec(side * pitch, 1, 0))
        lean = unit(n + random_direction(rng) * 0.22)
        card(m, ("leaf_red", "leaf_orange", "leaf_yellow", "leaf_brown")[rng.integers(4)], p, cross(lean, random_direction(rng)), lean, rng.uniform(0.09, 0.13), UP)
    return m


def leaf_litter(name, colors, seed, count, radius=0.75):
    """Leaves lying where they fell, on top of the grass."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    for _ in range(count):
        r, a = radius * math.sqrt(rng.random()), rng.uniform(0, 2 * math.pi)
        n = unit(random_direction(rng) * 0.35 + UP)
        d = cross(n, random_direction(rng))
        size = rng.uniform(0.075, 0.125)
        card(m, rng.choice((*colors, "leaf_brown"), p=(0.52, 0.26, 0.22)), vec(r * math.cos(a), rng.uniform(0.004, 0.02), r * math.sin(a)) - unit(d) * size / 2, d, n, size, UP)
    return m


def leaf_pile(name, seed, radius=0.9, height=0.32, count=1500):
    """Raked together."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    m.lathe("dirt", [(radius * 0.85, -0.02), (radius * 0.5, height * 0.55), (0, height * 0.8)], 18)
    for _ in range(count):
        r, a = radius * math.sqrt(rng.random()) * 1.15, rng.uniform(0, 2 * math.pi)
        y = height * max(0, 1 - (r / radius) ** 1.6) + 0.012
        n = unit(random_direction(rng) * 0.75 + UP)
        d = cross(n, random_direction(rng))
        card(m, ("leaf_red", "leaf_orange", "leaf_orange", "leaf_yellow")[rng.integers(4)], (r * math.cos(a), y, r * math.sin(a)), d, n, rng.uniform(0.07, 0.10), UP)
    return m
