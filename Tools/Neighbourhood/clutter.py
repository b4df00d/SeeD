# What nobody placed: dirt in the gutters, water, oil, twigs, weeds, and what people leave at their door.
import math
import numpy as np
import cracks, paving, plants, props, town
from gltf import Mesh
from layout import BRIDGE, LANES, CURB, DECK, DETOUR, GARDEN_HALF, GARDEN_JUMPS, GUTTER, SANDBOX, POOL, ROAD, START, STREET_JUMPS, VERGE, WALK, detour, garden, garden_half, height, trail, line_offset, outside, road_height, street, surface
from road import ribbon, the_rail
from yards import drive_edges, front_paths
from world import frame, ground, kerb_is_whole, off_the_street, on_path, put, rng, scene, shared

works = lambda s: DETOUR[0][0] < s < DETOUR[-1][0]


def lay(mesh, x, z, yaw=None, scale=1.0, lift=0.0, size=0.15):
    """On the ground and leaning with it, never hit."""
    put(mesh, x, z, rng.uniform(0, 2 * math.pi) if yaw is None else yaw, scale, "Foliage", lift, flat=(size, size))


def gutters():
    """Sand along the kerb, leaves the wind pushed there, grit."""
    rail, m = the_rail(), Mesh("gutter_silt")
    c = rail.lowered
    level = lambda d: -0.012 * (1 - c) * (d - ROAD) / (GUTTER - 0.03 - ROAD) + 0.004
    for start in range(0, len(rail.along) - 1, rail.PIECE):
        rail.strip(m, "silt", slice(start, min(start + rail.PIECE + 1, len(rail.along))), [(d, level(d)) for d in (ROAD + 0.04, GUTTER - 0.03)], 2.0)
    scene.spread("Foliage", m)
    colors = (("leaf_red", "leaf_brown"), ("leaf_orange", "leaf_brown"), ("leaf_yellow", "leaf_orange"), ("leaf_brown", "leaf_orange"))
    drifts = [shared(plants.leaf_drift, "drift_%d" % k, colors[k % 4], 90 + k, (70, 45, 28)[k % 3]) for k in range(8)]
    grit = [shared(plants.grit, "grit_%d" % k, 120 + k) for k in range(4)]
    for side in (-1, 1):
        for s in np.arange(2, street.length - 2, 1.15):
            x, z, yaw = on_path(street, s + rng.uniform(-0.3, 0.3), side * (GUTTER - 0.17), 0 if side > 0 else math.pi)      # +X points to the kerb
            thick = 0.5 + 0.5 * math.sin(s * 0.21 + side) * math.cos(s * 0.083)
            if kerb_is_whole(s, side, 0.7) and rng.random() < 0.25 + 0.6 * thick:
                lay(drifts[int(rng.integers(8))], x, z, yaw, 1.0, -0.006, 0.12)
            if rng.random() < 0.45:
                lay(grit[int(rng.integers(4))], x, z, yaw + math.pi * rng.integers(2), 1.0, -0.006, 0.12)
    flat = [shared(plants.leaf_litter, "road_leaves_%d" % k, colors[k], 200 + k, 11, 0.9) for k in range(4)]
    for _ in range(330):                    # flattened by the cars, trodden on the sidewalk
        s, d = rng.uniform(3, street.length - 3), rng.choice([-1, 1]) * (rng.uniform(0.4, ROAD - 0.7) if rng.random() < 0.6 else rng.uniform(VERGE + 0.5, WALK - 0.5))
        if not any(-3 < s - j < 8 for j, _, _ in STREET_JUMPS) and not (d < 0 and works(s)):
            lay(flat[int(rng.integers(4))], *on_path(street, s, d), lift=-0.001, size=0.5)
    for s in np.arange(3, garden.length - 3, 1.7):
        if not 13 < s < 24 and not 49 < s < 55:
            lay(flat[int(rng.integers(4))], *on_path(garden, s, rng.uniform(-1, 1) * (float(garden_half(s)) - 0.8)), lift=0.022, size=0.5)
    for _ in range(170):                    # some of it was dragged onto the road, and onto the garden's lane
        s = rng.uniform(3, street.length - 3)
        x, z, yaw = on_path(street, s, rng.choice([-1, 1]) * rng.uniform(1.6, ROAD - 0.2))
        lay(grit[int(rng.integers(4))], x, z, None, 0.8, 0.003)


def blot(m, material, s, offset, along, across, seed, lift=0.004, fades=False):
    """A stain with an uneven outline, following the road. fades: its texture is a disc that thins out."""
    noise = np.random.default_rng(seed)
    a = np.linspace(0, 2 * math.pi, 40, endpoint=False)
    edge = 1 + sum(noise.uniform(-0.22, 0.22) / k ** 0.6 * np.cos(k * a + noise.uniform(0, 6.3)) for k in range(1, 9))
    rows, uv = [], []
    for r in np.linspace(1, 0.01, 7):
        S, O = s + np.sin(a) * edge * along * r, np.clip(offset + np.cos(a) * edge * across * r, 0.04 - GUTTER, GUTTER - 0.04)
        p = np.array([street.at(*so)[0] for so in zip(S, O)])
        rows.append(np.stack([p[:, 0], surface(*p.T) + lift, p[:, 1]], 1))
        uv.append(np.stack([0.5 + 0.5 * r * np.sin(a), 0.5 + 0.5 * r * np.cos(a)], 1) if fades else np.stack([S, -O], 1))
    rows, uv = np.array(rows)[::-1], np.array(uv)[::-1]       # facing up
    m.grid(material, np.concatenate([rows, rows[:, :1]], 1), np.concatenate([uv, uv[:, :1]], 1))


def stains():
    m = Mesh("stains")
    for side in (-1, 1):                    # what engines drip, all along both lanes
        for s in np.arange(2, street.length - 12, 11.0):
            ribbon(m, "oil_film", [(s + d, side * ROAD / 2 + 0.15 * math.sin((s + d) * 0.3)) for d in np.linspace(0, 11, 38)], 0.75, 0.0035, 1.5)
    for k, (s, o) in enumerate(((36.5, 3.1), (71, -3.05), (18, 2.95), (55.5, -3.0), (92.5, 3.0), (109, -3.0), (147, 3.05), (203, -3.0), (257, 3.0), (328, -3.05), (357, 3.0))):     # sprinklers, washed cars
        blot(m, "damp", s, o, 2.2 + 0.5 * (k % 3), 0.85, 300 + k, fades=True)
        if s < 112:                         # only where the road is flat
            blot(m, "water_puddle", s + 0.2, math.copysign(3.22, o), 0.85 + 0.2 * (k % 2), 0.17, 330 + k, 0.0065)
    for k, (s, o) in enumerate(((13.6, -2.2), (238.8, -2.2), (211.7, -2.3), (356.5, -2.2), (50, 1.4), (124, -1.6), (182, 1.5), (268, -1.3))):         # under the parked cars, at the stops
        blot(m, "oil", s, o, 0.30 + 0.08 * (k % 3), 0.24, 360 + k)
        blot(m, "oil", s + 0.55, o + 0.18, 0.10, 0.09, 380 + k)
    for s, o, color, turn in ((272, 1.7, "mark_blue", 0.2), (274.5, -1.2, "mark_orange", -0.4), (277, 0.6, "mark_orange", 0.1), (322, 1.4, "mark_blue", 0.3), (325, -1.5, "mark_orange", 0.0), (116, 2.2, "mark_blue", 0.5), (166, 1.9, "mark_orange", -0.2)):
        line = lambda a, b: [(s + (a[0] + (b[0] - a[0]) * f) * math.cos(turn) - (a[1] + (b[1] - a[1]) * f) * math.sin(turn), o + (a[0] + (b[0] - a[0]) * f) * math.sin(turn) + (a[1] + (b[1] - a[1]) * f) * math.cos(turn)) for f in np.linspace(0, 1, 6)]
        for a, b in (((-0.7, 0), (0.7, 0)), ((0.7, 0), (0.45, 0.16)), ((0.7, 0), (0.45, -0.16))):       # the surveyor's arrows
            ribbon(m, color, line(a, b), 0.05, 0.0055)
    scene.spread("Foliage", cracks.cut(m))
    valve = props.valve_cover("valve_cover")
    for s, o in ((22, 1.7), (49, -1.2), (96, 2.4), (118, -0.7), (140, 1.9), (168, -2.3), (207, 1.1), (244, 0.9), (271, -2.0), (331, 2.2), (344, -1.1), (365, 1.4)):
        lay(valve, *on_path(street, s, o), lift=0.001, size=0.09)


def weeds(trees):
    """Long grass where the mower does not reach, flowers and clover where nobody sows."""
    tufts = [shared(plants.tuft, "tuft_%d" % k, 140 + k) for k in range(5)]
    tuft = lambda x, z, scale=1.0: lay(tufts[int(rng.integers(5))], x, z, None, scale * rng.uniform(0.7, 1.15), 0.0, 0.08)
    clover = [shared(plants.clover, "clover_%d" % k, 150 + k) for k in range(3)]
    dandelion = [shared(plants.dandelion, "dandelion_%d" % k, 160 + k) for k in range(4)]
    twig = [shared(plants.twig, "twig_%d" % k, 170 + k) for k in range(5)]
    mushrooms = [shared(plants.mushrooms, "mushrooms_%d" % k, 180 + k) for k in range(2)]
    for x, z, name in trees:
        distance = float(street.nearest(x, z)[0])
        if distance > 20 or not any(kind in name for kind in ("oak", "maple", "locust")):
            continue
        for k in range(4 if distance < WALK else 9):
            a = k * 2.4 + x
            tuft(x + 0.30 * math.cos(a), z + 0.30 * math.sin(a), 1.1)
        for _ in range(5):
            a, r = rng.uniform(0, 6.28), rng.uniform(0.5, 2.6)
            lay(twig[int(rng.integers(5))], x + r * math.cos(a), z + r * math.sin(a), lift=0.004)
        if distance > WALK + 1 and rng.random() < 0.6:
            lay(mushrooms[int(rng.integers(2))], x + rng.uniform(0.5, 0.9), z + rng.uniform(-0.6, 0.6))
    for side in (-1, 1):                    # in the joints of the kerb and of the sidewalk
        for s in np.arange(1, street.length - 1, 0.9):
            for d, share, scale in ((GUTTER - 0.005, 0.13, 0.42), (VERGE + 0.01, 0.55, 0.62), (WALK + 0.03, 0.60, 0.75), (CURB + 0.04, 0.45, 0.6)):
                if rng.random() < share and kerb_is_whole(s, side, 0.5) and not (side < 0 and works(s)):
                    x, z, _ = on_path(street, s + rng.uniform(-0.4, 0.4), side * d)
                    if ground.lane[int((z + 84) / ground.STEP), int((x + 88) / ground.STEP)] > 0.4:
                        tuft(x, z, scale)
    seeds = np.array(cracks.earthy)
    small, young = Mesh("crack_weeds"), [plants.tuft("young_%d" % k, 145 + k, 12, 0.03) for k in range(4)]
    for x, y, z in seeds[rng.permutation(len(seeds))[:1000]]:
        if ground.lane[int((z + 84) / ground.STEP), int((x + 88) / ground.STEP)] > 0.3 and abs(float(street.nearest(x, z)[1]) - START) > 2:
            small.stamp(young[int(rng.integers(4))], x, y, z, rng.uniform(0, 6.28), rng.uniform(0.18, 0.5))
    scene.spread("Foliage", small)
    for path, half in LANES:     # beside the lanes
        for side in (-1, 1):
            for s in np.arange(1, path.length - 1, 0.55):
                x, z, _ = on_path(path, s, side * (float(half(s)) + rng.uniform(0.32, 0.65)))
                if float(street.nearest(x, z)[0]) > WALK + 0.2 and rng.random() < 0.6:
                    tuft(x, z, 0.8)
    count = 0
    while count < 620:
        x, z = rng.uniform(-60, 70), rng.uniform(-62, 60)
        j, i = int((z + 84) / ground.STEP), int((x + 88) / ground.STEP)
        if ground.distance[j, i] > 14 and ground.lane[j, i] > 9 or not ground.free(x, z, 0.35):
            continue
        meadow = math.sin(x * 0.45 + 2) * math.cos(z * 0.38) + 0.4 * math.sin(x * 1.3 - z)
        if meadow > rng.uniform(-0.2, 1.1):
            lay(clover[int(rng.integers(3))], x, z, None, rng.uniform(0.8, 1.2), 0.0, 0.3)
        elif rng.random() < 0.45:
            lay(dandelion[int(rng.integers(4))], x, z)
        else:
            tuft(x, z, 0.9)
        count += 1


def fringe_along(points, inward, paved=()):
    """Grass hanging over an edge that goes through points; inward: the side it leans to, 1 for the left of the way. paved: rectangles where none grows."""
    kinds = [shared(plants.fringe, "fringe_long_%d" % k) for k in range(4)]
    points = points[::2]
    for p, q in zip(points, points[1:]):
        d = (q - p) / np.hypot(*(q - p))
        lean = np.array([d[1], -d[0]]) * inward
        x, z = (p + q) / 2
        if float(street.nearest(x, z)[0]) > WALK + 0.15 and float(surface(x, z) - height(x, z)) < 0.05 and all(float(outside(way, x, z)) > 0.15 for way in paved):
            put(kinds[int(rng.integers(4))], x, z, math.atan2(lean[0], lean[1]), (float(np.hypot(*(q - p))) / 0.92, rng.uniform(0.7, 1.2), rng.uniform(0.6, 1.3)), "Foliage", lift=0.008, flat=(0.2, 0.05))


def junctions():
    """Grass creeps over the driveways and the front paths, earth and stones spread where the lanes meet the sidewalk."""
    m = Mesh("spills")
    for edges, step, out in ((drive_edges, 0.46, 0.0), (front_paths, 0.62, 0.09)):
        for x, z, yaw, u0, u1, v0, v1 in edges:
            right, ahead = frame(yaw)
            for u, inward in ((u0 - out, -1), (u1 + out, 1)):
                line = [np.array([x, z]) + right * u + ahead * v for v in np.linspace(v0 + 0.3, v1, int((v1 - v0) / step))]
                fringe_along(line, inward)
                fine = np.linspace(line[0], line[-1], max(6, int(np.hypot(*(line[-1] - line[0])) / 0.07)))
                paving.lip(m, "crack_dirt", fine, -inward, rng, 0.10, 0.02)
    for along in (-0.75, 0.45):                 # feet under the swings, and at the end of the slide
        x, z, yaw = on_path(garden, 27.5, 4.0, math.pi / 2)
        right, ahead = frame(yaw)
        earth(m, x + right[0] * along + ahead[0] * 0.1, z + right[1] * along + ahead[1] * 0.1, 0.52, along * 7)
    right, ahead = frame(-2.0)
    earth(m, -15.5 - ahead[0] * 1.05, 9.5 - ahead[1] * 1.05, 0.55, 1.0)
    for path, half in LANES:
        for s, way in zip(off_the_street(path, 0.0), (-1, 1)):
            for k, o in enumerate((-0.9, 0.1, 1.0)):
                earth(m, *path.at(s + way * 0.25, o)[0], 0.75 + 0.15 * (k % 2), rng.uniform(0, 6))
            for _ in range(420):            # carried out by the wheels
                far = min(rng.exponential(0.38), 1.25)
                x, z = path.at(s + way * far, rng.uniform(-1, 1) * (float(half(s)) + 0.1 * far))[0]
                if not 0 < s + way * far < path.length:
                    x, z = np.array([x, z]) + path.at(s)[1] * way * (far - abs(np.clip(s + way * far, 0, path.length) - s))
                if VERGE < float(street.nearest(x, z)[0]):
                    plants.pebble(m, "pebbles", np.array([x, float(surface(x, z)), z]), 0.003 + 0.009 * rng.random() ** 3, rng)
    scene.spread("Foliage", m)


def earth(m, x, z, radius, turn, lift=0.004, material="earth"):
    """A patch of dirt, thin at its edge."""
    rows, uv, a = [], [], np.linspace(0, 2 * math.pi, 29)
    for f in np.linspace(1, 0.05, 7):
        px, pz = x + radius * f * np.cos(-a), z + radius * f * np.sin(-a)
        rows.append(np.stack([px, surface(px, pz) + lift, pz], 1))
        uv.append(np.stack([0.5 + 0.5 * f * np.cos(a + turn), 0.5 + 0.5 * f * np.sin(a + turn)], 1))
    m.grid(material, rows, uv)


def lanes():
    """What the cars drive on in the garden: loose stones, ruts, grass that comes back from the sides."""
    stones = [shared(plants.gravel_patch, "gravel_patch_%d" % k, 400 + k, 0.5, (140, 100, 65)[k % 3]) for k in range(6)]
    jump = lambda s, o: any((-4.6 if j == SANDBOX else -1.7) < s - j < 2.2 and abs(o) < 1.75 for j, _, _ in GARDEN_JUMPS)
    spill, ruts, pool = Mesh("lane_edges"), Mesh("ruts"), float(detour.nearest(*(np.array(v) for v in street.at(POOL, -8.8)[0]))[1])
    boards = (pool + DECK[0] - 0.3, pool + DECK[2] + 0.3)
    bare = {garden: jump, detour: lambda s, o: boards[0] < s < boards[1], trail: lambda s, o: abs(s - BRIDGE) < 2.0}
    for (path, half), lift, share in zip(LANES, (0.021, 0.029, 0.021), (0.95, 0.75, 0.7)):
        first, last = off_the_street(path, 0.0, 0.3)
        for s in np.arange(first, last, 0.5):
            wide = float(half(s)) - 0.22
            for o in np.arange(-wide, wide + 0.01, 0.5):
                x, z = path.at(s, o)[0]
                if not bare[path](s, o) and rng.random() < share:
                    put(stones[int(rng.integers(6))], x, z, rng.integers(4) * math.pi / 2 + rng.uniform(-0.2, 0.2), 1.0, "Foliage", lift, flat=(0.25, 0.25))
        for side in (-1, 1):
            line = np.array([path.at(s, side * (float(half(s)) + 0.01))[0] for s in np.arange(first + 0.2, last - 0.2, 0.46)])
            fringe_along(line, -side, drive_edges + front_paths)
            fine = np.array([path.at(s, side * (float(half(s)) - 0.05))[0] for s in np.arange(first + 0.4, last - 0.4, 0.08)])
            clear = np.array([all(float(outside(way, *p)) > 0.1 for way in drive_edges + front_paths) for p in fine])
            cuts = np.flatnonzero(np.diff(np.concatenate([[0], clear, [0]])))
            for a, b in zip(cuts[::2], cuts[1::2]):
                if b - a > 5:
                    paving.lip(spill, "gravel", fine[a:b], side, rng, 0.34, 0.006, surface, 0.012)
    around = lambda s: 2.35 * math.exp(-((s - SANDBOX + 0.8) / 3.4) ** 4)
    first, last = off_the_street(garden, 0.0, 0.5)
    begin, end = off_the_street(detour, 0.0, 0.4)
    for a, b in ((begin, boards[0]), (boards[1], end)):     # up to the deck, and after it
        for shift in (-0.42, -0.10, 0.27, 0.55):
            for track in (-0.13, 0.13):
                ribbon(ruts, "rut", [(s, shift + 0.10 * math.sin(s * 0.8 + 9 * shift) + track) for s in np.linspace(a, b, int((b - a) / 0.2))], 0.075, 0.034, 0.9, detour)
    for k in range(6):                      # one car after the other, both wheels
        a, b = sorted(rng.uniform(first, last, 2))
        a, b, side, shift = max(first, a - 6), min(last, b + 6), rng.choice([-1, 1]), rng.uniform(-0.45, 0.45)
        S = np.linspace(a, b, int((b - a) / 0.2))
        for track in (-0.13, 0.13):
            ribbon(ruts, "rut", [(s, side * around(s) + shift * (1 - 0.6 * around(s) / 2.35) + 0.16 * math.sin(s * 0.55 + k) + track) for s in S], 0.075, 0.0265, 0.9, garden)
    scene.spread("Foliage", ruts)


def animals():
    """Starlings on the wires, robins and squirrels on the lawns."""
    starling, robin, squirrel = shared(props.bird, "starling", "feather", "feather"), shared(props.bird, "robin", "feather_brown", "robin"), shared(props.squirrel, "squirrel")
    for k, (p, q) in enumerate(town.spans):
        if k % 4 in (0, 1, 3):
            middle, yaw = rng.uniform(0.25, 0.75), math.atan2(q[0] - p[0], q[2] - p[2]) + math.pi / 2
            for f in np.unique(np.round(middle + rng.normal(0, 0.035, int(rng.integers(3, 11))), 3)):
                x, y, z = p + (q - p) * f - [0, 0.75 * (1 - (2 * f - 1) ** 2), 0]
                scene.add("Foliage", starling, x, y + 0.012, z, yaw + rng.uniform(-0.3, 0.3) + math.pi * (rng.random() < 0.25), rng.uniform(0.9, 1.1))
    count = 0
    while count < 34:
        s, d = rng.uniform(4, street.length - 4), rng.choice([-1, 1]) * rng.uniform(WALK + 0.6, WALK + 5)
        x, z, _ = on_path(street, s, d)
        if ground.free(x, z, 0.3):
            lay(robin if count % 3 else squirrel, x, z, lift=0.012, size=0.1)
            count += 1


mirrored = {}


def driveways():
    """What the wind pushed against the garage doors, what the cars dripped in front of them."""
    drifts, m = [shared(plants.leaf_drift, "drift_%d" % k) for k in range(8)], Mesh("drive_stains")
    for x, z, yaw, u0, u1, v0, v1 in drive_edges:
        right, ahead = frame(yaw)
        for u in np.arange(u0 + 0.6, u1 - 0.4, 0.85):
            if rng.random() < 0.8:
                px, pz = np.array([x, z]) + right * u + ahead * (v0 + 0.11)
                lay(drifts[int(rng.integers(8))], px, pz, yaw + math.pi / 2, (0.8, rng.uniform(0.7, 1.3), rng.uniform(0.6, 1.0)), 0.016, 0.12)
        for _ in range(3):
            px, pz = np.array([x, z]) + right * rng.uniform(u0 + 0.8, u1 - 0.8) + ahead * (v0 + rng.uniform(1.6, 3.4))
            earth(m, px, pz, rng.uniform(0.18, 0.5), rng.uniform(0, 6), 0.0235, "drip")
    scene.spread("Foliage", cracks.cut(m))


def doorsteps(plots, world_of):
    """The paper, the hose, pumpkins, a wreath on the door, leaves on the roof."""
    paper, hose = shared(props.newspaper, "newspaper"), shared(props.garden_hose, "garden_hose")
    wreath, chair, ladder, barrow, rake = shared(plants.wreath, "wreath", 210), shared(props.adirondack_chair, "adirondack_chair"), shared(props.leaning_ladder, "leaning_ladder"), shared(props.wheelbarrow, "wheelbarrow"), shared(props.leaf_rake, "leaf_rake")
    pumpkin, box = shared(plants.vegetable, "pumpkin", 7, "pumpkin"), shared(props.utility_box, "utility_box")
    for k, plot in enumerate(plots):
        at, door, step, centre, front = world_of(plot)
        lay(paper, *at(centre + rng.uniform(-1.6, 1.6), min(front + rng.uniform(3.6, 4.4), plot.setback - WALK - 0.4)), lift=0.022, size=0.1)
        kind = plot.look[0]
        x, z = at(0, 0)
        roof = shared(plants.roof_leaves, "roof_leaves_" + kind, kind, 220)
        if plot.mirror and "roof_leaves_mirrored_" + kind not in mirrored:
            mirrored["roof_leaves_mirrored_" + kind] = plants.roof_leaves("roof_leaves_mirrored_" + kind, kind, 221).mirror_x()
        put(mirrored["roof_leaves_mirrored_" + kind] if plot.mirror else roof, x, z, plot.yaw, group="Foliage")
        put(wreath, *at(door, -0.005), plot.yaw, group="Foliage", lift=0.30 + 1.42)
        for u, turn in ((-1.0, 0.35), (-1.95, 0.1))[:1 + (k + 1) % 2]:
            x, z = at(door + u * (1 if centre > 0 else -1) * 1.45, step + 0.25)
            if ground.free(x, z, 0.1) and kind != "midcentury":
                put(chair, x, z, plot.yaw + turn, clear=0.45, flat=(0.3, 0.35))
        if k % 5 == 2:                      # somebody is clearing the gutters
            put(ladder, *at(-4.5 if centre > 0 else 4.5, {"ranch": 0.62, "colonial": 0.55, "midcentury": 1.18}[kind]), plot.yaw, group="Foliage")
        x, z = at(-3.2 if centre > 0 else 3.2, plot.setback - WALK - 2.6)
        if k % 2 == 0 and ground.free(x, z, 1.0):       # and somebody raked the lawn
            lay(shared(plants.leaf_pile, "leaf_pile_%s" % "ab"[k // 2 % 2], 1 + k // 2 % 2), x, z)
            ground.take(x, z, 1.0)
            put(barrow, *at((-3.2 if centre > 0 else 3.2) + 1.5, plot.setback - WALK - 2.2), k, group="Foliage", flat=(0.25, 0.5))
            lay(rake, *at((-3.2 if centre > 0 else 3.2) - 1.1, plot.setback - WALK - 2.7), lift=0.035)
        for u, scale in ((0.85, 1.1), (1.14, 0.75))[:1 + k % 2]:
            put(pumpkin, *at(door + u, step + 0.45), k + u, scale, "Foliage", flat=(0.1, 0.1))
        x, z = at(-6.6 if centre > 0 else 7.0, 0.75)
        if np.ptp(height(x + np.array([-0.4, 0.4, 0, 0]), z + np.array([0, 0, -0.4, 0.4]))) < 0.12:
            lay(hose, x, z, size=0.2)
        if k % 4 == 1 and not (plot.side < 0 and works(plot.s)):
            x, z = at(-8.5 if centre > 0 else 9.5, plot.setback - WALK - 0.75)
            if ground.free(x, z, 0.4):
                put(box, x, z, plot.yaw, clear=0.7)
