# The life of the street: trees, poles and wires, parked cars, and the woods on the hills.
import math
import numpy as np
import plants, props, roots
from gltf import Mesh, UP
from layout import CURB, DETOUR, GUTTER, ROAD, START, height, street, surface
from racing import kerb_ramps
from world import EDGE_X, EDGE_Z, frame, ground, kerb_is_whole, kerbside, on_path, on_street, put, rng, scene, shared, verge_is_free
from yards import KINDS, mailboxes, park

trees = []                                  # (x, z, kind)
spans = []                                  # (from, to) of the wires


def clear(s, side, gap=1.0):
    """Room to plant something at the kerb."""
    at_the_works = side < 0 and DETOUR[0][0] + 1 < s < DETOUR[-1][0] - 1
    return 2 < s < street.length - 2 and not at_the_works and kerb_is_whole(s, side, gap) and verge_is_free(s, side, 0.9) and all(which != side or not -3.4 < s - r < 7.0 for r, which in kerb_ramps)


def spot(s, side, gap, reach):
    """The nearest clear place to s."""
    return next((s + d for d in sorted(np.arange(-reach, reach + 0.1, 0.25), key=abs) if clear(s + d, side, gap)), None)


def plant(mesh, x, z, yaw, scale=1.0, room=0.6, rooted=False):
    if rooted:
        roots.plant(mesh, mesh.name, x, z, yaw, scale, room)
    else:
        put(mesh, x, z, yaw, scale, "Foliage", clear=room)
    trees.append((x, z, mesh.name))


def avenue():
    """The trees at the kerb, before the ground is made: they shape it."""
    tall = [*(shared(plants.tree, kind, *KINDS[kind]) for kind in KINDS), shared(plants.tree, "maple_young", "leaves_red", 13, 6.5, 0.8, 1600, 0.5, 0.11, "bark_smooth")]
    for side in (1, -1):                    # an avenue
        for k, s in enumerate(np.arange(8 + 6 * (side > 0), street.length - 3, 13.0)):
            for shift in (0, 1.5, -1.5, 3, -3):
                if clear(s + shift, side) and abs(s + shift - START) > 2:
                    x, z, _ = on_path(street, s + shift, side * (CURB + 0.7))
                    plant(tall[(k * 3 + (side > 0)) % 4], x, z, k * 1.7, rooted=True)
                    kerbside.append((s + shift, side))
                    break


def verge():
    for k, (s, side) in enumerate(mailboxes):
        s = spot(s, side, 0.75, 16)
        color = ("plastic_black", "plastic_white", "plastic_blue")[k % 3]
        on_street(shared(props.mailbox, "mailbox_" + color, color), s, side * (CURB + 0.45), -side * math.pi / 2)
    lamp, hydrant = shared(props.street_lamp, "street_lamp"), props.hydrant("hydrant")
    for side in (1, -1):
        for s in np.arange(18 + 13 * (side > 0), street.length, 26):
            s = spot(s, side, 0.4, 3)
            if s:
                on_street(lamp, s, side * (CURB + 0.40))
    for s in (52, 134, 236, 372):
        s = spot(s, -1, 0.4, 12)
        if s:
            on_street(hydrant, s, -CURB - 0.5, math.pi / 2)
    manhole, drain = props.manhole("manhole"), props.storm_drain("storm_drain")
    for s in np.arange(24, street.length, 55):
        on_street(manhole, s, 0.6, flat=(0.3, 0.3))
        for side in (1, -1):
            on_street(drain, s + 12, side * (GUTTER - 0.20), side * math.pi / 2, lift=0.004, flat=(0.1, 0.1))
    on_street(props.stop_sign("stop_sign"), street.length - 9, -CURB - 0.6, math.pi)


def wires():
    plain, transformer = props.power_pole("pole"), props.power_pole("pole_transformer", True)
    m, tops = Mesh("wires"), []
    for k, s in enumerate(s for s in np.arange(4, street.length, 27) if clear(s, -1, 0.5)):
        x, z, yaw = on_path(street, s, -CURB - 1.15)
        put(transformer if k % 4 == 1 else plain, x, z, yaw)
        right, ahead = frame(yaw)
        tops.append([np.array([x + right[0] * dx + ahead[0] * 0.14, float(surface(x, z)) + 8.73, z + right[1] * dx + ahead[1] * 0.14]) for dx in (-1.05, -0.45, 1.05)])
    for a, b in zip(tops, tops[1:]):
        for p, q in zip(a, b):
            spans.append((p, q))
            m.tube("rubber", [p + (q - p) * f - UP * 0.75 * (1 - (2 * f - 1) ** 2) for f in np.linspace(0, 1, 13)], 0.012, 4, caps=False)
    scene.add("Foliage", m)


def left_out():
    for s, side, car, turn in ((13, -1, 0, 0), (238, -1, 4, 0), (329, -1, 3, 0), (356, -1, 2, math.pi)):      # parked at the kerb, away from the line
        park(car, *on_path(street, s, side * (GUTTER - 1.15), turn))
    on_street(props.lemonade_stand("lemonade"), 137.5, -6.0, math.pi / 2)
    on_street(props.bicycle("bicycle", "plastic_blue"), 91, -5.7, 0.3)
    on_street(props.bicycle("bicycle_red", "plastic_red"), 226, -5.8, 2.6)


def woods():
    """Trees behind the houses close the horizon, then woods on the hills."""
    pine, cypress = [plants.conifer("pine_%d" % k, k, 8.5 + 2 * k, 2.0 + 0.25 * k) for k in range(3)], plants.cypress("cypress", 4)
    broad = [shared(plants.tree, name) for name in ("oak", "maple", "honey_locust")]
    spots = []
    for _ in range(12000):
        x, z = rng.uniform(-EDGE_X + 2, EDGE_X - 2), rng.uniform(-EDGE_Z + 2, EDGE_Z - 2)
        j, i = int((z + EDGE_Z) / ground.STEP), int((x + EDGE_X) / ground.STEP)
        if ground.distance[j, i] < 23 or ground.lane[j, i] < 11 or any((x - a) ** 2 + (z - b) ** 2 < 22 for a, b in spots) or not ground.free(x, z, 1.2):
            continue
        spots.append((x, z))
        plant((broad[:2] + pine)[int(rng.integers(5))], x, z, rng.uniform(0, 6), rng.uniform(0.9, 1.35), 0.8)
    for s, offset in ((52, -20.5), (118, -11.5), (190, 14.0), (255, -11.8), (330, 17.0), (20, -12.0), (366, -11.5), (8, 12)):     # pines where they are seen
        x, z, _ = on_path(street, s, offset)
        if ground.free(x, z, 0.8):
            plant(pine[int(s) % 3], x, z, s, 0.9)
    for s in np.arange(0, street.length, 7):                # shrubs and cypresses between the plots
        for offset in (-12.5, -17):
            x, z, _ = on_path(street, s, offset)
            if float(street.nearest(x, z)[0]) > 11 and ground.free(x, z, 0.6):
                put(cypress if int(s) % 3 else shared(plants.shrub, "bush", "leaves_green", 2), x, z, s, rng.uniform(0.9, 1.2), "Foliage", clear=0.5)
    far = 0
    while far < 420:
        a, r = rng.uniform(0, 2 * math.pi), 92 + 230 * rng.random() ** 1.3
        x, z = r * math.cos(a), r * math.sin(a)
        thick = math.sin(a * 7 + 1) + math.sin(a * 3 + r * 0.03)
        if max(abs(x) / EDGE_X, abs(z) / EDGE_Z) < 1.02 or thick < rng.uniform(-1.0, 0.9):
            continue
        scene.add("Foliage", (broad + pine)[int(rng.integers(6))], x, float(height(x, z, np.array(99.0))) - 0.05, z, a * 9, rng.uniform(1.1, 1.8))
        far += 1
    print("%d trees around" % len(spots))
