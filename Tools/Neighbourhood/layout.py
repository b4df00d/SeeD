# The lap, the shape of the ground, and an estimate of the lap time.
# Ground points are (x, z) in metres. The lap follows the street up the hill, leaves it where it is closed for works, and
# comes back to its start through the gardens. Everything runs in the racing direction; a positive offset is to the left, the inside of the loop.
import math
import numpy as np

STREET = [(-46, 24), (-45.5, 33), (-38, 41), (-22, 42), (-6, 40.5), (10, 42), (26, 40.5), (42, 41), (53, 33), (53, 21), (41, 13.5), (25, 13.5), (9, 12), (0, 0),
          (9, -12), (25, -14.5), (41, -11.5), (53, -17), (57, -30), (52, -41), (41, -45.5), (30, -52), (18, -57.5), (2, -58.5), (-14, -57.5), (-29, -55.5), (-41, -50), (-46, -41), (-46, -31)]
ROAD, GUTTER, CURB, VERGE, WALK = 3.1, 3.5, 3.7, 5.1, 6.5       # distances from the centre line to the end of each strip

GARDEN = [(55.7, -35.0), (54.9, -39.0), (52.6, -42.4), (49.0, -43.5), (46, -43.15), (41, -42.6), (33, -41.6), (25, -40.7), (17.6, -39.8), (11, -39.0), (5.6, -38.3), (1.4, -36.0), (-0.7, -31.0), (-2.0, -25.2), (-3.4, -18.6), (-4.6, -12.4), (-8.4, -9.4), (-12.3, -12.2), (-13.0, -17.6), (-15.4, -22.2), (-20.0, -23.4), (-25.5, -21.6), (-33, -20.5), (-41, -19.9), (-44.75, -18.35),
          (-46.3, -14.6), (-44.75, -10.85), (-41, -9.3), (-36, -7.9), (-31, -6.4), (-26.6, -4.9), (-22.2, -3.7), (-18.2, -2.7), (-14.4, -0.9), (-11.0, 1.7), (-9.2, 5.0), (-8.9, 8.6), (-10.2, 11.2), (-13.0, 12.0), (-17.0, 12.15), (-21.5, 12.4), (-26.5, 12.65), (-31.5, 12.95), (-35.2, 13.4), (-38.3, 14.4), (-41.0, 16.2), (-43.7, 18.6), (-46, 24)]        # from the bend at the top of the street, in one straight line over the trailer and the pool, to its start
GARDEN_HALF = 1.7                       # half the width of its lane

START = 46.0                            # metres along the street
DETOUR = [(114, 1.2), (117, 0.6), (119.3, -2.4), (121.6, -6.6), (124.4, -9.3), (127.4, -8.7), (130.2, -9.9), (132.6, -9.2), (133.4, -6.6), (134.6, -3.4), (137.5, -1.4), (141, -1.3)]      # round the yard sale: in by one end
DETOUR_HALF = 1.25                      # of a horseshoe drive, out by the other: (metres along the street, offset)
SALE = (125.0, 132.0)                   # the furniture on the road, metres along the street
TRAIL = [(30.6, 13.5), (28.4, 9.6), (25.2, 6.2), (22.3, 3.45), (19.6, 0.85), (16.9, -1.75), (16.4, -4.6), (18.9, -7.2), (23, -9.8), (25.2, -13.9)]      # the footpath through the park in the hairpin: shorter, if the bridge goes well
TRAIL_HALF = 1.1
BROOK = [(27, -2.6), (23.5, -3.2), (21.6, -1.2), (19.6, 0.85), (17.6, 2.9), (14, 3.6), (11, 1.2), (8.7, -0.5)]                # from the pond to a culvert under the sidewalk
POND = (31.0, -2.0, 4.5, 2.4)           # x, z, half its length and width

# The racing line on the street: (metres along it, offset), eased in between.
LINE = [(0, 0), (12, 0.2), (20, 0.5), (40, 0.4), (47, 0), (58, 1.9), (64.5, -1.9), (71, 1.9), (77.5, -1.9), (90, 0), (112, 1.2), (128, 1.2), (142, -1.4), (152, -0.6), (160, -1.9), (165.5, 1.9), (171, -1.9), (180, 0.2), (190, -1.4), (204, -0.4), (214, -0.6),
        (240, 0.5), (250, -0.6), (264, 0.6), (274, 0), (1000, 0)]
STRAIGHTS = [(20, 40), (214, 240)]       # in between the line runs straight, whatever the street does: a jump is there
GATES = [58, 64.5, 71, 77.5, 160, 165.5, 171]           # rows of straw bales that close all but the side of the line

# (metres along the street, name of the prop, speed a driver takes it at in m/s)
TWIN = 2.6                              # from the plywood to the one it lands on
STREET_JUMPS = [(30, "plywood", 7.5), (227, "pallets", 6.0)]


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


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


def straight(a, b):
    """(metres along the street, offset) of the straight line between two places of the racing line."""
    (p, q), S = (street.at(s, eased(LINE, s))[0] for s in (a, b)), np.arange(a, b + 0.1, 0.5)
    across = np.array([q[1] - p[1], p[0] - q[0]])
    return S, [(p - street.at(s)[0]) @ across / ((street.at(s, 1.0)[0] - street.at(s)[0]) @ across) for s in S]


straights = [straight(*ends) for ends in STRAIGHTS]


def line_offset(s):
    offset = eased(LINE, s)
    for S, across in straights:
        offset = np.where((s > S[0]) & (s < S[-1]), np.interp(s, S, across), offset)
    return offset


def line_turn(s):
    """The angle from the street's direction to the racing line's."""
    ahead, along = street.at(s + 0.5, line_offset(s + 0.5))[0] - street.at(s - 0.5, line_offset(s - 0.5))[0], street.at(s)[1]
    return math.atan2(ahead[0] * along[1] - ahead[1] * along[0], ahead @ along)


detour, trail, brook = Path([street.at(s, offset)[0] for s, offset in DETOUR], False, rounding=4), Path(TRAIL, False, rounding=10), Path(BROOK, False, rounding=4)
BRIDGE = float(trail.nearest(*np.array(BROOK[3]))[1])                                   # metres along the trail
LEAVES = float(street.nearest(*garden.points[0])[1])                                    # where the lap leaves the street for the gardens
WORKS = (LEAVES + 18.0, LEAVES + 45.0)                                                   # the street dug up behind it


def in_garden(x, z):
    """Metres along the garden's lane of what stands near a point."""
    return float(garden.nearest(x, z)[1])


TRAILER = float(garden.s[np.argmax(street.nearest(*garden.points.T)[0] > GUTTER)]) - 3.3          # its end over the kerb
WALL, TRAMPOLINE, KICKER, STAIRS, SANDBOX = (in_garden(*p) for p in ((24.0, -40.6), (-26.8, 12.65), (-31.5, -20.6), (-43.5, -10.6), (-31.6, -6.6)))
RISERS, TREAD = 5, 1.35                 # of the garden stairs that start at STAIRS: how many steps down, and how long each is
# (metres along it, name of the prop, speed a driver takes it at in m/s). The wall is the one cars jump from, over the pool; the lane goes around the sandbox
GARDEN_JUMPS = [(TRAILER, "loading_ramp", 9.0), (WALL, "pool", 9.7), (KICKER, "kicker", 7.0), (STAIRS, "stairs", 5.0), (SANDBOX, "sandbox", 7.0), (TRAMPOLINE, "trampoline", 7.0)]


def garden_half(s):
    """Half the width of the garden's lane: wider around the sandbox and the trampoline."""
    return GARDEN_HALF + 2.1 * smooth(SANDBOX - 7, SANDBOX - 3, s) * (1 - smooth(SANDBOX + 2.5, SANDBOX + 7.5, s)) + 1.4 * smooth(TRAMPOLINE - 8, TRAMPOLINE - 4, s) * (1 - smooth(TRAMPOLINE + 2, TRAMPOLINE + 6, s))


def detour_half(s):
    return np.full(np.shape(s), DETOUR_HALF)


def trail_half(s):
    return np.full(np.shape(s), TRAIL_HALF)


def walkway_half(s):
    return np.full(np.shape(s), GARDEN_HALF)


def way_home_half(s):
    return np.full(np.shape(s), GARDEN_HALF)


# The gravel path of the gardens goes from sidewalk to sidewalk. The lap comes over the lawn, from the pool, takes it from JOIN on,
# leaves it at FORK for a loop on the lawn, over the trampoline, and is back on it from REJOIN to the street.
JOIN = in_garden(-3.9, -16.0)
walkway = Path([(13.4, -18.6), (10.4, -20.7), (6.6, -21.6), (2.6, -21.1), (-0.9, -19.4)] + [garden.at(JOIN + d)[0] for d in (-1.0, -0.4, 0.2, 0.8)], False, rounding=4)
FORK, REJOIN = SANDBOX + 5.0, in_garden(-37.0, 13.4)
way_home = Path([garden.at(FORK + d)[0] for d in (-0.8, -0.2, 0.4)] + [(-24.9, -3.2), (-24.5, -1.0), (-25.4, 2.0), (-27.4, 5.2), (-30.2, 8.6), (-33.4, 11.2)] + [garden.at(REJOIN + d)[0] for d in (-1.0, -0.4, 0.2, 0.8)], False, rounding=4)
LANES = [(garden, garden_half), (detour, detour_half), (trail, trail_half), (walkway, walkway_half), (way_home, way_home_half)]             # what cars drive on off the street, and half its width at s metres


def on_the_lawn(s):
    """Whether the lap is on the grass, s metres along the garden's lane."""
    return np.any([(s > a) & (s < b) for a, b in LAWNS], axis=0)


def off_the_lanes(x, z):
    """Metres from the edge of the nearest lane."""
    return np.min([off - half(along) for path, half in LANES for off, along in [path.nearest(x, z)]], axis=0)


CHECKPOINT_SPACING = 10.0
POOL_GATE = 1.5                         # half the width of the checkpoint behind the pool: no way around
RUN_UP = 15.0                           # metres to the pool without a checkpoint: a car is put back at the last one, and has to clear the jump from there


def raced(s):
    """Whether the lap takes the street there."""
    s = np.asarray(s, float)
    return (s < DETOUR[0][0]) | (s > DETOUR[-1][0]) & (s < LEAVES)


def corners(radius=19.0, shortest=6.0):
    """The bends of the raced street: (from, to, 1 to the left or -1)."""
    turn = np.unwrap(np.arctan2(street.tangents[:, 0], street.tangents[:, 1]))
    bend = np.gradient(turn, street.s) * (street.s < LEAVES)
    side = np.where(np.abs(bend) > 1 / radius, np.sign(bend), 0)
    edges = np.concatenate([[0], np.nonzero(np.diff(side))[0] + 1, [len(side)]])
    return [(street.s[a], street.s[b - 1], int(side[a])) for a, b in zip(edges, edges[1:]) if side[a] and street.s[b - 1] - street.s[a] > shortest]


COURSE_STEP = 2.0


def legs():
    """The lap from the start line on: (path, from, to, offset of the line, how far a car can leave it to either side, half the width of a checkpoint)."""
    on_street = line_offset, lambda s: GUTTER - np.abs(line_offset(s)), lambda s: WALK + np.abs(line_offset(s))
    on_lane = lambda half: (np.zeros_like, half, lambda s: half(s) + 0.8)
    return [(street, START, DETOUR[0][0], *on_street), (detour, 0, detour.length, *on_lane(detour_half)), (street, DETOUR[-1][0], LEAVES, *on_street),
            (garden, 0, garden.length, *on_lane(garden_half)), (street, 0, START, *on_street)]


def course_points():
    """The racing line, every COURSE_STEP metres: x, z, how far a car can leave it to either side, and half the width of a checkpoint there."""
    rows = []
    for path, a, b, offset, lane, gate in legs():
        S = np.arange(a, b, 0.25)
        rows.append(np.column_stack([[path.at(s, o)[0] for s, o in zip(S, offset(S))], lane(S), gate(S)]))
    line = np.concatenate(rows + [rows[0][:1]])
    along = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(line[:, :2], axis=0).T))])
    return np.stack([np.interp(np.linspace(0, along[-1], round(along[-1] / COURSE_STEP) + 1)[:-1], along, line[:, k]) for k in range(4)], 1)


def course_checkpoints():
    """Every CHECKPOINT_SPACING metres of the course: (number, path, metres along it, half the width). One of them right behind
    the pool, none in the run-up to it. The footpath through the park has the same ones as the stretch of street it cuts: either way counts."""
    course, half = Path(COURSE[:, :2], True), COURSE[:, 3]
    count = round(course.length / CHECKPOINT_SPACING)
    gates = [(k * course.length / count, float(np.interp(k * len(half) / count, np.arange(len(half)), half))) for k in range(1, count)]
    wall, pool = (float(course.nearest(*garden.at(WALL + along)[0])[1]) for along in (0, DECK[1]))
    gates = [gate for gate in gates if gate[0] < wall - RUN_UP] + [(pool, POOL_GATE)] + [gate for gate in gates if gate[0] > pool + CHECKPOINT_SPACING / 2]
    leaves, joins = (float(course.nearest(*trail.points[end])[1]) for end in (0, -1))
    street_way = [(k + 1, course, s, width) for k, (s, width) in enumerate(gates)]
    cut = [number for number, _, s, _ in street_way if leaves < s < joins]
    return street_way + [(number, trail, trail.length * (k + 1) / (len(cut) + 1), TRAIL_HALF + 0.8) for k, number in enumerate(cut)]


POOL = (2.90, 1.50, 0.76)               # an inflatable pool: metres from the wall to its middle, radius, height
POOL_LONG = 2.10                        # its two halves are that far from the middle: much wider than the ramp, or nobody sees what is jumped over
KICK = (-2.25, -0.25, 0.46)             # the ramp before it: from, to, height
DROP = 0.50                             # from the terrace down to the deck: the water is a hand above the terrace
DECK = (0.0, 4.90, 13.5, 4.10)           # the boards under the pool: from, to, end of the stairs, half the width
WAY_OUT = WALL + 18.0                    # the gate of the pool's garden, metres along the lane
LAWNS = [(WALL + 0.1, JOIN), (FORK, REJOIN)]        # the lap on the grass, along the garden's lane
HOP = (2.60, 0.58)                       # the trampoline: radius, height
LEAP = (-6.40, -5.10, 0.40)              # the ramp before it: from, to, height. Low and far enough to land on the near half of the bed

# What is jumped on the course: (path, metres along it, offset, from, to), its first ramp to the end of its landing
JUMPS = [(street, 30, line_offset(30), -0.75, TWIN + 0.75), (street, 227, line_offset(227), -3.3, 3.3), (garden, TRAILER, 0, -3.25, 3.0), (garden, WALL, 0, KICK[0], DECK[2]),
         (garden, KICKER, 0, -0.65, 0.65), (garden, STAIRS, 0, -1.0, (RISERS - 1) * TREAD), (garden, SANDBOX, 0, -3.2, 1.7), (garden, TRAMPOLINE, 0, LEAP[0], HOP[0] + 0.1)]
COURSE = course_points()


def on_a_jump(path, s, before=1.5, after=1.5):
    """Whether s metres along a path is on a jump, or that close to it."""
    return any(way is path and start - before < s - at < end + after for way, at, _, start, end in JUMPS)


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
    return (6.4 * bump(x, z, 56, -34, 37, 36) + 3.0 * bump(x, z, -44, -46, 28, 30) + 0.9 * bump(x, z, 24, 12, 10, 14) + 0.6 * bump(x, z, -2, 42, 9, 14)
            + 9.0 * smooth(90, 330, np.hypot(x, z)) * (0.6 + 0.4 * np.sin(np.arctan2(z, x) * 5 + 1)))


def cut():
    """The street is level across, cut into the hill: how much the ground moved there. Its height is the one of its middle, eased into the hill behind the sidewalk."""
    relief = Relief(0.5)
    X, Z = np.meshgrid(np.arange(relief.y.shape[1]) * 0.5 - EDGE_X, np.arange(len(relief.y)) * 0.5 - EDGE_Z)
    distance = street.nearest(X, Z)[0]
    near = distance < WALK + 6
    x, z, middle = X[near], Z[near], np.concatenate([street.points[::3], garden.points[-60:-3:3]])       # the garden comes in where the street starts
    levels = natural(*middle.T)
    for part in np.array_split(np.arange(len(x)), len(x) // 5000 + 1):
        weight = ((x[part, None] - middle[:, 0]) ** 2 + (z[part, None] - middle[:, 1]) ** 2 + 0.5) ** -4.0
        x[part] = weight @ levels / weight.sum(1) - natural(x[part], z[part])
    relief.y[near] = x * (1 - smooth(WALK + 0.5, WALK + 6, distance[near]))
    return relief


bench = cut()


def over_the_stairs(s, y):
    """The garden's lane stays high through its western bend, then goes down under the stairs, a little below their treads."""
    top, foot = float(np.interp(STAIRS - 14, s, y)), STAIRS + (RISERS - 1) * TREAD
    bottom = float(np.interp(foot, s, y))
    down = np.interp(s, (STAIRS - 0.6, STAIRS - 0.1, foot - 0.1, foot), (top, top - (top - bottom) / RISERS - 0.05, bottom - 0.05, bottom))
    return np.where(s < foot, y + (down - y) * smooth(STAIRS - 18, STAIRS - 12, s), y)


def level(path, half, reach, shape=lambda s, y: y):
    """A lane too is level across, up to the sidewalks: how much the ground moves for it. shape: of its heights along the way."""
    X, Z = np.meshgrid(np.arange(bench.y.shape[1]) * bench.STEP - EDGE_X, np.arange(len(bench.y)) * bench.STEP - EDGE_Z)
    off, along = path.nearest(X, Z)
    ground = lambda x, z: natural(x, z) + bench(x, z)
    weight = (1 - smooth(half + 0.2, half + reach, off)) * smooth(WALK + 0.1, WALK + 2.0, street.nearest(X, Z)[0])
    middle = ground(*path.points.T)
    even = shape(path.s, np.array([np.average(middle, weights=np.exp(-((path.s - s) / 2.0) ** 2)) for s in path.s]))
    return (np.interp(along, path.s, even) - ground(X, Z)) * weight


for lane in ((trail, TRAIL_HALF, 3.5), (garden, GARDEN_HALF, 3.5, over_the_stairs), (detour, DETOUR_HALF, 2.5), (walkway, GARDEN_HALF, 2.5), (way_home, GARDEN_HALF, 2.5)):
    bench.y += level(*lane)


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
    return y + (banked - y) * smooth(WALK, WALK + 2.0, distance) * smooth(0.3, 3.0, off_the_lanes(x, z))       # the lanes keep their own slope


def graded(x, z, y, distance):
    """The way from a house down to the sidewalk: one even slope, level across at the house, the lawn eased to it on both sides."""
    if not grades:
        return y
    away = outside(np.array(grades).T[:7].reshape(7, -1, *[1] * np.ndim(y)), x, z)
    reached = np.nonzero((away < 1.6).reshape(len(grades), -1).any(1))[0]
    if not len(reached):
        return y
    keep = smooth(WALK - 0.1, WALK + 0.1, distance)
    for k in reached:
        px, pz, yaw, x0, x1, z0, z1, top, left, right = grades[k]
        c, s = math.cos(yaw), math.sin(yaw)
        u, v = np.clip(((x - px) * c - (z - pz) * s - x0) / (x1 - x0), 0, 1), np.clip(((x - px) * s + (z - pz) * c - z0) / (z1 - z0), 0, 1)
        level = top + (left + (right - left) * u - top) * (v + smooth(0, 1, v)) / 2
        y = y + (level - y) * (1 - smooth(0.12, 1.6, away[k])) * keep
    return y


class Terrace:
    """The pool's garden on the hill: level ground held by a wall, and in front of it, lower, a deck on posts and its stairs down to the lawn."""
    WIDE, WINGS = 5.1, 2.6                  # half the width of the wall at its full height, and the metres it takes to run out at each end
    BACK = 2.6                              # the level ground behind it, no longer than the ramp: who comes down the hill sees the water
    SUNK = 0.30                             # and lower than the hill it is dug in
    THICK = 0.30                            # the ground steps down inside the wall

    def __init__(self, x, z, yaw):
        self.x, self.z, self.yaw = x, z, yaw
        self.top_level = float(height(*self.world(0, -self.BACK))) - self.SUNK
        self.level = self.top_level - DROP
        self.foot = [float(height(*self.world(u, DECK[2]))) + 0.035 - self.level for u in (-DECK[3], DECK[3])]

    def world(self, u, v):
        c, s = math.cos(self.yaw), math.sin(self.yaw)
        return self.x + u * c + v * s, self.z - u * s + v * c

    def local(self, x, z):
        c, s = math.cos(self.yaw), math.sin(self.yaw)
        return (x - self.x) * c - (z - self.z) * s, (x - self.x) * s + (z - self.z) * c

    def top(self, u, v):
        """The boards above the level: flat, then the way down."""
        t = np.clip((np.asarray(v, float) - DECK[1]) / (DECK[2] - DECK[1]), 0, 1)
        return (0.7 * t + 0.3 * smooth(0, 1, t)) * (self.foot[0] + (self.foot[1] - self.foot[0]) * (np.asarray(u, float) / DECK[3] + 1) / 2)

    def surface(self, x, z):
        u, v = self.local(x, z)
        return np.where((np.abs(u) < DECK[3]) & (v > DECK[0]) & (v < DECK[2]), self.level + self.top(u, v), -99.0)

    def shape(self, x, z, y, distance):
        """The ground dug under the boards and filled behind the wall."""
        u, v = self.local(x, z)
        boards = self.level + self.top(np.clip(u, -DECK[3], DECK[3]), v) - 0.10 - 0.22 * (1 - smooth(DECK[2] - 1.2, DECK[2] - 0.1, v))       # below the lowest edge of every step
        under = (v > -self.THICK) * (1 - smooth(DECK[2], DECK[2] + 0.5, v)) * (1 - smooth(0, 2.2, np.abs(u) - DECK[3]))
        y = y - np.maximum(y - boards, 0) * under
        behind = (1 - smooth(self.WIDE, self.WIDE + self.WINGS, np.abs(u))) * (1 - smooth(self.BACK - 1, self.BACK + 5, -v)) * (1 - smooth(-self.THICK, -0.04, v)) * smooth(WALK + 0.3, WALK + 2.0, distance)
        return y + (self.top_level - y) * behind


class Stairs:
    """Down the garden's lane, across all its width: the landing, then treads that follow its bend. The last step is the ground."""
    HALF, LANDING = GARDEN_HALF + 0.10, 1.0

    def __init__(self):
        top, bottom = (float(height(*garden.at(s)[0])) + 0.03 for s in (STAIRS - self.LANDING, STAIRS + (RISERS - 1) * TREAD + 0.2))
        self.rise = (top - bottom) / RISERS
        self.treads = [(STAIRS - self.LANDING, STAIRS, top)] + [(STAIRS + k * TREAD, STAIRS + (k + 1) * TREAD, top - self.rise * (k + 1)) for k in range(RISERS - 1)]

    def surface(self, x, z):
        off, along = garden.nearest(x, z)
        return np.max([np.where((off < self.HALF) & (along >= a) & (along < b), y, -99.0) for a, b, y in self.treads], axis=0)


pool_terraces, stairs = [], []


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
    for terrace in pool_terraces:
        y = terrace.shape(x, z, y, distance)
    return y - dug(x, z)


def surface(x, z):
    """What stands on the ground stands at this height, on the street or off it."""
    distance = street.nearest(x, z)[0]
    y = np.where(distance < WALK, hill(x, z) + road_height(distance), height(x, z, distance))
    for built in pool_terraces + stairs:
        y = np.maximum(y, built.surface(x, z))
    return y


def slope(x, z, reach=0.4):
    """The ground's normal."""
    west, east, south, north = surface(x + np.array([-reach, reach, 0, 0]), z + np.array([0, 0, -reach, reach]))
    n = np.array([west - east, 2 * reach, south - north])
    return n / np.linalg.norm(n)


def jump_places():
    return [(street.at(s, line_offset(s))[0], v) for s, _, v in STREET_JUMPS] + [(garden.at(s)[0], v) for s, _, v in GARDEN_JUMPS]


def flight(speed, drag=0.0):
    """The jump over the pool on paper: by how much the wheels clear its far rim, and where they land, in metres from the wall."""
    x0, tan = KICK[1], 1.4 * KICK[2] / (KICK[1] - KICK[0])
    y = lambda v: KICK[2] + tan * (v - x0) - 9.81 * (v - x0) ** 2 * (1 + tan * tan) / (2 * speed * speed)
    v = np.linspace(x0, 25, 2000)
    return y(POOL[0] + POOL[1]) - (POOL[2] - DROP), v[np.argmax(y(v) < -DROP + np.interp(v, DECK[1:3], (0, float(np.mean(pool_terraces[0].foot)))) if pool_terraces else v > 24)]


def report():
    print("course: %d points, checkpoints at %s m" % (len(COURSE), " ".join("%.0f" % gate[2] for gate in course_checkpoints())))
    line = COURSE[:, :2]
    length, time, v = lap_time(line, jump_places())
    y = hill(*line.T)
    grade = (np.roll(y, -4) - y) / (4 * COURSE_STEP)
    print("lap: %.0f m, %.1f s, %.0f to %.0f km/h, average %.0f; from %.1f to %.1f m high, slopes %+.0f to %+.0f %%"
          % (length, time, v.min() * 3.6, v.max() * 3.6, length / time * 3.6, y.min(), y.max(), 100 * grade.min(), 100 * grade.max()))
    at = np.concatenate([[0], np.cumsum(length / len(v) / v)])
    begin = 0.0
    for (path, a, b, *_), name in zip(legs(), ("street", "yard sale", "street", "gardens", "street")):
        end = begin + (b - a)
        seconds = np.interp([begin, end], np.linspace(0, length, len(at)), at)
        print("    %-10s %4.0f m %5.1f s, %.0f km/h" % (name, b - a, seconds[1] - seconds[0], 3.6 * (b - a) / (seconds[1] - seconds[0])))
        begin = end
    for name, path in (("street", street), ("garden", garden), ("detour", detour)):
        bend = Path.bend(path.points, False)
        print("%s: %.0f m, tightest bend %.1f m at %.0f m" % (name, path.length, 1 / bend.max(), path.s[bend.argmax()]))


if __name__ == "__main__":
    report()
