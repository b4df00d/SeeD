# The houses and what is around them: lawns, driveways, the raced garden, the hills beyond.
import math
import numpy as np
import houses, paving, plants, props, roots, scans, vehicles
from gltf import Mesh, UP, vec
from layout import CURB, DECK, DETOUR, GARDEN_HALF, LAWNS, LEAP, POND, SANDBOX, TRAMPOLINE, VERGE, WALK, WALL, WAY_OUT, Stairs, Terrace, detour, detour_half, dug, garden, garden_half, grades, height, hill, off_the_lanes, on_the_lawn, outside, pads, pool_terraces, smooth, stairs, street, swell, terraces, walkway, walkway_half, way_home, way_home_half
from world import EDGE_X, EDGE_Z, add, bare, frame, ground, lane, lawn_height, lowered, off_the_street, on_path, paved, put, rng, scene, shared, slab

SETBACK = 13.0                              # from the centre of the street to the front of a house
LOOKS = [("ranch", "paint_butter", "paint_white", "roof_brown", "paint_forest"), ("colonial", "paint_white", "paint_white", "roof_slate", "paint_navy"),
         ("midcentury", "paint_sky", "paint_white", "roof_grey", "paint_teal"), ("ranch", "paint_sage", "paint_cream", "roof_tan", "paint_clay"),
         ("colonial", "paint_cream", "paint_white", "roof_brown", "paint_forest"), ("midcentury", "paint_tan", "paint_cream", "roof_brown", "paint_clay"),
         ("ranch", "paint_grey", "paint_white", "roof_slate", "plastic_red"), ("colonial", "paint_clay", "paint_cream", "roof_slate", "paint_charcoal")]
LITTER = {"oak": ("leaf_orange", "leaf_yellow"), "maple": ("leaf_red", "leaf_orange"), "honey_locust": ("leaf_yellow", "leaf_orange")}
CARS = [("sedan", vehicles.sedan, "car_blue"), ("wagon", vehicles.wagon, "car_cream"), ("pickup", vehicles.pickup, "car_red"), ("sedan2", vehicles.sedan, "car_silver"), ("wagon2", vehicles.wagon, "car_green")]
WHEELS = {"sedan": (0.79, 1.40), "sedan2": (0.79, 1.40), "wagon": (0.79, 1.40), "wagon2": (0.79, 1.40), "pickup": (0.79, 1.60)}    # half the track, half the wheelbase
KINDS = {"oak": ("leaves_green", 3, 10.0), "maple": ("leaves_red", 5, 8.0, 1.0, 2600, 0.55, 0.19, "bark_smooth"), "honey_locust": ("leaves_yellow", 8, 9.0)}
TREES = [(-46.5, -9.0, "oak"), (-19.0, -5.8, "maple"), (-35.5, 7.0, "honey_locust"), (-26.0, 19.0, "oak"), (-8.5, -14.0, "maple"), (-47.5, 10.0, "maple"), (-9.5, 14.5, "honey_locust"),
         (9.5, -46.5, "oak"), (27.0, -35.8, "maple"), (-32.5, -37.5, "maple"), (-39.0, -29.0, "honey_locust")]
GARDEN_BEDS, PATIO, PICNIC = (-41.0, 2.2), (-16.5, -31.0), (31.0, 4.9)
SWING = (-17.2, 2.7, 1.4)                    # the playground, inside the loop of the lap
SLIDE = (-21.2, 1.9, 0.6)
BENCH = (27.4, 2.3, 2.44)                   # x, z, yaw: in the park, towards the pond
LAUNDRY = WAY_OUT + 3.2                     # metres along the garden's lane
SEESAW = (-18.0, 6.6, 1.45)
BANKS = [(-3.9, -37.3, 0.42), (-8.8, -29.9, math.pi / 2), (-8.8, -22.4, math.pi / 2)]        # flowers between the lap and the short way: x, z, yaw
TERRACES = [(*GARDEN_BEDS, 0.0, 5.1, 2.1, 1.6), (*SWING, 1.7, 1.5, 2.0), (*SLIDE, 0.8, 1.7, 1.5),     # x, z, yaw, half sizes, reach
            (-30.0, -14.0, 0.9, 0.8, 0.9, 1.2), (*PICNIC, 0.4, 1.4, 1.2, 1.5), (*POND[:2], 0.0, 4.6, 2.5, 2.5), (*BENCH, 1.5, 0.6, 0.9), (*SEESAW, 0.5, 1.7, 0.6), (-34.0, -1.0, 2.0, 0.6, 0.6, 0.8), (-33.5, 2.6, 1.0, 0.6, 0.6, 0.8)]
WORN = [PICNIC, (BENCH[0] + 0.55 * math.sin(BENCH[2]), BENCH[1] + 0.55 * math.cos(BENCH[2])), *((SEESAW[0] + s * 1.5 * math.sin(SEESAW[2] + t), SEESAW[1] + s * 1.5 * math.cos(SEESAW[2] + t)) for s in (-1, 1) for t in (0, math.pi / 2))]      # by feet
walls_at = []                               # (x, z) along the retaining walls
drives, mailboxes = Mesh("driveways"), []   # (metres along the street, side)
mouths, hoops = [], []                      # (metres along the street, side) of the driveways, (x, z, yaw) of the basketball hoops
front_paths, drive_edges = [], []           # (x, z, yaw, x0, x1, z0, z1), in the frame of a house


class Plot:
    """A house to be: where it stands is decided before the ground is shaped around it."""

    def __init__(self, look, s, side, setback=SETBACK, mirror=False, car=None):
        p, t = street.at(s, side * setback)
        self.look, self.s, self.side, self.setback, self.mirror, self.car = look, s, side, setback, mirror, car
        self.x, self.z, self.yaw = p[0], p[1], math.atan2(-side * t[1], side * t[0])       # it looks at the street
        self.area = ground.rectangle(self.x, self.z, self.yaw, -9.8, 10.8, -9.5, 1.9)

    def fits(self, reserved, room):
        return not ((ground.taken | reserved) & self.area).any() and ground.distance[self.area].min() > room and abs(self.x) < EDGE_X - 14 and abs(self.z) < EDGE_Z - 12


def lot_level(plot):
    """Between the ground under the house and the street, so that the driveway stays gentle."""
    right, ahead = frame(plot.yaw)
    at = lambda u, v: float(hill(plot.x + u * right[0] + v * ahead[0], plot.z + u * right[1] + v * ahead[1]))
    ground_there, ends = np.mean([at(u, v) for u in (-8, 0, 8) for v in (-9, -3, 2)]), []
    for u0, u1, v0, v1 in ways(plot):
        ends.append((v1 - v0, at((u0 + u1) / 2, v1)))
    kerb = sum(y / run for run, y in ends) / sum(1 / run for run, _ in ends)        # the same slope for both
    drop = 0.08 * min(run for run, _ in ends)
    return float(np.clip(ground_there, kerb - drop, kerb + drop))


def terrace(x, z, yaw, x0, x1, z0, z1, reach):
    terraces.append((x, z, yaw, x0, x1, z0, z1, float(height(x, z) + dug(x, z)), reach))


def ways(plot):
    """Its driveway and its front path: from, to across; from, to towards the street."""
    kind, side = plot.look[0], -1 if plot.mirror else 1
    centre, (door, step), end = side * houses.TYPES[kind][1], houses.DOOR[kind], plot.setback - WALK
    return (centre - 2.6, centre + 2.6, houses.GARAGE_FRONT[kind], end), (side * door - 0.6, side * door + 0.6, step, end)


def plan():
    """The houses inside the lap by hand, then as many as fit all around."""
    slopes, plots, reserved = [], [], np.zeros(ground.taken.shape, bool)

    def keep(plot):
        plots.append(plot)
        reserved[plot.area] = True
        pads.append((plot.x, plot.z, plot.yaw, -8.8, 10.2, -9.0, 3.2 if plot.setback == SETBACK else 2.2, lot_level(plot)))
    for plot in (Plot(LOOKS[2], 30, 1, mirror=True, car=2), Plot(LOOKS[1], 53, 1, car=0), Plot(LOOKS[3], 82.5, 1, 9.8),
                 Plot(LOOKS[4], 224, 1, 9.8), Plot(LOOKS[6], 349, 1, car=4)):
        if not plot.fits(reserved, WALK + 0.7):
            print("the house at %.0f m does not fit" % plot.s)
        keep(plot)
    s, count = 4.0, 0
    while s < street.length - 4:
        plot = Plot(LOOKS[(count * 3 + 4) % len(LOOKS)], s, -1, SETBACK, count % 2 == 1, None if count % 3 == 1 else count)
        if plot.fits(reserved, 10.0):
            keep(plot)
            count += 1
            s += 14
        s += 0.5
    print("%d houses" % len(plots))
    x, z, yaw = on_path(garden, SANDBOX)
    terrace(x, z, yaw, -4.0, 4.0, -4.4, 3.4, 4.0)
    for x, z, yaw, w, l, reach in TERRACES:
        terrace(x, z, yaw, -w, w, -l, l, reach)
    pool = Terrace(*on_path(garden, WALL))
    pool_terraces.append(pool)
    stairs.append(Stairs())
    paved.append((pool.x, pool.z, pool.yaw, -DECK[3] - 0.9, DECK[3] + 0.9, -0.35, DECK[2] - 0.1))
    for plot in plots:
        for way in ways(plot):
            corners = [(plot.x + r * u + a * v, plot.z + r2 * u + a2 * v) for (r, r2), (a, a2) in [frame(plot.yaw)] for u, v in ((np.mean(way[:2]), way[2]), (way[0], way[3]), (way[1], way[3]))]
            slopes.append((plot.x, plot.z, plot.yaw, *way, *(float(height(*p)) for p in corners)))
    grades.extend(slopes)
    return plots


def park(car, x, z, yaw, lift=0.0):
    """On its four wheels, whatever the slope."""
    name, function, paint = CARS[car % len(CARS)]
    put(shared(function, name, paint), x, z, yaw, lift=lift, flat=WHEELS[name])


def around(plot):
    """For clutter.doorsteps: the plot's frame, its door and its garage."""
    kind, side = plot.look[0], -1 if plot.mirror else 1
    right, ahead = frame(plot.yaw)
    door, step = houses.DOOR[kind]
    return (lambda u, v: (plot.x + right[0] * u + ahead[0] * v, plot.z + right[1] * u + ahead[1] * v)), side * door, step, side * houses.TYPES[kind][1], houses.GARAGE_FRONT[kind]


def build(plot):
    kind = plot.look[0]
    model = houses.build(kind, "house_%d_%s" % (len(scene.meshes), kind), *plot.look[1:])
    side = -1 if plot.mirror else 1
    if plot.mirror:
        model.m.mirror_x()
    x, z, yaw = plot.x, plot.z, plot.yaw
    right, ahead = frame(yaw)
    world = lambda lx, lz: (x + right[0] * lx + ahead[0] * lz, z + right[1] * lx + ahead[1] * lz)
    put(model.m, x, z, yaw)
    for x0, x1, z0, z1 in model.footprint:
        ground.taken |= ground.rectangle(x, z, yaw, *sorted((side * x0, side * x1)), z0 - 0.15, z1 + 0.15)

    centre, front, reach = side * houses.TYPES[kind][1], houses.GARAGE_FRONT[kind], plot.setback - WALK + 0.3
    slab(drives, "concrete", x, z, yaw, centre - 2.6, centre + 2.6, front, reach)
    paved.append((x, z, yaw, centre - 2.6, centre + 2.6, front, reach))
    def on_drive(u, v):
        px, pz = world(u, v)
        return np.stack([px, lawn_height(px, pz, 0.02), pz], -1)
    paving.open_drive(on_drive, centre - 2.6, centre + 2.6, front, reach - 0.35, 950 + len(lowered))
    ground.taken |= ground.rectangle(x, z, yaw, centre - 2.7, centre + 2.7, front - 0.2, reach + 0.3)
    along = float(street.nearest(*map(np.array, world(centre, plot.setback - 5)))[1])
    gutter = street.at(along, plot.side * 3.5)[0]
    lowered.append((*gutter, 2.6))
    mouths.append((along, plot.side))
    door, step = houses.DOOR[kind]
    slab(drives, "pavers", x, z, yaw, side * door - 0.6, side * door + 0.6, step, reach)
    front_paths.append((x, z, yaw, side * door - 0.6, side * door + 0.6, step, reach - 0.3))
    drive_edges.append((x, z, yaw, centre - 2.6, centre + 2.6, front, reach - 0.3))
    ground.taken |= ground.rectangle(x, z, yaw, side * door - 1.4, side * door + 1.4, 0, step + 0.1)
    ground.taken |= ground.rectangle(x, z, yaw, side * door - 0.7, side * door + 0.7, 0, reach + 0.3)

    planted = []
    for k, lx in enumerate(np.arange(-7.8, 8.8, 0.95)):     # planting along the front
        px, pz = world(lx, 0.62 if kind != "ranch" or side * lx < 2.4 else 2.2)
        if ground.free(px, pz, 0.40):
            which = (k * 5 + len(lowered)) % 4
            plant = [shared(plants.shrub, "boxwood", "leaves_small", 1), shared(plants.shrub, "bush", "leaves_green", 2, (0.45, 0.42, 0.45), 300),
                     shared(plants.flowers, "daisies", 3, "plastic_white"), shared(plants.flowers, "geraniums", 4, "plastic_red", 26)][which]
            put(plant, px, pz, k * 1.3, rng.uniform(0.8, 1.05), "Foliage", clear=0.38)
            planted.append((lx, 0.62 if kind != "ranch" or side * lx < 2.4 else 2.2))
    border(world, planted, yaw)
    if not (plot.side < 0 and DETOUR[0][0] - 4 < along < DETOUR[-1][0] + 1):
        mailboxes.append((float(street.nearest(*map(np.array, world(centre + side * 3.0, plot.setback - 4.9)))[1]), plot.side))
    if plot.car is not None:
        park(plot.car, *world(centre + side * 0.3, front + 2.7), yaw + (math.pi if plot.car % 2 else 0), 0.02)
    if kind != "midcentury" and len(lowered) % 2:
        px, pz = world(centre + side * 3.4, front + 0.6)
        put(shared(props.basketball_hoop, "hoop"), px, pz, yaw, clear=0.8, lift=-0.02)
        hoops.append((px, pz, yaw))
    for k, color in enumerate(("plastic_grey", "plastic_blue")):
        px, pz = world(centre - side * 3.2 if kind == "colonial" else centre + side * 3.35, front - 1.2 - k * 0.75)
        if ground.free(px, pz, 0.3):
            put(shared(props.trash_bin, "bin_" + color, color), px, pz, yaw, clear=0.4, flat=(0.25, 0.3))


def border(world, planted, yaw):
    """A mound of mulch under what grows along the front, held by stones, with something low at its edge."""
    cuts = [0] + [k for k in range(1, len(planted)) if planted[k][0] - planted[k - 1][0] > 1.0 or planted[k][1] != planted[k - 1][1]] + [len(planted)]
    for a, b in zip(cuts, cuts[1:]):
        if a == b:
            continue
        m, v = Mesh("border_%d" % len(scene.meshes)), planted[a][1]
        u = np.linspace(planted[a][0] - 0.50, planted[b - 1][0] + 0.50, max(8, int((planted[b - 1][0] - planted[a][0] + 1) / 0.12)))
        front = v + 0.58 + 0.10 * np.sin(u * 1.7 + yaw) + 0.05 * np.sin(u * 4.1)
        round_off = 0.55 * np.clip(1 - np.minimum(u - u[0], u[-1] - u) / 0.45, 0, 1) ** 2
        front, back = front - round_off, np.full(len(u), v - 0.52)
        rows, uv = [], []
        for f in np.linspace(0, 1, 9):
            x, z = world(u, front + (back - front) * f)
            up = 0.065 * min(1, 6 * f) ** 0.6 * np.clip(np.minimum(u - u[0], u[-1] - u) / 0.12, 0, 1) - 0.012 + 0.010 * np.sin(13 * u + 40 * f) * (0 < f < 1)
            rows.append(np.stack([x, height(x, z) + up, z], 1))
            uv.append(np.stack([u, front + (back - front) * f], 1))
        if np.cross(rows[0][1] - rows[0][0], rows[1][0] - rows[0][0])[1] < 0:
            rows, uv = rows[::-1], uv[::-1]
        m.grid("mulch", rows, uv)
        edging = np.stack([u, front + 0.03], 1)
        run = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(edging, axis=0).T))])
        for t in np.arange(0.09, run[-1], 0.185):
            x, z = world(np.interp(t, run, edging[:, 0]), np.interp(t, run, edging[:, 1]))
            k = int(rng.integers(4))
            m.stamp(shared(props.rock, "edging_%d" % k, 20 + k), x, float(height(x, z)) - 0.012, z, rng.uniform(0, 6.28), (0.10, 0.08, 0.09) * rng.uniform(0.85, 1.15, 3))
        low = [shared(plants.flowers, "marigolds", 31, "plastic_orange", 14, 0.13, 0.13, 0.030), shared(plants.flowers, "alyssum", 32, "plastic_white", 26, 0.09, 0.15, 0.017), shared(plants.flowers, "pansies", 33, "plastic_violet", 12, 0.11, 0.12, 0.034)]
        for t in np.arange(0.25, run[-1] - 0.1, 0.42):
            x, z = world(np.interp(t, run, edging[:, 0]), np.interp(t, run, edging[:, 1]) - 0.17)
            if rng.random() < 0.75:
                m.stamp(low[int(t / 1.3) % 3], x, float(height(x, z)) + 0.02, z, rng.uniform(0, 6.28), rng.uniform(0.8, 1.15))
        scene.spread("Foliage", m, 40.0)
        for f in np.linspace(0, 1, int(run[-1] / 0.2) + 2):
            for g in (0.0, 0.5):
                w = u[0] + (u[-1] - u[0]) * f
                ground.take(*world(w, np.interp(w, u, front + (back - front) * g)), 0.17)


worn = np.zeros(ground.x.shape)             # 1 where nothing grows any more, on the ground's grid


def wear(x, z, radius, amount=1.0):
    """Feet, roots and shade thin the grass around a point."""
    w = ground.window(x, z, 1.4 * radius)
    r = np.hypot(ground.x[w] - x, ground.z[w] - z) / radius
    worn[w] = np.maximum(worn[w], amount * np.clip(1.35 - r + 0.22 * np.sin(5 * ground.x[w] + z) * np.cos(6 * ground.z[w] - x), 0, 1))


def bare_ground(trees):
    """Earth, needles and twigs under the trees and along the ways people take."""
    for x, z, name in trees:
        if abs(x) < EDGE_X - 4 and abs(z) < EDGE_Z - 4 and float(street.nearest(x, z)[0]) < 24:
            wear(x, z, rng.uniform(1.0, 1.7), 0.95)
    for x, z, yaw, u0, u1, v0, v1 in front_paths:           # cutting the corner to the door
        right, ahead = frame(yaw)
        for f in np.linspace(0.15, 0.85, 7):
            u, v = (u1 + 0.35 + 1.1 * f, v0 + 0.5 + 1.5 * f)
            wear(*(np.array([x, z]) + right * u + ahead * v), 0.30, 0.75)
    for x, z in WORN:
        wear(x, z, 0.75, 1.0)
    for _ in range(70):                     # moles, dogs, a dry summer
        wear(rng.uniform(-55, 62), rng.uniform(-55, 55), rng.uniform(0.3, 1.1), rng.uniform(0.4, 0.9))
    m = Mesh("bare_ground")
    grid = np.argwhere((worn > 0.35) & (ground.distance > WALK + 0.35) & (ground.lane > 0.75) & ((ground.distance < 16) | (ground.lane < 11)) & ~(dug(ground.x, ground.z) > 0.02))
    for j, i in grid[rng.permutation(len(grid))[:len(grid) * 2 // 3]]:
        x, z, r = ground.x[j, i] + rng.uniform(-0.12, 0.12), ground.z[j, i] + rng.uniform(-0.12, 0.12), rng.uniform(0.22, 0.42) * (0.6 + 0.5 * worn[j, i])
        a = np.linspace(0, 2 * math.pi, 15)
        rows, uv, turn = [], [], rng.uniform(0, 6.28)
        for f in (1, 0.66, 0.33, 0.03):
            px, pz = x + r * f * np.cos(-a), z + r * f * np.sin(-a)
            rows.append(np.stack([px, height(px, pz) + 0.003 + 0.004 * (1 - f) + 0.0006 * rng.random(), pz], 1))
            uv.append(np.stack([0.5 + 0.5 * f * np.cos(a + turn), 0.5 + 0.5 * f * np.sin(a + turn)], 1))
        m.grid("earth", rows, uv)
    scene.spread("Foliage", m)


def meeting(a, b):
    """The line where the banks of two lots meet, every 0.2 m."""
    ca, cb = (np.array([p[0] + 0.7 * math.cos(p[2]) - 3.4 * math.sin(p[2]), p[1] - 0.7 * math.sin(p[2]) - 3.4 * math.cos(p[2])]) for p in (a, b))
    d = (cb - ca) / np.hypot(*(cb - ca))
    f = np.linspace(0, np.hypot(*(cb - ca)), 400)
    for t in np.arange(-22, 22, 0.2):
        x, z = (ca + np.array([-d[1], d[0]]) * t)[:, None] + d[:, None] * f
        nearer = outside(a, x, z) - outside(b, x, z)
        k = np.nonzero((nearer[:-1] < 0) & (nearer[1:] >= 0))[0]
        if len(k):
            p = np.array([x[k[0]], z[k[0]]])
            if outside(np.array(pads).T[:7], *p).min() > float(outside(a, *p)) - 0.05:
                yield p


def dry_stone(wall, line, keep=None):
    """Level courses of stone along a line of points 0.2 m apart, wherever the ground steps down across it."""
    t = np.gradient(line, axis=0)
    t /= np.hypot(*t.T)[:, None]
    across = np.stack([-t[:, 1], t[:, 0]], 1)
    sides = np.stack([height(*(line + across * o).T) for o in (-0.24, 0.24)])
    low, high = sides.min(0), sides.max(0)
    for k in range(1, len(line) - 1, 2):
        if high[k] - low[k] < 0.13 or keep is not None and not keep[k]:
            continue
        walls_at.append(line[k])
        ground.take(*line[k], 0.34)
        yaw = math.atan2(-t[k, 1], t[k, 0])
        for course in range(math.floor((low[k] - 0.12) / 0.16), math.ceil((high[k] + 0.02) / 0.16)):
            x, z = line[k] + t[k] * (0.1 if course % 2 else -0.1)
            props.stone(wall, x, course * 0.16, z, yaw + rng.normal(0, 0.02), 0.40, 0.16, 0.34 + rng.uniform(-0.03, 0.03), len(walls_at) * 7 + course)


def walls():
    """Dry stone where two lots meet at different heights, in level courses down the slope."""
    wall = Mesh("retaining_walls")
    for i, a in enumerate(pads):
        for b in pads[i + 1:]:
            if math.hypot(a[0] - b[0], a[1] - b[1]) > 34:
                continue
            line = np.array(list(meeting(a, b))).reshape(-1, 2)
            if len(line) < 6:
                continue
            for _ in range(8):
                line[1:-1] = (line[:-2] + 2 * line[1:-1] + line[2:]) / 4
            dry_stone(wall, line, (street.nearest(*line.T)[0] > WALK + 0.5) & (off_the_lanes(*line.T) > 0.8))
    scene.spread("Solid", wall)
    print("%.0f m of walls" % (0.4 * len(walls_at)))


STEEP = 0.42                                # the slope a lawn cannot hold


def rockery():
    """Boulders that hold the banks too steep for a lawn: the largest first, then what fits between them."""
    boulders = [scans.scanned(name) for name in scans.names() if name.startswith("rocks_")] or [shared(props.boulder, "boulder_%d" % k, 40 + k) for k in range(5)]
    laid, step = [], 0.35
    x, z = (v.ravel() + rng.uniform(-0.1, 0.1, v.size) for v in np.meshgrid(np.arange(-60, 72, step), np.arange(-66, 62, step)))
    lawn = lambda dx, dz: height(x + dx, z + dz)
    steep = np.hypot(lawn(0.3, 0) - lawn(-0.3, 0), lawn(0, 0.3) - lawn(0, -0.3)) / 0.6 > STEEP
    x, z = x[steep], z[steep]
    room = np.minimum(off_the_lanes(x, z) - 0.3, street.nearest(x, z)[0] - WALK - 0.1)
    room = np.minimum(room, np.hypot(*(np.array(walls_at)[:, :, None] - (x, z)).transpose(1, 0, 2)).min(0))
    for size in (1.35, 1.0, 0.7, 0.45):
        for k in np.flatnonzero((room > size) & (dug(x, z) < 0.02)):
            if ground.free(x[k], z[k], size) and all(math.hypot(x[k] - a, z[k] - b) > 0.8 * (size + r) for a, b, r in laid):
                laid.append((x[k], z[k], size))
                put(boulders[len(laid) % len(boulders)], x[k], z[k], rng.uniform(0, 6.28), size * rng.uniform(0.9, 1.15, 3), lift=-0.15 * size, flat=(0.6 * size, 0.6 * size))
    for x, z, size in laid:
        ground.take(x, z, 0.8 * size)
    print("%d boulders" % len(laid))


# ---------------------------------------------------------------- ground

def lawn():
    """Fine near the lanes, coarser elsewhere, then the hills up to the horizon."""
    near = lambda x0, z0: (np.abs(ground.lane[(ground.x > x0) & (ground.x < x0 + 11) & (ground.z > z0) & (ground.z < z0 + 12)]) < 3).any()
    for i, x0 in enumerate(range(-EDGE_X, EDGE_X, 11)):
        for j, z0 in enumerate(range(-EDGE_Z, EDGE_Z, 12)):
            wall = any(-1 < x - x0 < 12 and -1 < z - z0 < 13 for x, z in walls_at)
            rooted = any(-3 < x - x0 < 14 and -3 < z - z0 < 15 for x, z in roots.planted)
            wet = dug.y[int((z0 + EDGE_Z) / dug.STEP):int((z0 + 12 + EDGE_Z) / dug.STEP), int((x0 + EDGE_X) / dug.STEP):int((x0 + 11 + EDGE_X) / dug.STEP)].any()
            stepped = any(math.hypot(x0 + 5.5 - terrace.x, z0 + 6 - terrace.z) < 16 for terrace in pool_terraces)
            step = 0.125 if rooted or wet or stepped else 0.25 if wall or near(x0, z0) else 0.5
            x, z = np.arange(x0, x0 + 11 + step / 2, step), np.arange(z0, z0 + 12 + step / 2, step)
            X, Z = np.meshgrid(x, z)
            distance = street.nearest(X, Z)[0]
            y = np.where(distance < WALK - 0.02, hill(X, Z) + 0.06, height(X, Z, distance)) - 0.004
            d = distance > 5.6
            keep = d[:-1, :-1] | d[1:, 1:] | d[:-1, 1:] | d[1:, :-1]
            if keep.any():
                m = Mesh("lawn_%d_%d" % (i, j))
                m.surface("grass", x, z, y, keep)
                scene.add("Solid", m)
    out = lambda edge: np.concatenate([-np.geomspace(700, edge, 34), np.linspace(-edge, edge, 23)[1:-1], np.geomspace(edge, 700, 34)])
    x, z = out(EDGE_X), out(EDGE_Z)
    X, Z = np.meshgrid(x, z)
    inside = (np.abs(X) <= EDGE_X) & (np.abs(Z) <= EDGE_Z)
    m = Mesh("fields")
    m.surface("grass", x, z, height(X, Z, np.full(X.shape, 99.0)) - 0.02 * inside, ~(inside[:-1, :-1] & inside[1:, 1:]))
    scene.add("Solid", m)


def grass():
    """Blades where the cars and the cameras go: near the street and both lanes."""
    moods = ((0.0, 0.45), (0.13, 0.0), (0.38, 0.0))        # shares of dry and lush blades: a lawn is never one green
    big = [[shared(plants.grass_patch, "grass_%d_%d" % (n, k), 3 * n + k, 1.0, 1000, *mood) for k in range(2)] for n, mood in enumerate(moods)]
    small = [[shared(plants.grass_patch, "grass_small_%d_%d" % (n, k), 10 + 3 * n + k, 0.5, 250, *mood) for k in range(2)] for n, mood in enumerate(moods)]
    Y = height(ground.x, ground.z, ground.distance)
    dz, dx = np.gradient(Y, ground.STEP)
    off, along = garden.nearest(ground.x, ground.z)         # the lap over the lawn, thinned by the wheels
    driven = (off < garden_half(along) + 0.3) & on_the_lawn(along - 0.4) & ((along < TRAMPOLINE + LEAP[0] - 0.2) | (along > TRAMPOLINE + LEAP[1])) & np.all([way.nearest(ground.x, ground.z)[0] > GARDEN_HALF + 0.3 for way in (walkway, way_home)], axis=0)
    ground.taken &= ~driven
    worn[driven] = np.clip(worn[driven], 0.6, 0.9)
    thin = [shared(plants.grass_patch, "grass_thin_%d" % k, 90 + k, 0.5, 80, 0.55) for k in range(3)]
    free = ~ground.taken & (swell(ground.x, ground.z) < 0.04) & ((ground.distance < 16) | (ground.lane < 11))
    free &= worn < 0.97
    h, w = free.shape
    quads = free.reshape(h // 2, 2, w // 2, 2).all((1, 3))
    tired = worn.reshape(h // 2, 2, w // 2, 2).mean((1, 3)) > 0.40
    whole = (quads & ~tired).reshape(h // 4, 2, w // 4, 2).all((1, 3))
    quads &= ~np.kron(whole, np.ones((2, 2), bool))
    for cells, patches, k in ((whole, big, 4), (quads, small, 2)):
        for j, i in zip(*np.nonzero(cells)):
            a, b = j * k + k // 2, i * k + k // 2       # its middle: a corner of the grid's cells
            y = Y[a - 1:a + 1, b - 1:b + 1].mean()
            x, z = (ground.x[a, b] + ground.x[a, b - 1]) / 2, (ground.z[a, b] + ground.z[a - 1, b]) / 2
            mood = math.sin(x * 0.23 + 1.3) * math.cos(z * 0.19) + 0.6 * math.sin(x * 0.61 - z * 0.47) + rng.normal(0, 0.35)
            if k == 2 and tired[j, i]:
                scene.add("Foliage", thin[rng.integers(3)], x, y, z, rng.integers(4) * math.pi / 2, 1.0, vec(-dx[a, b], 1, -dz[a, b]))
                continue
            scene.add("Foliage", patches[0 if mood < -0.35 else 1 if mood < 0.65 else 2][rng.integers(2)], x, y, z, rng.integers(4) * math.pi / 2, 1.0, vec(-dx[a, b], 1, -dz[a, b]))


# ---------------------------------------------------------------- the raced garden

def fence(points, panel, width, clear=0.12):
    """Panels lean with the ground along the fence, never across it. It leaves the lanes open."""
    for a, b in zip(points, points[1:]):
        a, b = np.array(a, float), np.array(b, float)
        f = np.linspace(0, 1, max(3, int(np.hypot(*(b - a)) / 0.05)))
        shut = np.flatnonzero(np.diff(np.concatenate([[0], off_the_lanes(*(a + (b - a) * f[:, None]).T) > 0.42, [0]])))
        for start, stop in zip(shut[::2], shut[1::2]):
            if (f[stop - 1] - f[start]) * np.hypot(*(b - a)) > 0.5:
                run_of_fence(a + (b - a) * f[start], a + (b - a) * f[stop - 1], panel, width, clear)


def run_of_fence(a, b, panel, width, clear):
    long = np.hypot(*(b - a))
    n, d = max(1, round(long / width)), (b - a) / long
    yaw = math.atan2(-d[1], d[0])
    for i in range(n):
        p, q = a + (b - a) * i / n, a + (b - a) * (i + 1) / n
        y0, y1 = float(height(*p)), float(height(*q))
        rise = (y1 - y0) * n / long
        middle = (p + q) / 2
        add("Solid", panel[i % len(panel)], middle[0], (y0 + y1) / 2, middle[1], yaw, (long / n / width, 1, 1), vec(-d[0] * rise, 1, -d[1] * rise))
    for f in np.linspace(0, 1, max(2, int(long / 0.2))):
        ground.take(*(a + (b - a) * f), clear)


def along_street(s0, s1, offset, step):
    n = max(1, round(abs(s1 - s0) / step))
    return [street.at(s0 + (s1 - s0) * i / n, offset)[0] for i in range(n + 1)]


def dress_lane(path, half, gap, lift):
    """Chalk lines on the lane, flags beside it: where it goes, seen from a car."""
    lines = Mesh("lines_%d" % round(path.length))
    for side in (-1, 1):
        for a, b in bare(path, side * half(0), 0.4):
            S, rows = np.linspace(a, b, int((b - a) / 0.3)), []
            for o in (0.48, 0.28)[::side]:
                p = np.array([path.at(s, side * (half(s) - o))[0] for s in S])
                rows.append(np.stack([p[:, 0], height(*p.T) + lift, p[:, 1]], 1))
            lines.grid(("chalk_line_white", "chalk_line_pink")[side > 0], rows, [[(f, s / 4.0) for s in S] for f in (0, 1)])
    scene.add("Foliage", lines)
    colors = ("red", "yellow", "blue", "orange")
    for side in (-1, 1):
        for a, b in bare(path, side * (half(0) + 0.34), 0.2):
            for k, s in enumerate(np.arange(a + 0.4, b, gap)):
                x, z, yaw = on_path(path, s, side * (half(s) + 0.34))
                put(shared(props.marker_flag, "flag_" + colors[(k + (side > 0)) % 4], colors[(k + (side > 0)) % 4]), x, z, yaw + rng.uniform(-0.7, 0.7) + math.pi / 2, group="Foliage")


def fence_boards():
    return [shared(props.fence_panel, "fence_%d" % k, 2.4, 1.8, k) for k in range(3)]


def horseshoe_drive():
    """In front of the house of the yard sale: gravel from the street to its driveway."""
    lane("horseshoe_drive", "gravel", detour, detour_half, 0.030)
    dress_lane(detour, detour_half, 2.2, 0.036)


def raced_garden():
    lane("garden_lane", "gravel", garden, garden_half, 0.022)
    lane("walkway", "gravel", walkway, walkway_half, 0.022)
    lane("way_home", "gravel", way_home, way_home_half, 0.022)
    first, last = off_the_street(garden, 0.0, 0.1)
    dress_lane(garden, garden_half, 2.6, 0.028)

    picket = [shared(props.picket_panel, "picket")]
    fence([(-51.5, -24.0), (-51.5, 16.5)], fence_boards(), 2.4)                     # the west side, towards the fields
    fence([(-38.5, 24.0), (-32.0, 24.0)], picket, 2.0)
    fence(along_street(172, 204, 7.7, 2.0), picket, 2.0)
    fence([on_path(detour, s, -1.95)[:2] for s in np.arange(18.4, 11.0, -1.0)] + along_street(120.3, 115.8, -7.0, 2.0), picket, 1.0)          # the yard sale: not that way

    arch = shared(props.garden_arch, "garden_arch", 2 * GARDEN_HALF + 0.9)
    put(arch, *on_path(garden, last - 1.4))
    lights = Mesh("string_lights")
    posts = []
    for path, s, side in ((garden, SANDBOX - 6, -1), (way_home, 3.5, -1), (way_home, 9.5, 1), (way_home, 15.5, -1), (garden, garden.length - 9, -1)):
        x, z, _ = on_path(path, s, side * (GARDEN_HALF + 0.75))
        y = float(height(x, z))
        lights.tube("wood_dark", [(x, y - 0.2, z), (x, y + 2.75, z)], 0.04, 10, grain=True)
        posts.append(vec(x, y + 2.7, z))
        ground.take(x, z, 0.2)
    for a, b in zip(posts, posts[1:]):
        props.string_lights(lights, a, b)
    scene.add("Foliage", lights)

    patio(*PATIO)
    beds()
    props_of_the_garden()


def patio(x, z):
    """Behind the house, level boards over the slope: shade, a table, the grill still warm."""
    half = (4.4, 2.1)
    U, V = np.meshgrid(np.linspace(-half[0], half[0], 19), np.linspace(-half[1], half[1], 9))
    floor = float(height(x + U, z + V).max()) + 0.14
    under = lambda u, v: float(height(x + u, z + v)) - floor
    scene.add("Solid", props.terrace_deck("patio", *half, under), x, floor, z)
    ground.taken |= ground.rectangle(x, z, 0, -half[0] - 0.1, half[0] + 0.1, -half[1] - 0.1, half[1] + 0.9)
    stand = lambda mesh, u, v, yaw=0.0, scale=1.0, group="Solid", up=0.0: add(group, mesh, x + u, floor + up, z + v, yaw, scale)
    stand(shared(props.pergola, "pergola"), 0, -1.9)
    stand(shared(props.picnic_table, "picnic_table"), 0.2, -0.3, 0.06)
    stand(shared(props.grill, "grill"), 3.7, -0.8, 0.4)
    for u, v, yaw, fabric in ((-3.3, 0.6, 0.5, "fabric_red"), (-3.4, -0.7, 1.1, "fabric_blue")):
        stand(shared(props.lawn_chair, "chair_" + fabric, fabric), u, v, yaw)
    warm = Mesh("patio_lights")
    for k in range(3):
        props.string_lights(warm, (-2.5, 2.45, -1.7 + 1.3 * k), (2.5, 2.45, -1.7 + 1.3 * k), 0.12, 0.36)
    stand(warm, 0, 0, group="Foliage")
    for u, v in ((-4.05, 1.75), (4.05, 1.75), (4.05, -1.7)):
        stand(shared(props.plant_pot, "pot_red", 9, "plastic_red"), u, v, u)


def beds():
    """The vegetable garden in the lane's western bend, sunflowers against the fence."""
    bed, m, flowers = shared(props.raised_bed, "flower_bed"), Mesh("bed_ground"), lambda color: shared(plants.flowers, "bed_" + color, 20 + colors.index(color), color, 20, 0.34, 0.24)
    colors = ("plastic_red", "plastic_yellow", "plastic_pink", "plastic_violet", "plastic_white")
    slab(m, "mulch", *GARDEN_BEDS, 0, -5.0, 5.0, -2.0, 2.0, 0.025)
    for n, (x, z, yaw) in enumerate(BANKS):
        slab(m, "mulch", x, z, yaw, -2.5, 2.5, -0.75, 0.75, 0.025)
        put(shared(props.sleepers, "sleepers_bank", 2.56, 0.81), x, z, yaw, flat=(2.5, 0.75))
        ground.taken |= ground.rectangle(x, z, yaw, -2.7, 2.7, -0.95, 0.95)
        right, ahead = frame(yaw)
        for side in (-1, 1):
            put(bed, *(np.array([x, z]) + right * 1.2 * side), yaw, flat=(1.1, 0.5))
            for i in range(8):
                px, pz = np.array([x, z]) + right * (1.2 * side - 0.84 + 0.56 * (i % 4)) + ahead * (-0.23 + 0.46 * (i // 4))
                put(flowers(colors[(2 * n + side + i % 2) % 5]), px, pz, i * 1.7, rng.uniform(1.0, 1.35), "Foliage", 0.235)
    scene.add("Detail", m)
    x, z = GARDEN_BEDS
    put(shared(props.sleepers, "sleepers", 5.06, 2.06), x, z)
    ground.taken |= ground.rectangle(x, z, 0, -5.2, 5.2, -2.2, 2.2)
    for k, (x, z) in enumerate(((-37.5, 1.0), (-37.5, 3.4), (-41.0, 1.0), (-41.0, 3.4), (-44.5, 1.0), (-44.5, 3.4))):
        put(bed, x, z, flat=(1.1, 0.5))
        ground.taken |= ground.rectangle(x, z, 0, -1.2, 1.2, -0.6, 0.6)
        for i in range(8):
            px, pz = x - 0.84 + 0.56 * (i % 4), z - 0.23 + 0.46 * (i // 4)
            if k % 2:
                plant = shared(plants.vegetable, "lettuce", 5, "lettuce") if k == 1 else shared(plants.vegetable, "tomato", 6, "tomato")
            else:
                plant = flowers(colors[(k + i % 2) % 5])
            put(plant, px, pz, i * 1.7, rng.uniform(0.85, 1.15), "Foliage", 0.235)
    for k in range(7):
        put(shared(plants.vegetable, "pumpkin", 7, "pumpkin"), -46.8 + rng.uniform(-0.6, 0.6), -1.5 + 1.1 * k, k, rng.uniform(0.7, 1.2))
    for k in range(16):
        put(shared(plants.sunflower, "sunflower", 3), -50.8, -7.0 + 0.9 * k, math.pi / 2 + rng.uniform(-0.4, 0.4), rng.uniform(0.85, 1.2), "Foliage", clear=0.2)


def props_of_the_garden():
    for x, z, name in TREES:                # first: they shape the ground
        roots.plant(shared(plants.tree, name, *KINDS[name]), name, x, z, x, room=0.7)

    def place(mesh, x, z, yaw=0.0, room=0.5, **how):
        if not ground.free(x, z, room):
            print("no room for %s at %.1f %.1f" % (mesh.name, x, z))
        put(mesh, x, z, yaw, clear=room, **how)
    place(shared(props.swing_set, "swing_set"), *SWING, 0.9)
    place(shared(props.seesaw, "seesaw"), *SEESAW, 0.9)
    place(shared(props.slide, "slide"), *SLIDE, 1.3)
    place(shared(props.kiddie_pool, "kiddie_pool"), -15.0, 16.4, 0.0, 1.0)
    place(shared(props.birdbath, "birdbath"), -32.0, 0.5, 0.0, 0.45)
    place(shared(props.doghouse, "doghouse"), -30.0, -14.0, 0.9, 0.9)
    put(shared(props.clothesline, "clothesline"), *on_path(garden, LAUNDRY, 0.0, math.pi / 2))         # the lap goes under it
    place(shared(props.lawnmower, "lawnmower"), -30.5, 18.0, 0.8, 0.6)
    place(shared(props.sprinkler, "sprinkler"), -34.5, 5.0, 0.5, 0.25)
    for x, z, yaw, fabric in ((-34.0, -1.0, 2.0, "fabric_blue"), (-33.5, 2.6, 1.0, "fabric_red")):
        place(shared(props.lawn_chair, "chair_" + fabric, fabric), x, z, yaw, 0.4)
    for name, seed, x, z in (("a", 1, -28.6, 17.4), ("b", 2, -38.0, 8.6), ("c", 3, -19.0, 16.8)):
        place(shared(plants.leaf_pile, "leaf_pile_" + name, seed), x, z, seed, 0.95, group="Foliage")
    hedge = shared(plants.shrub, "hedge", "leaves_small", 11, (0.62, 0.55, 0.38), 700, 0.2, 6)
    for k in range(28):                     # behind the fence
        put(hedge, -52.6, -14.6 + k * 1.12, math.pi / 2, (1, 1.3, 1), "Foliage", clear=0.6)


def litter(trees):
    """Leaves on the lawns, too many to move: under the trees, thinner everywhere the wind goes."""
    patches = {kind: [shared(plants.leaf_litter, "litter_%s_%d" % (kind, k), colors, 70 + k, count) for k, count in enumerate((70, 45, 25))] for kind, colors in LITTER.items()}

    def lay(x, z, kind, k):
        distance = float(street.nearest(x, z)[0])
        on_verge = CURB + 0.7 < distance < VERGE - 0.5
        if on_verge or (distance > WALK + 0.9 and ground.free(x, z, 0.5)):
            put(patches[kind][k], x, z, rng.uniform(0, 6), group="Foliage", lift=0.012 if on_verge else 0.022, flat=(0.6, 0.6))
    for x, z, name in trees:
        kind = next((kind for kind in LITTER if name.startswith(kind)), None)
        if kind and float(street.nearest(x, z)[0]) < 22:
            for k in range(12):
                r, a = 0.4 + 0.36 * k * rng.uniform(0.7, 1.2), k * 2.4 + rng.uniform(-0.4, 0.4)
                lay(x + r * math.cos(a), z + r * math.sin(a), kind, min(k // 4, 2))
    for _ in range(900):
        x, z = rng.uniform(-60, 70), rng.uniform(-60, 60)
        if float(street.nearest(x, z)[0]) < 16:
            lay(x, z, list(LITTER)[int(rng.integers(3))], 2)
