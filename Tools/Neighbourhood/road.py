# The street: asphalt, kerbs and sidewalks, and everything painted on it.
import functools, itertools, math
import numpy as np
import paving, plants, props
from gltf import Mesh
from layout import CURB, DETOUR, GARDEN_HALF, GATES, GUTTER, ROAD, START, STREET_JUMPS, TRAIL_HALF, VERGE, WALK, corners, trail, detour, garden, height, hill, line_offset, road_height, smooth, street, surface, swell, within_reach
from world import eased, ground, lowered, on_path, rng, scene, shared


class Rail:
    """Once around the street: down its left side, round its end, back up its right side, round its start.
    Each station has a centre and the way out from it; the kerb, the verge and the sidewalk are strips along it."""
    STEP, PIECE = 0.15, 120                 # metres between two stations, stations in a mesh

    def __init__(self):
        S = np.linspace(0, street.length, round(street.length / self.STEP) + 1)
        P, T = np.array([street.at(s)[0] for s in S]), np.array([street.at(s)[1] for s in S])
        left = np.stack([T[:, 1], -T[:, 0]], 1)
        a = np.linspace(0, math.pi, 41)[1:-1, None]
        ends = [np.cos(a) * side * left[k] + np.sin(a) * side * T[k] for k, side in ((-1, 1), (0, -1))]
        self.centre = np.concatenate([P, np.tile(P[-1], (len(a), 1)), P[::-1], np.tile(P[0], (len(a), 1)), P[:1]])
        self.out = np.concatenate([left, ends[0], -left[::-1], ends[1], left[:1]])
        self.along = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(self.at(CURB), axis=0).T))])
        self.caps = [slice(len(S) - 1, len(S) + len(a) + 1), slice(2 * len(S) + len(a) - 1, len(self.along))]
        self.entries = [(self.nearest(x, z), half) for x, z, half in lowered]       # (metres along, half the width) of what comes down to the road
        self.lowered = np.zeros(len(self.along))        # 1 where the kerb is flush with the road
        for x, z, half in lowered:
            self.lowered = np.maximum(self.lowered, 1 - smooth(0.0, 0.7, np.hypot(*(self.at(GUTTER) - (x, z)).T) - half))

    def at(self, distance):
        return self.centre + self.out * distance

    def nearest(self, x, z):
        """Metres along the rail of the station nearest to a point."""
        return float(self.along_of(np.array([x]), np.array([z]))[0])

    def along_of(self, x, z):
        """The same for arrays, between the stations."""
        x, z = np.asarray(x, float), np.asarray(z, float)
        p, at = np.stack([x.ravel(), z.ravel()], 1), self.at((CURB + WALK) / 2)
        near = within_reach(at, p)
        k = near[np.concatenate([((q[:, None] - at[near]) ** 2).sum(2).argmin(1) for q in np.array_split(p, len(p) // 4000 + 1)])]
        out = self.out[k]
        return (self.along[k] + ((p - at[k]) * np.stack([-out[:, 1], out[:, 0]], 1)).sum(1)).reshape(x.shape)

    def apart(self, a, b):
        """From b to a, the short way round."""
        half = self.along[-1] / 2
        return (a - b + half) % (2 * half) - half

    def place(self, a, d):
        """The points at a metres along and d from the centre, from the kerb to the end of the sidewalk."""
        a, d = np.asarray(a, float) % self.along[-1], np.asarray(d, float)
        value = lambda v: np.interp(a, self.along, v)
        x, z = (value(self.centre[:, k]) + value(self.out[:, k]) * d for k in (0, 1))
        c = value(self.lowered)
        kerb, back = 0.13 - 0.126 * c, 0.15 - 0.05 * c
        y = np.where(d < VERGE, kerb + (back - kerb) * (d - CURB) / (VERGE - CURB), back + (0.165 - back) * (d - VERGE) / (WALK - VERGE))
        return np.stack([x, hill(x, z) + y, z], -1)

    def strip(self, m, material, piece, profile, stretched=0.0, flip=False):
        """profile: (distance from the centre, height above the hill), going out. stretched: as for ribbon; flip: its other side in front."""
        rows, uv = [], []
        run = np.array([(d, np.mean(y)) for d, y in profile])
        run = profile[0][0] + np.concatenate([[0], np.cumsum(np.hypot(*np.diff(run, axis=0).T))])      # metres along the profile, up the kerb too
        for f, v, (d, y) in zip(np.linspace(0, 1, len(profile)), run, profile):
            p = self.at(d)[piece]
            rows.append(np.stack([p[:, 0], hill(*p.T) + np.broadcast_to(y, self.along.shape)[piece], p[:, 1]], 1))
            uv.append(np.stack([np.full(len(p), 1 - f if flip else f), self.along[piece] / stretched] if stretched else [self.along[piece], np.full(len(p), -v)], 1))
        m.grid(material, rows, uv)

    def runs(self, piece, flag):
        """Where flag keeps its value along a piece: (slice, value)."""
        i = piece.start
        while i < piece.stop - 1:
            j = i + 1
            while j < piece.stop - 1 and flag[j] == flag[i]:
                j += 1
            yield slice(i, j + 1), flag[i]
            i = j


@functools.cache
def the_rail():
    """Once every kerb that has to be is lowered."""
    return Rail()


def lower_kerbs_of_lanes():
    for path, half in ((garden, GARDEN_HALF + 0.25), (detour, 2.8), (trail, TRAIL_HALF + 0.9)):
        near = street.nearest(*path.points.T)[0] < GUTTER
        for i in np.nonzero(np.diff(near.astype(int)))[0]:
            lowered.append((*path.points[i], half))


def painted_corners(rail):
    """Which stations have a red and white kerb: the inside of the corners, and the outside where the car comes out."""
    paint = np.zeros(len(rail.along), bool)
    P = rail.at(CURB)
    for s0, s1, side in corners():
        for a, b, which in ((s0 - 1, s1 + 1, side), ((s0 + s1) / 2, s1 + 5, -side)):
            for s in np.arange(a, b, 0.3):
                paint |= np.hypot(*(P - street.at(s, which * CURB)[0]).T) < 0.3
    return paint


def street_mesh():
    rail = the_rail()
    n, c = rail.PIECE, rail.lowered
    kerb, back = 0.13 - 0.126 * c, 0.15 - 0.05 * c
    channel, lip = -0.012 * (1 - c), 0.13 - 0.126 * c - 0.02 * (1 - c)
    block = np.floor(rail.along / 0.6).astype(int) % 2
    paint = np.where(painted_corners(rail) & (c < 0.5), 1 + block, 0)
    kerbs = {0: "concrete", 1: "kerb_red", 2: "kerb_white"}
    edge = rail.at(WALK + 0.75)
    beyond = height(*edge.T) - hill(*edge.T) - 0.006
    for start in range(0, len(rail.along) - 1, n):
        piece = slice(start, min(start + n + 1, len(rail.along)))
        m = Mesh("street_%d" % (start // n))
        rail.strip(m, "concrete", piece, [(ROAD, 0), (GUTTER - 0.03, channel)])
        for run, color in rail.runs(piece, paint):
            rail.strip(m, kerbs[int(color)], run, [(GUTTER - 0.03, channel), (GUTTER, lip), (GUTTER + 0.03, kerb), (CURB, kerb)])
        rail.strip(m, "grass", piece, [(CURB + (VERGE - CURB) * f, kerb + (back - kerb) * f) for f in np.linspace(0, 1, 11)])
        rail.strip(m, "sidewalk", piece, [(VERGE, back), (WALK, 0.165)])
        rail.strip(m, "sidewalk", piece, [(WALK, 0.165), (WALK + 0.02, 0.105)])
        rail.strip(eased, "asphalt", piece, [(WALK - 0.03, 0.164), (WALK + 0.75, beyond)])
        scene.add("Solid", m)
    asphalt(rail)
    verge(rail)
    paving.aprons(rail)
    paving.slabs(rail)
    edges(rail)
    paint_lines()
    decals()


def asphalt(rail):
    across = np.linspace(-ROAD, ROAD, 13)
    edges = np.linspace(0, street.length, round(street.length / 18) + 1)
    for k, (a, b) in enumerate(zip(edges, edges[1:])):
        m, S = Mesh("asphalt_%d" % k), np.linspace(a, b, round((b - a) / 0.3) + 1)
        P = np.array([[street.at(s, o)[0] for s in S] for o in across])
        m.grid("asphalt", np.stack([P[..., 0], hill(P[..., 0], P[..., 1]) + road_height(across)[:, None], P[..., 1]], 2), [[(s, -o) for s in S] for o in across])
        scene.add("Solid", m)
    ends = Mesh("asphalt_ends")
    for cap in rail.caps:
        rail.strip(ends, "asphalt", cap, [(d, road_height(d)) for d in np.linspace(0.001, ROAD, 7)])
    scene.add("Solid", ends)


def verge(rail):
    blades = [shared(plants.grass_patch, "verge_%d" % k, 60 + k, 0.5, 250) for k in range(3)]
    marks = np.arange(0, rail.along[-1], 0.5)
    for d in (CURB + 0.28, CURB + 0.72, CURB + 1.14):
        grown = marks[on_grass(rail, marks, d, 0.27)]
        out = np.stack([np.interp(grown, rail.along, rail.out[:, k]) for k in (0, 1)], 1)
        for p, o in zip(rail.place(grown, d), out):
            if swell(p[0], p[2]) < 0.045:   # bare over the roots
                scene.add("Foliage", blades[int(rng.integers(3))], *p, math.atan2(o[0], o[1]), (1, 1, 0.9))


def on_grass(rail, marks, d, room):
    """Which marks, d from the centre, are beside the aprons."""
    free = np.ones(len(marks), bool)
    for a, half in rail.entries:
        free &= np.abs(rail.apart(marks, a)) > half + 0.55 * np.clip((VERGE - d) / (VERGE - CURB), 0, 1) + room
    return free


def edges(rail):
    """Grass that leans over the kerb and the sidewalk, and the dirt it holds there."""
    fringe = [shared(plants.fringe, "fringe_%d" % k, 65 + k) for k in range(4)]
    marks = np.arange(0.2, rail.along[-1], 0.46)
    for d, turn, share in ((CURB + 0.025, math.pi, 0.85), (VERGE - 0.015, 0.0, 0.9), (WALK + 0.03, math.pi, 0.9)):
        grown = marks[on_grass(rail, marks, d, 0.24)]
        for p, o in zip(rail.place(grown, d), np.stack([np.interp(grown, rail.along, rail.out[:, k]) for k in (0, 1)], 1)):
            beyond = p[[0, 2]] + o * 0.4
            if rng.random() < share and (d < WALK or ground.free(*beyond, 0.2)):
                scene.add("Foliage", fringe[int(rng.integers(4))], *p, math.atan2(o[0], o[1]) + turn, (1, rng.uniform(0.7, 1.25), rng.uniform(0.6, 1.3)))
    m, c = Mesh("edge_dirt"), rail.lowered
    back = 0.15 - 0.05 * c
    level = lambda d: back + (0.165 - back) * (d - VERGE) / (WALK - VERGE) + 0.007
    for start in range(0, len(rail.along) - 1, rail.PIECE):
        piece = slice(start, min(start + rail.PIECE + 1, len(rail.along)))
        rail.strip(m, "silt", piece, [(d, level(d)) for d in (VERGE, VERGE + 0.17)], 1.6, flip=True)
        rail.strip(m, "silt", piece, [(d, level(d)) for d in (WALK - 0.20, WALK)], 1.9)
    scene.spread("Foliage", m)


# ---------------------------------------------------------------- paint

def ribbon(m, material, places, width, lift=0.006, stretched=0.0, path=street):
    """Along places (metres along the street, offset). stretched: the texture fits the width and repeats every that many metres."""
    p = np.array([path.at(s, o)[0] for s, o in places])
    t = np.gradient(p, axis=0)
    t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]
    left, run = np.stack([t[:, 1], -t[:, 0]], 1), np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
    count = 2 if np.max(width) < 0.4 else 5
    rows, uv = [], []
    for f in np.linspace(-0.5, 0.5, count):
        q = p + left * (f * np.broadcast_to(width, (len(p),)))[:, None]
        rows.append(np.stack([q[:, 0], surface(*q.T) + lift, q[:, 1]], 1))
        uv.append(np.stack([np.full(len(p), 0.5 - f), run / stretched], 1) if stretched else np.stack([run, np.full(len(p), -f * np.mean(width))], 1))
    m.grid(material, rows, uv)


def decal(m, material, s, offset, across, along, turn=0.0, lift=0.007, path=street):
    """A drawing seen upright by who drives over it."""
    x, z, yaw = on_path(path, s, offset, turn)
    ahead, right = np.array([math.sin(yaw), math.cos(yaw)]), np.array([-math.cos(yaw), math.sin(yaw)])
    u, v = np.meshgrid(np.linspace(-0.5, 0.5, 5), np.linspace(-0.5, 0.5, 7))
    px, pz = x + u * across * right[0] + v * along * ahead[0], z + u * across * right[1] + v * along * ahead[1]
    m.grid(material, np.stack([px, surface(px, pz) + lift, pz], 2), np.stack([u + 0.5, 0.5 - v], 2))


TRACK_HALF = 1.3                        # from the racing line to the chalk
CHILDREN = ("chalk_line_white", "chalk_line_pink", "chalk_line_white", "chalk_line_blue", "chalk_line_white", "chalk_line_yellow")


def paint_lines():
    """The track, chalked on both sides of the racing line. Each child had a colour and nine metres."""
    m = Mesh("road_lines")
    for side in (-1, 1):
        for k, start in enumerate(np.arange(0.3, street.length - 0.3, 9.0)):
            S = np.arange(start, min(start + 9.2, street.length - 0.3), 0.3)
            S = S[np.abs(line_offset(S) + side * TRACK_HALF) < ROAD - 0.1]      # it leaves the road at the detour
            if len(S) > 2:
                ribbon(m, CHILDREN[(k + side) % len(CHILDREN)], [(s, line_offset(s) + side * TRACK_HALF) for s in S], 0.2, 0.006, 4.0)
    for s in np.arange(1, street.length - 2, 2.6):
        if not DETOUR[0][0] < s < DETOUR[-1][0]:
            ribbon(m, "road_yellow", [(s + d, 0) for d in np.linspace(0, 1.2, 5)], 0.09)
    scene.spread("Foliage", m)


def decals():
    old, m = Mesh("road_wear"), Mesh("road_signs")
    arrows = itertools.cycle(["chalk_arrow_%d" % k for k in range(4)])
    closed = lambda s: DETOUR[0][0] - 2 < s < DETOUR[-1][0] + 2
    for s in np.arange(6, street.length, 14.0):             # where the pipes were dug up
        o, long, wide = rng.uniform(-1.9, 1.9), rng.uniform(1.0, 2.8), rng.uniform(0.8, 1.6)
        decal(old, "asphalt_new", s, o, wide, long, lift=0.003)
        a, b = wide / 2, long / 2
        for x0, y0, x1, y1 in ((-a, -b, a, -b), (a, -b, a, b), (a, b, -a, b), (-a, b, -a, -b)):
            ribbon(old, "tar", [(s + y0 + (y1 - y0) * f, o + x0 + (x1 - x0) * f) for f in np.linspace(0, 1, 7)], 0.035, 0.004)
    for a, b, o in ((86, 113, -0.8), (198, 219, 2.1), (240, 262, -1.6), (342, 374, 0.7)):      # trenches of the water main
        S = np.linspace(a, b, int((b - a) / 0.4))
        ribbon(old, "asphalt_new", [(s, o) for s in S], 0.55, 0.0034)
        for edge in (-0.28, 0.28):
            ribbon(old, "tar", [(s, o + edge + 0.008 * math.sin(s * 5 + edge)) for s in S], 0.035, 0.0044)
        for s in (a, b):
            ribbon(old, "tar", [(s, o + f) for f in np.linspace(-0.29, 0.29, 5)], 0.035, 0.0044)
    for s in np.arange(3, street.length - 12, 10.0):        # polished by the cars of every day
        for o in (-2.35, -0.85, 0.85, 2.35):
            ribbon(old, "wheel_track", [(s + d, o + 0.12 * math.sin((s + d) * 0.17 + o)) for d in np.linspace(0, 10, 34)], 0.46, 0.0028, 1.8)
    for k in range(20):
        decal(old, "crazing_%d" % (k % 2), 9 + 18.6 * k + rng.uniform(-4, 4), rng.choice([-1, 1]) * rng.uniform(1.7, 2.3), rng.uniform(1.1, 1.7), rng.uniform(1.3, 2.6), rng.uniform(-0.3, 0.3), 0.0037)
    for s in np.arange(15, street.length - 4, 21.0):        # joints right across
        ribbon(old, "tar", [(s + 0.05 * math.sin(o * 4 + s) + 0.04 * math.sin(o * 11), o) for o in np.linspace(-ROAD + 0.03, ROAD - 0.03, 40)], 0.022, 0.0042)
    for _ in range(115):                                    # cracks filled with tar
        s, o = rng.uniform(1, street.length - 6), rng.uniform(-2.8, 2.8)
        heading, crack = rng.choice([0.0, math.pi / 2, math.pi / 2]) + rng.uniform(-0.3, 0.3), []
        for _ in range(int(rng.uniform(12, 40))):
            crack.append((s, o))
            heading += rng.normal(0, 0.22)
            s, o = s + 0.10 * math.cos(heading), o + 0.10 * math.sin(heading)
            if abs(o) > ROAD - 0.05:
                break
        if len(crack) > 5:
            ribbon(old, "tar", crack, 0.018 + 0.012 * np.abs(np.sin(np.arange(len(crack)) * 0.9)), 0.004)
    for s0, s1, side in corners():
        for k in range(3):                                  # tires that slid
            a, b, shift = s0 - rng.uniform(0, 4), s1 + rng.uniform(-3, 3), rng.uniform(-0.5, 0.5)
            for track in (0.0, 0.62):
                ribbon(old, "rubber_marks", [(s, line_offset(s) + shift + track) for s in np.linspace(a, b, 24)], 0.17, 0.005, 1.0)
        for k in range(3):
            s = s0 - 7.0 + 1.5 * k
            if s > 2 and not closed(s):
                decal(m, "chalk_chevron", s, line_offset(s), 1.5, 1.1, side * 0.45)
        if s0 > 16 and not closed(s0 - 11):
            decal(m, "chalk_slow", s0 - 11, line_offset(s0 - 11), 2.2, 1.6)
    for s in np.arange(4, street.length - 3, 9.5):
        if not closed(s) and not any(a - 13 < s < b for a, b, _ in corners()) and not any(j - 10 < s < j + 6 for j, _, _ in STREET_JUMPS) and abs(s - START) > 3 and not GATES[0] - 3 < s < GATES[-1] + 3:
            decal(m, next(arrows), s, line_offset(s), 0.9, 1.7)
    for s, _, _ in STREET_JUMPS:
        decal(m, "chalk_jump", s - 7.5, line_offset(s - 5), 2.2, 1.6)
    for s in np.arange(DETOUR[0][0] - 8, DETOUR[1][0] - 7, 2.6):    # this way
        lead = line_offset(s + 0.5) - line_offset(s - 0.5)
        decal(m, next(arrows), s, line_offset(s), 0.9, 1.7, math.atan(lead))
    for s in (street.length - 7, street.length - 4):
        decal(m, next(arrows), s, line_offset(s), 0.9, 1.7)
    for k in range(4):
        decal(m, "chalk_checker", START, (k - 1.5) * ROAD / 2, ROAD / 2, 1.3)
    for s, offset, turn in ((144.2, -1.5, -0.35), (147.0, -2.1, -0.75)):                    # the short cut
        decal(m, "chalk_arrow_2", s, offset, 0.8, 1.4, turn)
    decal(m, "chalk_hopscotch", 26, -2.0, 0.9, 3.4)
    decal(m, "chalk_sun", 164, -1.9, 1.6, 1.6, 0.4)
    decal(m, "chalk_sun", 238, -2.0, 1.5, 1.5, 2.0)
    for name, s, offset, size, turn in (("chalk_winner", 41, -2.0, 1.4, 0.2), ("chalk_car", 54, -1.9, 1.7, -0.2), ("chalk_flower", 104, -2.0, 1.3, 0.3), ("chalk_rainbow", 126, -1.7, 1.9, -0.1), ("chalk_flower", 153, 2.1, 1.2, -0.4),
                                        ("chalk_car", 196, 1.9, 1.6, 0.3), ("chalk_rainbow", 256, 1.9, 1.8, 0.2), ("chalk_winner", 326, -1.9, 1.4, -0.2), ("chalk_flower", 351, -2.0, 1.3, 0.1), ("chalk_car", 366, 1.9, 1.6, 0.0)):
        decal(m, name, s, offset, size, size, turn)
    scene.spread("Foliage", old)
    scene.spread("Foliage", m)                 # nothing to drive into
