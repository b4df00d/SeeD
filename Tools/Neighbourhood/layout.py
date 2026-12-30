# The lap, the shape of the ground, and an estimate of the lap time.
# Ground points are (x, z) in metres. The street has two dead ends and the garden joins them: its lane is the only way
# round. Everything runs in the racing direction; a positive offset is to the left, the inside of the loop.
import math
import numpy as np

STREET = [(-46, 24), (-45.5, 33), (-38, 41), (-22, 42), (-6, 40.5), (10, 42), (26, 40.5), (42, 41), (53, 33), (53, 21), (41, 13.5), (25, 13.5), (9, 12), (0, 0),
          (9, -12), (25, -14.5), (41, -11.5), (53, -17), (56, -30), (47, -41.5), (31, -43), (12, -42), (-8, -42), (-26, -42), (-38, -40), (-44, -32), (-43, -22)]
ROAD, GUTTER, CURB, VERGE, WALK = 3.1, 3.5, 3.7, 5.1, 6.5       # distances from the centre line to the end of each strip

GARDEN = [(-43, -22), (-41.5, -14), (-33, -7.5), (-24, -2), (-23, 6), (-31, 11.5), (-41, 14.5), (-46, 24)]
GARDEN_HALF = 1.7                       # half the width of its lane

START = 46.0                            # metres along the street
DETOUR = [(280, 0), (292, -8.8), (308, -8.8), (319, 0)]      # round the roadworks, over a front lawn: (metres along the street, offset)
DETOUR_HALF = 1.6
TRAIL = [(30.6, 13.5), (28.4, 9.6), (25.2, 6.2), (22.3, 3.45), (19.6, 0.85), (16.9, -1.75), (16.4, -4.6), (18.9, -7.2), (23, -9.8), (25.2, -13.9)]      # the footpath through the park in the hairpin: shorter, if the bridge goes well
TRAIL_HALF = 1.1
BROOK = [(27, -2.6), (23.5, -3.2), (21.6, -1.2), (19.6, 0.85), (17.6, 2.9), (14, 3.6), (11, 1.2), (8.7, -0.5)]                # from the pond to a culvert under the sidewalk
POND = (31.0, -2.0, 4.5, 2.4)           # x, z, half its length and width
POOL = 302.0                            # the middle of the pool it jumps over
DECK = (-4.0, 4.2, 7.4, 1.5)            # the level boards under it: from, to, end of the way down, half the width

# The racing line on the street: (metres along it, offset), eased in between.
LINE = [(0, 0), (12, 0.2), (28, 1.0), (45, 0), (60, 1.6), (68, -1.6), (76, 1.6), (84, -1.6), (98, 0), (112, 1.2), (128, 1.2), (142, -1.4), (156, 0.4), (174, 1.4), (190, -1.4), (204, 0), (212, 0.6), (222, 0.6),
        (236, 1.2), (250, -0.6), (268, 0.8)] + DETOUR + [(334, 1.0), (348, 1.0), (362, 0), (1000, 0)]
GATES = [60, 68, 76, 84]                # rows of cones that close all but the side of the line

# (metres along the street, name of the prop, speed a driver takes it at in m/s)
TWIN = 2.6                              # from the plywood to the one it lands on
STREET_JUMPS = [(30, "plywood", 7.5), (212, "pallets", 6.0), (338, "kicker", 7.0)]
SANDBOX = 18.0                          # metres along the garden: jump it, or take the lane around it
GARDEN_JUMPS = [(SANDBOX, "sandbox", 8.6), (52, "grass_ramp", 6.0)]

# Small ramps up the kerb: (metres along the street, side, 1 for the inside)
KERB_RAMPS = [(32.5, -1), (99, -1), (150, 1), (190, 1)]


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def garden_half(s):
    """Half the width of the garden's lane: wider around the sandbox."""
    return GARDEN_HALF + 1.6 * smooth(SANDBOX - 9, SANDBOX - 4, s) * (1 - smooth(SANDBOX + 2.5, SANDBOX + 7.5, s))


def within_reach(targets, points):
    """Which targets can be the nearest one to some of the points."""
    middle = points.mean(0)
    spread, away = np.hypot(*(points - middle).T).max(), np.hypot(*(targets - middle).T)
    return np.nonzero(away <= away.min() + 2 * spread + 1e-6)[0]


class Path:
    """Catmull-Rom through the points, its bends rounded, resampled every `step` metres."""

    def __init__(self, points, closed, step=0.25, rounding=0):
        P = np.array(points, float)
        n = len(P)
        P = np.concatenate([P[-1:], P, P[:2]]) if closed else np.concatenate([2 * P[:1] - P[1:2], P, 2 * P[-1:] - P[-2:-1]])
        t = np.linspace(0, 1, 60, endpoint=False)[:, None]
        fine = [0.5 * (2 * P[i] + (P[i + 1] - P[i - 1]) * t + (2 * P[i - 1] - 5 * P[i] + 4 * P[i + 1] - P[i + 2]) * t ** 2
                       + (3 * P[i] - P[i - 1] - 3 * P[i + 1] + P[i + 2]) * t ** 3) for i in range(1, n + closed)]
        fine = np.concatenate(fine + [P[n + closed][None]])
        if rounding:
            fine = self.even(fine, 1.0)[0]
            for _ in range(rounding):
                fine = self.relax(fine, closed)
        self.points, self.s = self.even(fine, step)
        if rounding:                        # worked on 1 m chords: smooth their corners
            for _ in range(24):
                self.points = self.relax(self.points, closed)
        self.length, self.closed = self.s[-1], closed
        ends = np.concatenate([self.points[-2:-1], self.points, self.points[1:2]]) if closed else np.pad(self.points, ((1, 1), (0, 0)), mode="edge")
        d = ends[2:] - ends[:-2]
        self.tangents = d / np.hypot(*d.T)[:, None]
        self.known = {}                     # square of the ground -> see candidates

    @staticmethod
    def even(P, step):
        """The line cut in equal steps, and the metres along it."""
        s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(P, axis=0).T))])
        u = np.linspace(0, s[-1], round(s[-1] / step) + 1)
        return np.stack([np.interp(u, s, P[:, k]) for k in (0, 1)], 1), u

    @staticmethod
    def relax(P, closed):
        """One step of smoothing; the ends of an open line stay."""
        middle = (P[:-2] + 2 * P[1:-1] + P[2:]) / 4
        ends = [(P[-2:-1] + 2 * P[:1] + P[1:2]) / 4] * 2 if closed else [P[:1], P[-1:]]
        return np.concatenate([ends[0], middle, ends[1]])

    @staticmethod
    def bend(P, closed=True):
        """Curvature at each point of a line; a closed one ends where it starts."""
        P = np.concatenate([P[-2:-1], P, P[1:2]]) if closed else np.concatenate([2 * P[:1] - P[1:2], P, 2 * P[-1:] - P[-2:-1]])
        P, a, b = P[1:-1], P[:-2] - P[1:-1], P[2:] - P[1:-1]
        return 2 * np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / (np.hypot(*a.T) * np.hypot(*b.T) * np.hypot(*(b - a).T))

    def at(self, s, offset=0.0):
        """Point and direction at s metres; offset to the left (the inside of the street loop)."""
        s = s % self.length if self.closed else min(max(s, 0), self.length)
        p = np.array([np.interp(s, self.s, self.points[:, k]) for k in (0, 1)])
        t = np.array([np.interp(s, self.s, self.tangents[:, k]) for k in (0, 1)])
        t /= np.hypot(*t)
        return p + np.array([t[1], -t[0]]) * offset, t

    SQUARE = 2.0                            # metres

    def candidates(self, i, j):
        """The points of the path that can be the nearest one to something in a square of the ground."""
        if (i, j) not in self.known:
            away = np.hypot(*(self.points[::2] - [(i + 0.5) * self.SQUARE, (j + 0.5) * self.SQUARE]).T)
            k = np.nonzero(away <= away.min() + 1.4143 * self.SQUARE)[0]
            self.known[i, j] = self.points[::2][k], self.s[::2][k]
        return self.known[i, j]

    def nearest(self, x, z):
        """Distance to the path and metres along it, for arrays of points."""
        x, z = np.asarray(x, float), np.asarray(z, float)
        if x.ndim == 0:
            points, metres = self.candidates(math.floor(x / self.SQUARE), math.floor(z / self.SQUARE))
            d = (points[:, 0] - x) ** 2 + (points[:, 1] - z) ** 2
            k = d.argmin()
            return np.sqrt(d[k]), metres[k]
        shape, x, z = x.shape, x.ravel(), z.ravel()
        distance, along = np.empty(len(x)), np.empty(len(x))
        i, j = np.floor(x / self.SQUARE).astype(int), np.floor(z / self.SQUARE).astype(int)
        order = np.lexsort((j, i))
        cuts = np.flatnonzero((np.diff(i[order]) != 0) | (np.diff(j[order]) != 0)) + 1
        for w in np.split(order, cuts) if len(x) else ():
            points, metres = self.candidates(int(i[w[0]]), int(j[w[0]]))
            d = (x[w, None] - points[:, 0]) ** 2 + (z[w, None] - points[:, 1]) ** 2
            k = d.argmin(1)
            distance[w], along[w] = np.sqrt(d[np.arange(len(k)), k]), metres[k]
        return distance.reshape(shape), along.reshape(shape)


street, garden = Path(STREET, False, rounding=12), Path(GARDEN, False, rounding=12)


def eased(table, s):
    s0, o = np.array(table, float).T
    k = np.clip(np.searchsorted(s0, s, "right") - 1, 0, len(s0) - 2)
    return o[k] + (o[k + 1] - o[k]) * smooth(0, 1, (s - s0[k]) / (s0[k + 1] - s0[k]))


def line_offset(s):
    return eased(LINE, s)


detour = Path([street.at(s, eased(DETOUR, s))[0] for s in np.arange(DETOUR[0][0], DETOUR[-1][0] + 0.1, 1.5)], False)
trail, brook = Path(TRAIL, False, rounding=10), Path(BROOK, False, rounding=4)
BRIDGE = float(trail.nearest(*np.array(BROOK[3]))[1])                                   # metres along the trail


def detour_half(s):
    return np.full(np.shape(s), DETOUR_HALF)


def trail_half(s):
    return np.full(np.shape(s), TRAIL_HALF)


LANES = [(garden, garden_half), (detour, detour_half), (trail, trail_half)]             # what cars drive on off the street, and half its width at s metres


def off_the_lanes(x, z):
    """Metres from the edge of the nearest lane."""
    return np.min([off - half(along) for path, half in LANES for off, along in [path.nearest(x, z)]], axis=0)


CHECKPOINT_SPACING = 10.0
POOL_GATE = 1.15                        # half the width of the checkpoint above the water: no way around


def corners(radius=19.0, shortest=6.0):
    """The bends of the street: (from, to, 1 to the left or -1)."""
    turn = np.unwrap(np.arctan2(street.tangents[:, 0], street.tangents[:, 1]))
    bend = np.gradient(turn, street.s)
    side = np.where(np.abs(bend) > 1 / radius, np.sign(bend), 0)
    edges = np.concatenate([[0], np.nonzero(np.diff(side))[0] + 1, [len(side)]])
    return [(street.s[a], street.s[b - 1], int(side[a])) for a, b in zip(edges, edges[1:]) if side[a] and street.s[b - 1] - street.s[a] > shortest]


def racing_line():
    """The whole lap, from the start of the street."""
    return np.concatenate([[street.at(s, line_offset(s))[0] for s in street.s], garden.points[1:-1]])


COURSE_STEP = 2.0


def course_points():
    """The racing line from the start line on, every COURSE_STEP metres: x, z, how far a car can leave it to
    either side, and half the width of a checkpoint there."""
    s, off = street.s, np.abs(line_offset(street.s))
    detoured = (s > DETOUR[0][0]) & (s < DETOUR[-1][0])
    lane = np.concatenate([np.where(detoured, DETOUR_HALF, GUTTER - off), garden_half(garden.s[1:-1])])
    gate = np.concatenate([np.where(detoured, DETOUR_HALF + 0.8, WALK + off), garden_half(garden.s[1:-1]) + 0.8])
    line = np.roll(np.column_stack([racing_line(), lane, gate]), -int(np.searchsorted(s, START)), 0)
    line = np.concatenate([line, line[:1]])
    along = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(line[:, :2], axis=0).T))])
    return np.stack([np.interp(np.linspace(0, along[-1], round(along[-1] / COURSE_STEP) + 1)[:-1], along, line[:, k]) for k in range(4)], 1)


def course_checkpoints():
    """Every CHECKPOINT_SPACING metres of the course: (number, path, metres along it, half the width). One of them above the
    pool. The footpath through the park has the same ones as the stretch of street it cuts: either way counts."""
    course, half = Path(COURSE[:, :2], True), COURSE[:, 3]
    count = round(course.length / CHECKPOINT_SPACING)
    gates = [(k * course.length / count, float(np.interp(k * len(half) / count, np.arange(len(half)), half))) for k in range(1, count)]
    pool = float(course.nearest(*street.at(POOL, line_offset(POOL))[0])[1])
    nearest = min(range(len(gates)), key=lambda k: abs(gates[k][0] - pool))
    gates[nearest] = (pool, POOL_GATE)
    leaves, joins = (float(course.nearest(*trail.points[end])[1]) for end in (0, -1))
    street_way = [(k + 1, course, s, width) for k, (s, width) in enumerate(gates)]
    cut = [number for number, _, s, _ in street_way if leaves < s < joins]
    return street_way + [(number, trail, trail.length * (k + 1) / (len(cut) + 1), TRAIL_HALF + 0.8) for k, number in enumerate(cut)]


# What is jumped on the course: (path, metres along it, offset, from, to), its first ramp to the end of its landing
JUMPS = [(street, 30, line_offset(30), -0.75, TWIN + 0.75), (street, 212, line_offset(212), -3.3, 3.3), (street, POOL, line_offset(POOL), -3.15, 3.35),
         (street, 338, line_offset(338), -0.65, 0.65), (garden, SANDBOX, 0, -4.1, 1.6), (garden, 52, 0, -1.1, 1.1)]
COURSE = course_points()


def lap_time(points, slow=(), top=10.3, grip=7.0, drive=4.0, brake=7.0):
    """Point mass on the line: 37 km/h at most, corner speed from the grip, then acceleration and
    braking. slow: ((x, z), speed) of the jumps."""
    P = np.concatenate([points, points[:1]])
    s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(P, axis=0).T))])
    n = int(s[-1])
    u = np.linspace(0, s[-1], n, endpoint=False)
    P = np.stack([np.interp(u, s, P[:, k]) for k in (0, 1)], 1)
    for _ in range(6):
        P = (np.roll(P, 1, 0) + 2 * P + np.roll(P, -1, 0)) / 4
    step = np.hypot(*(np.roll(P, -1, 0) - P).T)
    v = np.minimum(top, np.sqrt(grip / np.maximum(Path.bend(np.concatenate([P, P[:1]]))[:-1], 1e-6)))
    for place, speed in slow:
        d = np.hypot(*(P - place).T)
        v[d < 1.5] = np.minimum(v[d < 1.5], speed)
    for _ in range(2):
        for i in range(n):
            v[i] = min(v[i], math.sqrt(v[i - 1] ** 2 + 2 * drive * step[i - 1]))
        for i in range(n - 1, -1, -1):
            v[i] = min(v[i], math.sqrt(v[(i + 1) % n] ** 2 + 2 * brake * step[i]))
    return step.sum(), (step / v).sum(), v


def bump(x, z, cx, cz, rx, rz):
    return np.exp(-((x - cx) / rx) ** 2 - ((z - cz) / rz) ** 2)


EDGE_X, EDGE_Z = 88, 84                     # half the size of the ground with details


class Relief:
    """Heights added to the hill, baked every step metres; none beyond the details."""

    def __init__(self, step):
        self.STEP = step
        self.y = np.zeros((round(2 * EDGE_Z / self.STEP) + 1, round(2 * EDGE_X / self.STEP) + 1), np.float32)

    def lift(self, x, z, reach, shape):
        """shape(x, z) -> height, for the ground within reach."""
        i, j, r = round((x + EDGE_X) / self.STEP), round((z + EDGE_Z) / self.STEP), round(reach / self.STEP)
        rows, columns = np.arange(max(j - r, 0), min(j + r, len(self.y))), np.arange(max(i - r, 0), min(i + r, self.y.shape[1]))
        w = np.ix_(rows, columns)
        self.y[w] = np.maximum(self.y[w], shape(*np.meshgrid(columns * self.STEP - EDGE_X, rows * self.STEP - EDGE_Z)))

    def __call__(self, x, z):
        u, v = np.clip((x + EDGE_X) / self.STEP, 0, self.y.shape[1] - 1.001), np.clip((z + EDGE_Z) / self.STEP, 0, len(self.y) - 1.001)
        i, j = u.astype(int), v.astype(int)
        f, g, y = u - i, v - j, self.y
        return (y[j, i] * (1 - f) + y[j, i + 1] * f) * (1 - g) + (y[j + 1, i] * (1 - f) + y[j + 1, i + 1] * f) * g


swell = Relief(0.05)                        # what the roots lifted
dug = Relief(0.1)                           # how deep the pond and its brook are


def bed(x, z):
    px, pz, a, b = POND
    return np.maximum(0.36 * (1 - smooth(0.25, 1.05, brook.nearest(x, z)[0])), 0.36 * (1 - smooth(0.55, 1.12, np.hypot((x - px) / a, (z - pz) / b))))


dug.lift(22, 0, 16, bed)
FELT = min(0.008, 0.010)                    # how high broken ground is for the wheels; a centimetre at most


def rough(x, z):
    """Rounded bumps between 0 and FELT, half a metre apart."""
    waves = np.sin(14 * x + 1.5 * np.sin(5 * z)) * np.sin(13 * z + 1.5 * np.sin(6 * x)) + 0.4 * np.sin(17 * x + 19 * z)
    return FELT * (0.5 + 0.5 * waves / 1.4)


def natural(x, z):
    """The hill the neighbourhood is built on, and two crests the street goes over."""
    x, z = np.asarray(x, float), np.asarray(z, float)
    return (6.4 * bump(x, z, 56, -30, 42, 36) + 3.4 * bump(x, z, -42, -38, 36, 32) + 0.9 * bump(x, z, 24, 12, 10, 14) + 0.6 * bump(x, z, -2, 42, 9, 14)
            + 9.0 * smooth(90, 330, np.hypot(x, z)) * (0.6 + 0.4 * np.sin(np.arctan2(z, x) * 5 + 1)))


def cut():
    """The street is level across, cut into the hill: how much the ground moved there. Its height is the one of its middle, eased into the hill behind the sidewalk."""
    relief = Relief(0.5)
    X, Z = np.meshgrid(np.arange(relief.y.shape[1]) * 0.5 - EDGE_X, np.arange(len(relief.y)) * 0.5 - EDGE_Z)
    distance = np.minimum(street.nearest(X, Z)[0], WALK + np.maximum(detour.nearest(X, Z)[0] - DETOUR_HALF, 0))        # the pool's lane is level across too
    near = distance < WALK + 6
    x, z, middle = X[near], Z[near], np.concatenate([street.points[::3], garden.points[3:-3:3]])       # the garden goes on where the street ends
    levels = natural(*middle.T)
    for part in np.array_split(np.arange(len(x)), len(x) // 5000 + 1):
        weight = ((x[part, None] - middle[:, 0]) ** 2 + (z[part, None] - middle[:, 1]) ** 2 + 0.5) ** -4.0
        x[part] = weight @ levels / weight.sum(1) - natural(x[part], z[part])
    relief.y[near] = x * (1 - smooth(WALK + 0.5, WALK + 6, distance[near]))
    return relief


bench = cut()


def level_trail():
    """The footpath too is level across, up to the sidewalks."""
    X, Z = np.meshgrid(np.arange(bench.y.shape[1]) * bench.STEP - EDGE_X, np.arange(len(bench.y)) * bench.STEP - EDGE_Z)
    off, along = trail.nearest(X, Z)
    ground = lambda x, z: natural(x, z) + bench(x, z)
    weight = (1 - smooth(TRAIL_HALF + 0.2, TRAIL_HALF + 3.5, off)) * smooth(WALK + 0.1, WALK + 2.0, street.nearest(X, Z)[0])
    level = ground(*trail.points.T)
    even = [np.average(level, weights=np.exp(-((trail.s - s) / 2.0) ** 2)) for s in trail.s]
    return (np.interp(along, trail.s, even) - ground(X, Z)) * weight


bench.y += level_trail()


def hill(x, z):
    """The ground before it is built on: the street cut into the hill, the roots."""
    x, z = np.asarray(x, float), np.asarray(z, float)
    return natural(x, z) + bench(x, z) + swell(x, z)


def road_height(offset):
    """Above the hill: the crowned road, the kerb, the verge and the sidewalk."""
    d = np.abs(np.asarray(offset, float))
    return np.where(d < ROAD, 0.045 * (1 - (d / ROAD) ** 2), np.where(d < GUTTER, 0.0, 0.13 + 0.035 * (d - GUTTER) / (WALK - GUTTER)))


pads = []                               # (x, z, yaw, x0, x1, z0, z1, level): the flat ground under each house
terraces = []                           # the same and a reach, for what stands in the gardens: the ground eases to the level over it
grades = []                                 # (x, z, yaw, x0, x1, z0, z1, level at z0, levels of the sidewalk at both corners): the ways to the doors and garages
BANK = 0.26                             # the steepest a lawn gets beside a house


def outside(pad, x, z):
    """Metres from a pad's rectangle."""
    px, pz, yaw, x0, x1, z0, z1 = pad[:7]
    c, s = np.cos(yaw), np.sin(yaw)
    u, v = (x - px) * c - (z - pz) * s, (x - px) * s + (z - pz) * c
    return np.hypot(np.maximum(np.maximum(x0 - u, u - x1), 0), np.maximum(np.maximum(z0 - v, v - z1), 0))


def lots(x, z, y, distance):
    """Every lot is level around its house, then a bank leads to the hill. Two lots of different
    levels meet in a step: yards.walls stands there."""
    away = outside(np.array(pads).T[:7].reshape(7, -1, *[1] * np.ndim(y)), x, z)
    level, nearest = np.array(pads)[away.argmin(0), 7], away.min(0)
    rise, reach = y - level, BANK * nearest * (1 + (nearest / 10) ** 2) + 1e-3
    banked = level + rise / (1 + (np.abs(rise) / reach) ** 6) ** (1 / 6)
    return y + (banked - y) * smooth(WALK, WALK + 2.0, distance) * smooth(DETOUR_HALF + 0.3, DETOUR_HALF + 2.5, detour.nearest(x, z)[0])      # the pool's lane keeps the slope of the street


def graded(x, z, y, distance):
    """The way from a house down to the sidewalk: one even slope, level across at the house, the lawn eased to it on both sides."""
    if not grades:
        return y
    away = outside(np.array(grades).T[:7].reshape(7, -1, *[1] * np.ndim(y)), x, z)
    reached = np.nonzero((away < 1.6).reshape(len(grades), -1).any(1))[0]
    if not len(reached):
        return y
    keep = smooth(WALK - 0.1, WALK + 0.1, distance) * smooth(DETOUR_HALF + 0.3, DETOUR_HALF + 2.0, detour.nearest(x, z)[0])
    for k in reached:
        px, pz, yaw, x0, x1, z0, z1, top, left, right = grades[k]
        c, s = math.cos(yaw), math.sin(yaw)
        u, v = np.clip(((x - px) * c - (z - pz) * s - x0) / (x1 - x0), 0, 1), np.clip(((x - px) * s + (z - pz) * c - z0) / (z1 - z0), 0, 1)
        level = top + (left + (right - left) * u - top) * (v + smooth(0, 1, v)) / 2
        y = y + (level - y) * (1 - smooth(0.12, 1.6, away[k])) * keep
    return y


class Deck:
    """Level boards on a slope: dug in at the upper end, on posts at the other, then down to the ground."""

    def __init__(self, x, z, yaw):
        self.x, self.z, self.yaw = x, z, yaw
        self.level = float(height(*self.world(0, DECK[0]))) - 0.14
        self.foot = [float(height(*self.world(u, DECK[2]))) + 0.035 - self.level for u in (-DECK[3], DECK[3])]

    def world(self, u, v):
        c, s = math.cos(self.yaw), math.sin(self.yaw)
        return self.x + u * c + v * s, self.z - u * s + v * c

    def local(self, x, z):
        c, s = math.cos(self.yaw), math.sin(self.yaw)
        return (x - self.x) * c - (z - self.z) * s, (x - self.x) * s + (z - self.z) * c

    def top(self, u, v):
        """The boards above the level."""
        t = np.clip((np.asarray(v, float) - DECK[1]) / (DECK[2] - DECK[1]), 0, 1)
        return (t + smooth(0, 1, t)) / 2 * (self.foot[0] + (self.foot[1] - self.foot[0]) * (u / DECK[3] + 1) / 2)

    def surface(self, x, z):
        u, v = self.local(x, z)
        return np.where((np.abs(u) < DECK[3]) & (v > DECK[0]) & (v < DECK[2]), self.level + self.top(u, v), -99.0)

    def dig(self, x, z, y, distance):
        """The ground where it would come through the boards."""
        u, v = self.local(x, z)
        near = (1 - smooth(0, 3.5, DECK[0] - v)) * (1 - smooth(DECK[2], DECK[2] + 0.5, v)) * (1 - smooth(0, 2.4, np.abs(u) - DECK[3])) * smooth(WALK, WALK + 0.6, distance)
        return y - np.maximum(y - (self.level + self.top(np.clip(u, -DECK[3], DECK[3]), v) - 0.055), 0) * near


decks = []


def height(x, z, distance=None):
    """The lawns: a kerb above the hill, gently uneven, level around the houses."""
    x, z = np.asarray(x, float), np.asarray(z, float)
    if distance is None:
        distance = street.nearest(x, z)[0]
    y = lots(x, z, hill(x, z), distance) if pads else hill(x, z)
    waves = np.sin(x * 0.31 + 1) * np.cos(z * 0.27) + 0.5 * np.sin(x * 0.83 + z * 0.61)
    y = y + 0.165 + smooth(7.4, 11, distance) * 0.035 * waves
    y = graded(x, z, y, distance)
    for *pad, reach in terraces:
        y = y + (pad[7] - y) * (1 - smooth(0.0, reach, outside(pad, x, z))) * smooth(WALK, WALK + 3.0, distance)
    for deck in decks:
        y = deck.dig(x, z, y, distance)
    return y - dug(x, z)


def surface(x, z):
    """What stands on the ground stands at this height, on the street or off it."""
    distance = street.nearest(x, z)[0]
    y = np.where(distance < WALK, hill(x, z) + road_height(distance), height(x, z, distance))
    for deck in decks:
        y = np.maximum(y, deck.surface(x, z))
    return y


def slope(x, z, reach=0.4):
    """The ground's normal."""
    west, east, south, north = surface(x + np.array([-reach, reach, 0, 0]), z + np.array([0, 0, -reach, reach]))
    n = np.array([west - east, 2 * reach, south - north])
    return n / np.linalg.norm(n)


def jump_places():
    return [(street.at(s, line_offset(s))[0], v) for s, _, v in STREET_JUMPS + [(POOL, "", 7.0)]] + [(garden.at(s)[0], v) for s, _, v in GARDEN_JUMPS]


def report():
    print("course: %d points, checkpoints at %s m" % (len(COURSE), " ".join("%.0f" % gate[2] for gate in course_checkpoints())))
    line = racing_line()
    length, time, v = lap_time(line, jump_places())
    y = hill(*line.T)
    steps = np.hypot(*(np.roll(line, -1, 0) - line).T)
    grade = (np.roll(y, -8) - y) / np.maximum(sum(np.roll(steps, -k) for k in range(8)), 1e-6)
    print("lap: %.0f m, %.1f s, %.0f to %.0f km/h, average %.0f; from %.1f to %.1f m high, slopes %+.0f to %+.0f %%"
          % (length, time, v.min() * 3.6, v.max() * 3.6, length / time * 3.6, y.min(), y.max(), 100 * grade.min(), 100 * grade.max()))
    for name, path in (("street", street), ("garden", garden)):
        bend = Path.bend(path.points, False)
        print("%s: %.0f m, tightest bend %.1f m at %.0f m" % (name, path.length, 1 / bend.max(), path.s[bend.argmax()]))


if __name__ == "__main__":
    report()
