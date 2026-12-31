# The street: asphalt, kerbs and sidewalks, and everything painted on it.
import functools, itertools, math
import numpy as np
import cracks, paving, plants, props
from gltf import Mesh, UP, unit
from layout import CURB, DETOUR_HALF, GARDEN_HALF, GATES, GUTTER, ROAD, START, STREET_JUMPS, TRAIL_HALF, VERGE, WALK, WORKS, corners, trail, detour, garden, height, hill, line_offset, on_a_jump, raced, road_height, smooth, street, surface, swell, within_reach
from world import ground, lowered, on_path, rng, scene, shared, unseen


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

    def on(self, a, d, y):
        """The points at a metres along, d from the centre and y above the hill."""
        a, d = np.broadcast_arrays(np.asarray(a, float) % self.along[-1], np.asarray(d, float))
        x, z = (np.interp(a, self.along, self.centre[:, k]) + np.interp(a, self.along, self.out[:, k]) * d for k in (0, 1))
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
    """Wider where a lane crosses at an angle."""
    for path, half in ((garden, GARDEN_HALF + 0.25), (detour, DETOUR_HALF + 0.5), (trail, TRAIL_HALF + 0.9)):
        off, along = street.nearest(*path.points.T)
        for i in np.nonzero(np.diff((off < GUTTER).astype(int)))[0]:
            across = abs(float(np.cross(path.tangents[i], street.at(along[i])[1])))
            lowered.append((*path.points[i], half / max(across, 0.45)))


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
    edge = rail.at(WALK + 0.75)
    beyond = height(*edge.T) - hill(*edge.T) - 0.006
    open_road()
    open_gutters(rail)
    paving.open_slabs(rail)
    for start in range(0, len(rail.along) - 1, n):
        piece = slice(start, min(start + n + 1, len(rail.along)))
        bed, turf, gutter, felt = Mesh("street_bed_%d" % (start // n)), Mesh("street_%d" % (start // n)), Mesh("gutter_%d" % (start // n)), Mesh("collider_street_%d" % (start // n))
        rail.strip(turf, "grass", piece, [(CURB + (VERGE - CURB) * f, kerb + (back - kerb) * f) for f in np.linspace(0, 1, 11)])
        rail.strip(gutter, "concrete", piece, [(ROAD, 0), (GUTTER - 0.01, channel * 1.05)])
        rail.strip(gutter, "crack_dirt", piece, [(GUTTER - 0.004, lip - 0.02), (GUTTER + 0.022, kerb - 0.012), (CURB, kerb - 0.012), (CURB + 0.02, kerb)])        # between the stones
        for low in ([(0.001, 0.005), (ROAD, -0.034), (GUTTER, -0.05)], [(VERGE + 0.01, back - 0.022), (WALK - 0.01, 0.14)]):       # no daylight through the cracks
            rail.strip(bed, "crack", piece, low)
        for profile in ([(ROAD, 0), (GUTTER - 0.03, channel), (GUTTER, lip), (GUTTER + 0.03, kerb), (CURB, kerb)], [(VERGE, back), (WALK - 0.03, 0.164), (WALK + 0.75, beyond)]):
            rail.strip(felt, "asphalt", piece, profile)
        scene.add("Solid", turf)
        scene.add("Foliage", bed)
        scene.add("Foliage", cracks.cut(gutter))
        unseen.add("Colliders", felt)
    kerbstones(rail)
    asphalt(rail)
    verge(rail)
    paving.aprons(rail)
    paving.sidewalk(rail)
    paving.slabs(rail)
    edges(rail)
    paint_lines()
    decals()


def on_road(s, offset):
    """The points of the asphalt at s metres, offset from the centre."""
    s, offset = np.asarray(s, float), np.asarray(offset, float)
    (x, z), (tx, tz) = (np.stack([np.interp(s, street.s, v[:, k]) for k in (0, 1)]) for v in (street.points, street.tangents))
    long = np.hypot(tx, tz)
    x, z = x + tz / long * offset, z - tx / long * offset
    return np.stack([x, hill(x, z) + road_height(offset), z], -1)


AGES = ("asphalt", "asphalt_old", "asphalt", "asphalt_dark", "asphalt_old", "asphalt", "asphalt_dark", "asphalt", "asphalt_old")
patches = []                                # (s, offset, half its length, half its width) where it was dug up and closed
potholes = []                               # (s, offset, radius)


def asphalt(rail):
    """Seen with its cracks, felt without them."""
    across, spans = np.linspace(-ROAD, ROAD, 25), np.linspace(0, street.length, round(street.length / 9) + 1)
    for k, (a, b) in enumerate(zip(spans, spans[1:])):
        s, o = np.meshgrid(np.linspace(a, b, round((b - a) / 0.3) + 1), across)
        m = Mesh("asphalt_%d" % k)
        m.grid(AGES[k * len(AGES) // (len(spans) - 1)], on_road(s, o), np.stack([s, -o], 2))
        scene.add("Foliage", cracks.cut(m))
        s, o = np.meshgrid(np.linspace(a, b, round((b - a) / 0.12) + 1), np.linspace(-ROAD, ROAD, 45))
        p, felt = on_road(s, o), Mesh("collider_asphalt_%d" % k)
        for at, offset, r in potholes:
            p[..., 1] -= 0.010 * (1 - smooth(0.4 * r, 1.3 * r, np.hypot(s - at, o - offset)))
        felt.grid("asphalt", p)
        unseen.add("Colliders", felt)
    ends = Mesh("asphalt_ends")
    for cap in rail.caps:
        rail.strip(ends, "asphalt", cap, [(d, road_height(d)) for d in np.linspace(0.001, ROAD, 7)])
    scene.add("Solid", ends)


def open_road():
    """What years of frost, trucks and pipes did to the asphalt."""
    rng, loose, m = np.random.default_rng(900), np.random.default_rng(901), Mesh("road_repairs")
    for s in np.arange(6, street.length, 14.0):
        patches.append((s, rng.uniform(-1.9, 1.9), rng.uniform(0.5, 1.4), rng.uniform(0.4, 0.8)))
    patches.extend(((a + b) / 2, o, (b - a) / 2, 0.28) for a, b, o in ((86, 113, -0.8), (198, 219, 2.1), (240, 262, -1.6), (342, 384, 0.7)))      # the water main
    for s, o, long, wide in patches:
        patch(m, s, o, long, wide, rng)

    def across(line, width, sealed=False, **how):
        """Not through a patch: it came later."""
        line = np.asarray(line)
        whole = (np.abs(line[:, 1]) < ROAD - 0.004) & (line[:, 0] > 0.2) & (line[:, 0] < street.length - 0.2)
        for s, o, long, wide in patches:
            whole &= (np.abs(line[:, 0] - s) > long + 0.03) | (np.abs(line[:, 1] - o) > wide + 0.03)
        cuts = np.flatnonzero(np.diff(np.concatenate([[0], whole, [0]])))
        for a, b in zip(cuts[::2], cuts[1::2]):
            if b - a > 2 and sealed:
                cracks.seal(m, line[a:b], np.broadcast_to(width, len(line))[a:b], on_road)
            elif b - a > 2:
                cracks.crack(line[a:b], np.broadcast_to(width, len(line))[a:b], on_road, **how)
    s = 5.0
    while s < street.length - 3:            # frost: from one side to the other, with a branch or two
        start = -1 if rng.random() < 0.5 else 1
        line = cracks.wander((s, start * ROAD), -start * math.pi / 2, (2 * ROAD + 1) * (1 if rng.random() < 0.6 else rng.uniform(0.3, 0.7)), rng)
        if rng.random() < 0.3:
            across(line, cracks.uneven(len(line), 0.027, rng), True)
        else:
            across(line, cracks.uneven(len(line), rng.uniform(0.007, 0.014), rng))
            for _ in range(int(rng.integers(0, 4))):
                branch = cracks.wander(line[rng.integers(len(line))], rng.uniform(0, 6.28), rng.uniform(0.3, 1.3), rng)
                across(branch, cracks.uneven(len(branch), 0.006, rng))
        s += rng.uniform(4.0, 9.0)
    for o, width, share in ((0.07, 0.009, 0.75), (-1.55, 0.007, 0.35), (1.60, 0.007, 0.35), (-2.45, 0.008, 0.4), (2.50, 0.008, 0.4)):   # the paver's seam, the wheels of trucks
        s = rng.uniform(1, 6)
        while s < street.length - 3:
            long = rng.uniform(2, 9)
            if rng.random() < share:
                line = cracks.wander((s, o), 0.0, long, rng, turn=0.16)
                line[:, 1] = o + (line[:, 1] - o) * 0.4
                sealed = rng.random() < 0.25
                across(line, cracks.uneven(len(line), 0.027 if sealed else width, rng), sealed)
            s += long + rng.uniform(0.5, 3)
    for side in (-1, 1):                    # its edge crumbles along the gutter
        S = np.arange(0.3, street.length - 0.3, 0.05)
        wave = np.interp(S, np.arange(0, street.length + 1, 0.35), rng.random(int(street.length / 0.35) + 4)[:len(np.arange(0, street.length + 1, 0.35))])
        width = 0.007 + 0.050 * wave ** 4 + 0.004 * rng.random(len(S))
        for a in range(0, len(S) - 1, 200):
            piece = slice(a, a + 201)
            cracks.crack(np.stack([S[piece], side * (ROAD - 0.001 - width[piece] / 2)], 1), width[piece], on_road, "crack_dirt")
        for s in np.arange(3, street.length - 3, 5.5):
            r = rng.uniform(0.05, 0.13)
            cracks.pit((s + rng.uniform(-2, 2), side * (ROAD - 0.5 * r)), (r * rng.uniform(1, 2.2), r), on_road, rng, "crack_dirt", 0.012, (-ROAD + 0.001, ROAD - 0.001))
    ramps = [s + d for s, _, _ in STREET_JUMPS for d in (0, 5)]
    clear = lambda s, o, r: all(abs(s - at) > 5 for at in ramps) and all(abs(s - at) > long + r or abs(o - offset) > wide + r for at, offset, long, wide in patches)
    for k in range(17):
        size = rng.uniform(0.6, 1.2), rng.uniform(0.35, 0.6)
        tries = [(9 + 21.5 * k + rng.uniform(-8, 8), rng.choice([-1, 1]) * rng.uniform(1.5, 2.35)) for _ in range(12)]
        s, o = next((t for t in tries if t[0] < street.length - 3 and clear(*t, 0.4)), (None, None))
        if s:
            r = rng.uniform(0.11, 0.17) if k % 2 else 0.0
            cracks.crazed((s, o), size, on_road, rng, rng.uniform(-0.2, 0.2), r)
            if r:
                potholes.append((s, o, r))
                for _ in range(26):         # what came out of it
                    a, far = loose.uniform(0, 6.28), potholes[-1][2] * (1.1 + loose.exponential(0.7))
                    plants.pebble(m, "pebbles", on_road(s + far * math.cos(a), np.clip(o + far * math.sin(a), 0.1 - ROAD, ROAD - 0.1)), 0.004 + 0.013 * loose.random() ** 3, loose)
                cracks.pit((s, o), (potholes[-1][2] * 1.3, potholes[-1][2]), on_road, rng, "pothole", 0.020)
    scene.spread("Foliage", m)


def patch(m, s, o, long, wide, rng):
    """New asphalt, a little proud, and the tar around it."""
    a, b = (np.concatenate([[-h, -h + 0.004, -h + 0.02], np.linspace(-h + 0.12, h - 0.12, max(3, int(2 * h / 0.25))), [h - 0.02, h - 0.004, h]]) for h in (long, wide))
    x, y = np.meshgrid(a, b)
    edge = np.minimum(long - np.abs(x), wide - np.abs(y))
    ragged = 0.012 * np.stack([np.sin(23 * y + s) + 0.5 * np.sin(61 * y), np.sin(19 * x + o) + 0.5 * np.sin(53 * x)])
    at_s, at_o = s + x + ragged[0], np.clip(o + y + ragged[1], 0.004 - ROAD, ROAD - 0.004)
    p = on_road(at_s, at_o)
    p[..., 1] += -0.001 + 0.0052 * smooth(0, 0.02, edge)
    m.grid("asphalt_new", p, np.stack([at_s, -at_o], 2))
    for i in (0, -1):
        cracks.seal(m, np.stack([at_s[i], at_o[i]], 1), 0.028, on_road)
        cracks.seal(m, np.stack([at_s[:, i], at_o[:, i]], 1), 0.028, on_road)


def open_gutters(rail):
    """Its joints, and the cracks that start from them."""
    rng, place = np.random.default_rng(910), lambda a, d: rail.on(a, d, -0.0126 * (1 - np.interp(a % rail.along[-1], rail.along, rail.lowered)) * (np.asarray(d) - ROAD) / (GUTTER - 0.01 - ROAD))
    for a in np.arange(1.0, rail.along[-1] - 1, 2.4):
        cracks.crack(np.stack([np.full(6, a), np.linspace(ROAD, GUTTER - 0.012, 6)], 1), 0.009, place, "crack_dirt", 0.008)
        if rng.random() < 0.35:
            line = cracks.wander((a + rng.uniform(0.3, 1.8), ROAD), math.pi / 2, 0.6, rng)
            line = line[line[:, 1] < GUTTER - 0.01]
            cracks.crack(line, cracks.uneven(len(line), 0.007, rng, False), place, "crack_dirt")


def kerbstones(rail):
    """Laid one after the other, their edge worn round and chipped by hub caps."""
    rng, long = np.random.default_rng(920), 0.9
    paint, count = painted_corners(rail), round(rail.along[-1] / long)
    long, m = rail.along[-1] / count, Mesh("kerbstones")
    for k in range(count):
        a = np.linspace(k * long + 0.004, (k + 1) * long - 0.004, 16)
        c = np.interp(a, rail.along, rail.lowered)
        high, foot, r = 0.13 - 0.126 * c, -0.03 * (1 - c) - 0.012, 0.024 * (1 - c) + 0.002
        chip = np.zeros(len(a))
        for _ in range(int(rng.integers(0, 4))):
            chip = np.maximum(chip, rng.uniform(0.3, 1) * np.clip(1 - np.abs(a - rng.uniform(a[0], a[-1])) / rng.uniform(0.04, 0.12), 0, 1))
        chip *= (1 - c) * (1 + 0.3 * rng.random(len(a)))
        shift, rise = rng.normal(0, 0.0018), rng.normal(0, 0.0018) * (1 - c)
        profile = [(GUTTER - 0.016 * (1 - c), foot), (GUTTER - 0.004, high - 2.2 * r)]
        profile += [(GUTTER - 0.004 + r * (1 - math.cos(t)) + 0.012 * chip * math.sin(t + 0.4), high - r * (1 - math.sin(t)) - 0.010 * chip * math.sin(t + 0.4)) for t in np.linspace(0, math.pi / 2, 5)]
        profile += [(CURB - 0.001, high)]
        rows = [rail.on(a, d + shift, y + rise) for d, y in profile]
        middle = int(np.searchsorted(rail.along, (k + 0.5) * long))
        material = ("kerb_red", "kerb_white")[k % 2] if paint[middle] and c.max() < 0.5 else ("concrete", "concrete_old", "concrete")[int(rng.integers(3))]
        run = np.concatenate([[0], np.cumsum([np.hypot(*(np.array([np.mean(v) for v in q]) - [np.mean(v) for v in p])) for p, q in zip(profile, profile[1:])])])
        m.grid(material, rows, [np.stack([a + 0.37 * k, np.full(len(a), -v)], 1) for v in run])
        for end, order in ((0, 1), (-1, -1)):
            m.face(material, [row[end] for row in rows][::order])
    scene.spread("Foliage", m, 12.0)


def in_pairs(rail, d, room, step, share=1.0):
    """Marks every step where grass grows beside the aprons, taken two by two when both do: (metres along, is it a pair)."""
    marks = np.arange(step / 2, rail.along[-1], step)
    grown, k = on_grass(rail, marks, d, room) & (rng.random(len(marks)) < share), 0
    while k < len(marks):
        both = k + 1 < len(marks) and grown[k] and grown[k + 1]
        if grown[k]:
            yield marks[k] + (step / 2 if both else 0), both
        k += 1 + both


def lay_along(rail, a, d, mesh, turn, scale):
    """Leaning with the ground along the rail."""
    p, before, after = rail.place(np.array([a, a - 0.4, a + 0.4]), d)
    out = [float(np.interp(a, rail.along, rail.out[:, k])) for k in (0, 1)]
    way = unit(after - before)
    scene.add("Foliage", mesh, *p, math.atan2(*out) + turn, scale, unit(UP - way * way[1]))


def verge(rail):
    blades = [shared(plants.grass_patch, "verge_%d" % k, 60 + k, 0.5, 250) for k in range(3)]
    strips = [shared(plants.pair, "verge_long_%d" % k, blades[k], blades[(k + 1) % 3], 0.25) for k in range(3)]
    for d in (CURB + 0.28, CURB + 0.72, CURB + 1.14):
        for a, both in in_pairs(rail, d, 0.27, 0.5):
            x, _, z = rail.place(a, d)
            if swell(x, z) < 0.045:         # bare over the roots
                lay_along(rail, a, d, (strips if both else blades)[int(rng.integers(3))], 0.0, (1, 1, 0.9))


def on_grass(rail, marks, d, room):
    """Which marks, d from the centre, are beside the aprons."""
    free = np.ones(len(marks), bool)
    for a, half in rail.entries:
        free &= np.abs(rail.apart(marks, a)) > half + 0.55 * np.clip((VERGE - d) / (VERGE - CURB), 0, 1) + room
    return free


def edges(rail):
    """Grass that leans over the kerb and the sidewalk, and the dirt it holds there."""
    fringe = [shared(plants.fringe, "fringe_%d" % k, 65 + k) for k in range(4)]
    strips = [shared(plants.pair, "fringe_long_%d" % k, fringe[k], fringe[(k + 1) % 4], 0.23) for k in range(4)]
    for d, turn, share in ((CURB + 0.025, math.pi, 0.92), (VERGE - 0.015, 0.0, 0.95), (WALK + 0.03, math.pi, 0.95)):
        for a, both in in_pairs(rail, d, 0.24, 0.46, share):
            beyond = rail.place(a, d + 0.4)
            if d < WALK or ground.free(beyond[0], beyond[2], 0.2):
                lay_along(rail, a, d, (strips if both else fringe)[int(rng.integers(4))], turn, (1, rng.uniform(0.7, 1.25), rng.uniform(0.6, 1.3)))
    m, fine = Mesh("edge_earth"), np.arange(0, rail.along[-1], 0.07)
    for d, side, wide in ((CURB + 0.004, -1, 0.05), (VERGE, 1, 0.09), (WALK, -1, 0.10)):
        open_to_grass = on_grass(rail, fine, d, 0.04)
        cuts = np.flatnonzero(np.diff(np.concatenate([[0], open_to_grass, [0]])))
        for a, b in zip(cuts[::2], cuts[1::2]):
            for first in range(a, b - 5, 160):
                run = fine[first:min(first + 161, b)]
                if len(run) > 5:
                    paving.lip(m, "crack_dirt", rail.place(run, d)[:, ::2], side, rng, wide)
    sand = lambda x, z: hill(x, z) - 0.010
    for first in range(0, len(fine) - 6, 160):      # washed down along the kerb
        run = fine[first:first + 161]
        paving.lip(m, "grit", rail.on(run, GUTTER - 0.012, 0)[:, ::2], -1, rng, 0.17, 0.0, sand, 0.007)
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
            S = S[(np.abs(line_offset(S) + side * TRACK_HALF) < ROAD - 0.1) & raced(S)]
            if len(S) > 2:
                ribbon(m, CHILDREN[(k + side) % len(CHILDREN)], [(s, line_offset(s) + side * TRACK_HALF) for s in S], 0.2, 0.006, 4.0)
        for path in (detour, garden):       # and where it leaves the road, up to the kerb
            S = np.array([s for s in np.arange(0, path.length, 0.3) if street.nearest(*path.at(s, side * TRACK_HALF)[0])[0] < ROAD - 0.1 and not on_a_jump(path, s, 0.2)])
            for part in np.split(S, np.flatnonzero(np.diff(S) > 0.5) + 1):
                if len(part) > 2:
                    ribbon(m, CHILDREN[(3 + side) % len(CHILDREN)], [(s, side * TRACK_HALF) for s in part], 0.2, 0.006, 4.0, path)
    for s in np.arange(1, street.length - 2, 2.6):
        if not WORKS[0] - 1.5 < s < WORKS[1]:
            ribbon(m, "road_yellow", [(s + d, 0) for d in np.linspace(0, 1.2, 5)], 0.09)
    scene.spread("Foliage", cracks.cut(m))


def decals():
    old, m = Mesh("road_wear"), Mesh("road_signs")
    arrows = itertools.cycle(["chalk_arrow_%d" % k for k in range(4)])
    for s in np.arange(3, street.length - 12, 10.0):        # polished by the cars of every day
        for o in (-2.35, -0.85, 0.85, 2.35):
            ribbon(old, "wheel_track", [(s + d, o + 0.12 * math.sin((s + d) * 0.17 + o)) for d in np.linspace(0, 10, 34)], 0.46, 0.0028, 1.8)
    for s0, s1, side in corners():
        for k in range(3):                                  # tires that slid
            a, b, shift = s0 - rng.uniform(0, 4), s1 + rng.uniform(-3, 3), rng.uniform(-0.5, 0.5)
            for track in (0.0, 0.62):
                ribbon(old, "rubber_marks", [(s, line_offset(s) + shift + track) for s in np.linspace(a, b, 24)], 0.17, 0.005, 1.0)
        for k in range(3):
            s = s0 - 7.0 + 1.5 * k
            if s > 2 and raced(s):
                decal(m, "chalk_chevron", s, line_offset(s), 1.5, 1.1, side * 0.45)
        if s0 > 16 and raced(s0 - 11):
            decal(m, "chalk_slow", s0 - 11, line_offset(s0 - 11), 2.2, 1.6)
    for s in np.arange(4, street.length - 3, 9.5):
        if raced(s) and not any(a - 13 < s < b for a, b, _ in corners()) and not any(j - 10 < s < j + 6 for j, _, _ in STREET_JUMPS) and abs(s - START) > 3 and not any(abs(s - gate) < 5 for gate in GATES):
            decal(m, next(arrows), s, line_offset(s), 0.9, 1.7)
    for s, _, _ in STREET_JUMPS:
        decal(m, "chalk_jump", s - 7.5, line_offset(s - 5), 2.2, 1.6)
    for path, s in ((detour, 2.0), (detour, 5.0), (detour, 28.5), (detour, detour.length - 2.0), (garden, 1.0), (garden, 3.6)):       # this way
        decal(m, next(arrows), s, 0, 0.9, 1.7, path=path)
    for k in range(4):
        decal(m, "chalk_checker", START, (k - 1.5) * ROAD / 2, ROAD / 2, 1.3)
    for s, offset, turn in ((144.2, -1.5, -0.35), (147.0, -2.1, -0.75)):                    # the short cut
        decal(m, "chalk_arrow_2", s, offset, 0.8, 1.4, turn)
    decal(m, "chalk_hopscotch", 26, -2.0, 0.9, 3.4)
    decal(m, "chalk_sun", 164, -1.9, 1.6, 1.6, 0.4)
    decal(m, "chalk_sun", 238, -2.0, 1.5, 1.5, 2.0)
    for name, s, offset, size, turn in (("chalk_winner", 41, -2.0, 1.4, 0.2), ("chalk_car", 54, -1.9, 1.7, -0.2), ("chalk_flower", 104, -2.0, 1.3, 0.3), ("chalk_rainbow", 122, -1.9, 1.7, -0.1), ("chalk_flower", 153, 2.1, 1.2, -0.4),
                                        ("chalk_car", 196, 1.9, 1.6, 0.3), ("chalk_rainbow", 256, 1.9, 1.8, 0.2), ("chalk_winner", 326, -1.9, 1.4, -0.2), ("chalk_flower", 351, -2.0, 1.3, 0.1), ("chalk_car", 366, 1.9, 1.6, 0.0)):
        decal(m, name, s, offset, size, size, turn)
    scene.spread("Foliage", cracks.cut(old))
    scene.spread("Foliage", cracks.cut(m))
