# The race: gates, jumps, roadworks, the pool, the signs, and everything the cars can push around.
import math
import numpy as np
import colliders, plants, props
from gltf import Mesh, UP, look, vec
from layout import (COURSE, CURB, DECK, DETOUR, DETOUR_HALF, GARDEN_HALF, GARDEN_JUMPS, GATES, GUTTER, KERB_RAMPS, POOL, ROAD, START, STREET_JUMPS, JUMPS, TWIN, WALK, Path, corners,
                    course_checkpoints, decks, detour, garden, garden_half, height, line_offset, slope, street, trail, surface)
from yards import around, hoops, mouths
from world import add, frame, ground, kerb_is_whole, loose, on_path, on_street, put, rng, scene, shared, unseen, verge_is_free

BRIGHT = ("plastic_red", "plastic_yellow", "plastic_blue", "plastic_green", "plastic_orange", "plastic_pink", "plastic_violet")
PARKED = (13, 238, 329, 356)               # metres along the street of the cars at the kerb
plots = []                                  # yards.plan's, for the yard sale
kerb_ramps = []                             # (metres along the street, side)


# ---------------------------------------------------------------- the lap

def gate_node(name, components, path, s, offset=0.0, sink=0.0):
    """A gate cars drive through. A node looks along its -Z, +Z once in SeeD."""
    x, z, yaw = on_path(path, s, offset)
    position = vec(x, float(surface(x, z)) - sink, z)
    ahead = vec(math.sin(yaw), 0, math.cos(yaw))
    n = slope(x, z)
    ahead = ahead - n * (ahead @ n)
    scene.node(scene.nodes[0]["children"], name, components, **look(position, position + ahead))["name"] = name


def lap():
    gate_node("Start", "[StartLine]\nwidth = %.1f\nresetInPlace = 1" % (2 * ROAD), street, START, line_offset(START))
    for number, path, s, half in course_checkpoints():
        gate_node("Checkpoint%d" % number, "[Checkpoint]\nindex = %d\nwidth = %.1f\nheight = 4\nshortcut = %d" % (number, 2 * half, path is trail), path, s)
    racing_points(Path(COURSE[:, :2], True))


def racing_points(course):
    """The line for the cars the computer drives, and where it jumps."""
    texts = ["[RacingPoint]\nindex = %d\nwidth = %.2f" % (k, 2 * lane) for k, lane in enumerate(COURSE[:, 2])]
    for path, s, offset, start, end in JUMPS:
        middle = float(course.nearest(*path.at(s, offset)[0])[1])
        k = int(middle / course.length * len(COURSE))
        before = middle - k * course.length / len(COURSE)
        texts[k] += "\njumpFrom = %.2f\njumpTo = %.2f" % (before + start, before + end)
    for (x, z, _, _), text in zip(COURSE, texts):
        scene.node(scene.group("RacingLine")["children"], "point", text, translation=[float(x), float(surface(x, z)), float(z)])


# ---------------------------------------------------------------- jumps

def jumps():
    on_street(props.start_gate("start_gate", 2 * CURB + 1.0), START, 0.0, math.pi)
    ramps = {"plywood": (props.plywood_ramp("plywood"), (0.75, 0.75)), "pallets": (props.pallet_table("pallets"), (1.2, 3.3)), "kicker": (props.kicker("kicker"), (0.6, 0.65))}
    for s, name, _ in STREET_JUMPS:
        mesh, flat = ramps[name]
        on_street(mesh, s, line_offset(s), lift=0.004, flat=flat)
        if name == "plywood":               # its twin to land on
            on_street(mesh, s + TWIN, line_offset(s + TWIN), math.pi, lift=0.004, flat=flat)
    on_street(props.loading_ramp("loading_ramp"), 161, -ROAD + 1.0, lift=0.004, flat=(0.95, 3.0))     # parked at the kerb: a jump for who wants it
    for s, name, _ in GARDEN_JUMPS:
        x, z, yaw = on_path(garden, s)
        if name == "grass_ramp":
            put(props.grass_ramp("grass_ramp"), x, z, yaw, lift=0.022, flat=(0.85, 1.1))
        else:
            sandbox(x, z, yaw)
    ramps = {side: props.kerb_ramp("kerb_ramp_%d" % side, side) for side in (1, -1)}
    for s, side in KERB_RAMPS:
        s = min((s + d for d in np.arange(-9, 9, 0.25) if kerb_is_whole(s + d, side, 2.4)), key=lambda other: abs(other - s))
        kerb_ramps.append((s, side))
        on_street(ramps[side], s, side * (GUTTER - 0.6), 0 if side > 0 else math.pi, flat=(0.45, 0.9))


def sandbox(x, z, yaw):
    """On the level, a ramp a metre before it; the lane goes around."""
    right, ahead = frame(yaw)
    floor = float(surface(x, z))
    at = lambda u, v: (x + u * right[0] + v * ahead[0], z + u * right[1] + v * ahead[1])
    put(props.sandbox("sandbox"), x, z, yaw)
    put(props.sandbox_takeoff("sandbox_takeoff"), *at(0, -props.SAND[1] - 1.0 - 0.75), yaw, lift=0.022, flat=(0.75, 0.75))
    for mesh, u, v, turn in ((props.sand_castle("sand_castle"), 0.82, 0.35, 0.4), (props.sand_mould("sand_mould"), 0.25, 0.95, 0.0), (props.sand_mould("sand_mould"), 0.48, 1.02, 0.5), (props.sand_mould("sand_mould"), -0.95, -0.80, 0.9)):
        px, pz = at(u, v)
        add("Detail", mesh, px, floor + props.sand_height(u, v) - 0.01, pz, yaw + turn)
    hulls = {"bucket": round_hull("hull_bucket", [(0.065, 0), (0.09, 0.16), (0, 0.16)]), "spade": box_hull("hull_spade", (-0.05, 0, -0.20), (0.05, 0.03, 0.20)),
             "rake": box_hull("hull_rake", (-0.07, 0, -0.20), (0.07, 0.04, 0.20)), "star": round_hull("hull_star", [(0.075, 0), (0.075, 0.04), (0, 0.04)]),
             "truck": box_hull("hull_truck", (-0.08, 0, -0.17), (0.08, 0.17, 0.17))}
    toys = {"bucket": props.toy_bucket, "spade": props.toy_spade, "rake": props.toy_rake, "star": props.star_mould, "truck": props.toy_truck}
    for k, (toy, color, u, v, turn, mass) in enumerate((("bucket", "plastic_red", 0.12, 0.62, 0.0, 0.08), ("bucket", "plastic_blue", -0.70, -1.05, 1.0, 0.08), ("spade", "plastic_yellow", 0.20, -0.35, 0.9, 0.04),
                                                        ("spade", "plastic_green", -1.10, 1.15, 2.2, 0.04), ("rake", "plastic_blue", -0.55, 0.80, 2.3, 0.05), ("star", "plastic_orange", -0.15, -1.00, 0.3, 0.03),
                                                        ("star", "plastic_pink", 1.05, -0.75, 1.1, 0.03), ("truck", "plastic_yellow", -0.90, 0.05, 0.7, 0.25), ("bucket", "plastic_green", 0.70, -1.20, 2.0, 0.08))):
        px, pz = at(u, v)
        inside = floor + props.sand_height(u, v) + 0.012 - float(surface(px, pz))
        loose(shared(toys[toy], "toy_%s_%s" % (toy, color), color), px, pz, yaw + turn, mass, hull=hulls[toy], lift=inside, friction=0.7, bounce=0.1)


def pool():
    """The jump nobody avoids: the street is closed, the lane goes over the pool, on its own deck."""
    x, z, yaw = on_path(street, POOL, -8.8)
    ahead = np.array([math.sin(yaw), math.cos(yaw)])
    deck = decks[0]
    under = lambda u, v: float(height(*deck.world(u, v))) - deck.level
    scene.add("Detail", props.pool_deck("pool_deck", DECK, deck.top, under), x, deck.level, z, yaw)
    unseen.add("Colliders", colliders.deck("collider_pool_deck", DECK, deck.top), x, deck.level, z, yaw)
    put(props.kiddie_pool("kiddie_pool"), x, z, lift=0.03, flat=(0.9, 0.9))
    for mesh, shift, lift in ((props.pool_takeoff("pool_takeoff"), -2.05, 0.075), (props.pool_landing("pool_landing"), 2.25, 0.045)):
        put(mesh, x + ahead[0] * shift, z + ahead[1] * shift, yaw, lift=lift, flat=(1.2, 1.1))
    put(props.jump_banner("jump_banner", 2 * DETOUR_HALF + 1.4), x - ahead[0] * 4.4, z - ahead[1] * 4.4, yaw + math.pi)
    ring_pool = shared(props.beach_ball, "ball_pool", ("plastic_yellow", "plastic_white", "plastic_orange"), 0.12)
    for dx, dz in ((0.25, 0.3), (-0.35, -0.1)):
        loose(ring_pool, x + dx, z + dz, dx, 0.04, 0.12, lift=0.13)


# ---------------------------------------------------------------- roadworks and signs

def roadworks():
    s0, s1 = DETOUR[0][0], DETOUR[-1][0]
    fence = shared(props.barricade, "barricade")
    for s, offsets, turn in ((s0 + 5.0, (2.35, 0.75, -0.85), math.pi), (s1 - 5.5, (2.35, 0.75, -0.85), 0)):
        for k, o in enumerate(offsets):
            on_street(fence, s + 0.25 * k * (1 if turn else -1), o, turn + 0.12 * (k - 1), flat=(0.7, 0.3))
    on_street(props.board_sign("sign_closed", "sign_closed", 1.3, 0.72), s0 + 4.0, 1.6, math.pi, flat=(0.4, 0.3))
    on_street(props.concrete_pipes("pipes"), s0 + 12.5, 1.6, math.pi / 2 + 0.05, flat=(0.7, 0.6))
    on_street(props.concrete_pipes("pipes"), s0 + 26.0, -1.9, 0.1, flat=(0.7, 0.6))
    on_street(props.gravel_heap("gravel_heap", 3), s0 + 17.0, -1.2, flat=(0.8, 0.8))
    on_street(props.gravel_heap("sand_heap", 4, 1.1, 0.6, "dirt"), s0 + 20.5, 1.2, flat=(0.8, 0.8))
    for k, (s, o) in enumerate(((7.5, 0.4), (9.0, -0.2), (29.5, -0.3), (31.0, 0.5))):
        on_street(shared(props.barrel, "barrel"), s0 + s, o)
    for s, turn in ((s0 - 9.0, math.pi), (s0 - 2.0, math.pi)):
        on_street(shared(props.board_sign, "sign_detour", "sign_detour", 1.2, 0.42), s, CURB + 0.7, turn, flat=(0.4, 0.3))


def signs():
    boards = {side: shared(props.chevron_board, "chevrons_%d" % side, side > 0) for side in (1, -1)}
    for s0, s1, side in corners():
        for s in np.arange(s0 + 1.0, s1 + 1.0, 3.0):        # on the outside, facing who arrives
            if kerb_is_whole(s, -side, 0.9) and verge_is_free(s, -side, 0.7) and not DETOUR[0][0] - 2 < s < DETOUR[-1][0] + 2:
                on_street(boards[side], s, -side * (CURB + 0.62), math.pi + side * 0.30)
    for s, side in ((START, 1), (START, -1)):
        on_street(shared(props.balloons, "balloons_%d" % side, ("red", "yellow", "blue", "green", "pink", "orange")[::side], 3 + side), s, side * (CURB + 0.75), group="Foliage", lift=1.3)
    for k, (path, s, o) in enumerate(((garden, 10.5, 2.4), (garden, 57.0, -2.4), (detour, 30.0, 3.0), (street, 137, -5.2), (street, 24, 5.0))):
        put(shared(props.balloons, "bunch_%d" % (k % 3), ("yellow", "red", "blue", "orange", "green")[k % 3:] + ("pink",), 20 + k % 3), *on_path(path, s, o)[:2], k, group="Foliage")


# ---------------------------------------------------------------- what the cars push around

def box_hull(name, lo, hi):
    m = Mesh(name)
    m.box("asphalt", lo, hi)
    return m


def round_hull(name, profile, sides=8):
    m = Mesh(name)
    m.lathe("asphalt", profile, sides)
    return m


def cones():
    cone, hull = shared(props.cone, "cone"), shared(round_hull, "hull_cone", [(0.17, 0.0), (0.17, 0.022), (0.03, 0.36), (0, 0.36)])

    def stand(path, s, offset):
        loose(cone, *on_path(path, s, offset, rng.uniform(0, 1.5)), mass=0.12, hull=hull, flat=(0.12, 0.12), friction=0.7, bounce=0.1)
    for s in GATES:                         # a gate closes all but the side of the line
        side = 1 if line_offset(s) > 0 else -1
        for o in np.arange(0.45, -ROAD + 0.1, -0.62):
            stand(street, s + rng.uniform(-0.06, 0.06), side * o)
    for s in np.arange(DETOUR[0][0] - 1.0, DETOUR[0][0] + 6.5, 1.25):       # leading onto the lawn
        stand(street, s, line_offset(s) + 2.0 + 0.10 * (s - DETOUR[0][0]))
    for s in np.arange(DETOUR[-1][0] - 6.0, DETOUR[-1][0] + 1.5, 1.25):
        stand(street, s, line_offset(s) + 2.0)
    for s in (street.length - 6, street.length - 4, street.length - 2):     # into the garden
        for o in (-2.6, 2.6):
            stand(street, s, o)


BALLS = [("beach_a", lambda name: props.beach_ball(name, ("plastic_red", "plastic_yellow", "plastic_blue")), 0.17, 0.05, 0.6),
         ("beach_b", lambda name: props.beach_ball(name, ("plastic_green", "plastic_white", "plastic_orange")), 0.17, 0.05, 0.6),
         ("beach_c", lambda name: props.beach_ball(name, ("plastic_pink", "plastic_violet", "plastic_yellow", "plastic_blue", "plastic_white", "plastic_red"), 0.21), 0.21, 0.07, 0.6),
         ("soccer", props.soccer_ball, 0.11, 0.18, 0.55), ("soccer_blue", lambda name: props.soccer_ball(name, "plastic_blue"), 0.11, 0.18, 0.55),
         ("tennis", lambda name: props.seamed_ball(name, "plastic_yellow", "plastic_white", 0.036, 0.12), 0.036, 0.05, 0.6),
         ("play_red", lambda name: props.seamed_ball(name, "plastic_red", "plastic_white", 0.08, 0.16), 0.08, 0.08, 0.6),
         ("play_blue", lambda name: props.seamed_ball(name, "plastic_blue", "plastic_yellow", 0.08, 0.16), 0.08, 0.08, 0.6),
         ("play_green", lambda name: props.seamed_ball(name, "plastic_green", "plastic_white", 0.10, 0.16), 0.10, 0.09, 0.6),
         ("play_violet", lambda name: props.seamed_ball(name, "plastic_violet", "plastic_pink", 0.09, 0.16), 0.09, 0.08, 0.6)]
BASKET = ("basket", lambda name: props.seamed_ball(name, "plastic_orange", "plastic_black", 0.12, 0.05, 60), 0.12, 0.25, 0.65)
placed = []                                 # (x, z, radius) of the loose things, so that they start apart


def alone(x, z, radius):
    if any(math.hypot(x - a, z - b) < radius + r + 0.02 for a, b, r in placed):
        return False
    placed.append((x, z, radius))
    return True


def balls():
    """Beside the line, all along the lap."""
    ramp_near = lambda s: any(-5.5 < s - j < 11 for j in [k for k, _, _ in STREET_JUMPS] + [161]) or DETOUR[0][0] - 3 < s < DETOUR[-1][0] + 3 or abs(s - START) < 3
    count, tries = 0, 0
    while count < 28 and tries < 6000:
        tries += 1
        if tries % 4:
            s = 8 + 15 * (tries % (street.length // 15)) + rng.normal(0, 1.3)
            o = line_offset(s) + rng.choice([-1, 1]) * rng.uniform(0.7, 2.4)
            path, limit = street, ROAD - 0.1
        else:
            s, o, path, limit = rng.uniform(8, garden.length - 8), rng.choice([-1, 1]) * rng.uniform(0.6, GARDEN_HALF - 0.15), garden, GARDEN_HALF
        if abs(o) > limit or (path is street and ramp_near(s)) or (path is garden and any(abs(s - j) < 3.2 for j, _, _ in GARDEN_JUMPS)):
            continue
        name, make, radius, mass, bounce = BALLS[int(rng.integers(len(BALLS)))]
        x, z, yaw = on_path(path, s, o)
        if alone(x, z, radius):
            loose(shared(make, "ball_" + name), x, z, rng.uniform(0, 6), mass, radius, lift=0.026 if path is garden else 0.004, bounce=bounce)
            count += 1
    basket = shared(BASKET[1], "ball_basket")
    for k, (x, z, yaw) in enumerate(hoops[:5]):             # where children shoot
        right, ahead = frame(yaw)
        x, z = np.array([x, z]) + ahead * (1.5 + 0.4 * (k % 2)) + right * (0.6 - 0.3 * k)
        if alone(x, z, 0.12):
            loose(basket, x, z, k, 0.25, 0.12, lift=0.03, bounce=0.65)
    print("%d balls" % count)


def toys():
    """Boxes, pots, figures, bins: whatever was left within reach."""
    box = shared(props.cardboard_box, "box")
    box_shape = shared(box_hull, "hull_box", (-0.275, 0, -0.225), (0.275, 0.42, 0.225))
    small = shared(props.cardboard_box, "box_small", 0.34, 0.26, 0.28)
    small_shape = shared(box_hull, "hull_box_small", (-0.17, 0, -0.14), (0.17, 0.26, 0.14))
    figure_shape = shared(round_hull, "hull_figure", [(0.10, 0), (0.10, 0.2), (0.02, 0.42), (0, 0.42)])
    pot_shape = shared(round_hull, "hull_pot", [(0.13, 0), (0.205, 0.34), (0, 0.34)])
    can_shape = shared(box_hull, "hull_can", (-0.10, 0, -0.12), (0.10, 0.28, 0.24))
    bin_shape = shared(box_hull, "hull_bin", (-0.29, 0, -0.35), (0.29, 1.05, 0.35))
    barrel_shape = shared(round_hull, "hull_barrel", [(0.30, 0), (0.24, 0.1), (0.19, 0.92), (0, 0.92)], 10)
    tricycle_shape = shared(box_hull, "hull_tricycle", (-0.20, 0, -0.33), (0.20, 0.42, 0.42))

    def leave(mesh, hull, path, s, o, turn=0.0, mass=0.3, size=0.15, **how):
        if path is garden:                  # beside the lane, however wide
            o += math.copysign(garden_half(s) - GARDEN_HALF, o)
        x, z, yaw = on_path(path, s, o, turn)
        if alone(x, z, size):
            loose(mesh, x, z, yaw, mass, hull=hull, flat=(size, size) if size else None, friction=0.6, bounce=0.1, **how)
    for k, (s, o) in enumerate(((11.2, 1.95), (11.7, 2.25), (12.2, 1.98), (33.6, -2.0), (34.1, -2.35), (34.6, -2.05), (46.2, 1.95), (46.8, 2.2))):
        coat, hat = (("plastic_blue", "plastic_red"), ("plastic_green", "plastic_orange"), ("plastic_red", "plastic_green"))[k % 3]
        leave(shared(props.garden_figure, "figure_" + coat, coat, hat), figure_shape, garden, s, o, math.pi, 0.25, 0.11)
    for k, (s, o) in enumerate(((8.6, 2.0), (8.7, -2.0), (9.15, -2.1), (57.6, 2.0), (57.6, -2.0))):
        leave(shared(props.plant_pot, "pot_%d" % (k % 3), k, ("plastic_violet", "plastic_yellow", "plastic_pink")[k % 3]), pot_shape, garden, s, o, 0, 0.35, 0.21)
    leave(shared(props.watering_can, "watering_can"), can_shape, garden, 33, 1.95, 1.0, 0.2, 0.2)
    yard_sale(leave, box, box_shape, small, small_shape, tricycle_shape)
    taken = [*(j for j, _, _ in STREET_JUMPS), 161, START, *GATES, *PARKED]
    for k, (s, side) in enumerate(sorted(mouths)):         # bins out for the morning, beside the driveway
        s += 3.5
        if k % 2 or DETOUR[0][0] - 4 < s < DETOUR[-1][0] + 4 or any(abs(s - other) < 6 for other in taken) or not kerb_is_whole(s, side, 0.2):
            continue
        for i, color in enumerate(("plastic_grey", "plastic_blue")):
            leave(shared(props.trash_bin, "bin_" + color, color), bin_shape, street, s + 0.85 * i, side * 2.8, side * -math.pi / 2, 1.8, 0.36)
        leave(small, small_shape, street, s + 1.55, side * 2.85, 0.4 * k, 0.12, 0.2)
    for s, o in ((DETOUR[0][0] + 9.5, -1.9), (DETOUR[-1][0] - 8.5, -1.7), (DETOUR[0][0] + 3.2, -0.2)):
        leave(shared(props.barrel, "barrel"), barrel_shape, street, s, o, 0, 0.8, 0.33)


def yard_sale(leave, box, box_shape, small, small_shape, tricycle_shape):
    """On the empty driveway beside the lemonade stand, and what did not fit on the tables."""
    plot = next(p for p in plots if p.side < 0 and p.s > 120 and p.car is None)
    at, _, _, centre, front = around(plot)
    for k, (u, v, turn) in enumerate(((-1.55, 3.5, math.pi / 2), (1.55, 4.3, -math.pi / 2))):
        put(props.sale_table("sale_table_%d" % k, k), *at(centre + u, front + v), plot.yaw + turn, clear=0.9)
    put(props.clothes_rail("clothes_rail"), *at(centre + 0.2, front + 2.2), plot.yaw, clear=0.7)
    put(shared(props.lawn_chair, "chair_fabric_blue", "fabric_blue"), *at(centre + 0.9, front + 3.0), plot.yaw + 0.3, clear=0.4)
    s = float(street.nearest(*(np.array(c) for c in at(centre, front + 5.5)))[1])
    on_street(props.arrow_sign("yard_sale", "sign_sale"), s - 4.2, -CURB - 0.6, math.pi + 0.2)
    for k, (d, off) in enumerate(((-0.9, -5.2), (-0.35, -5.5), (0.3, -5.1), (1.7, -2.75), (2.3, -2.9), (2.0, -2.35))):
        leave(small if k % 3 == 1 else box, small_shape if k % 3 == 1 else box_shape, street, s + d, off, k * 0.9, 0.12 if k % 3 == 1 else 0.25, 0.2 if k % 3 == 1 else 0.33)
    leave(shared(props.tricycle, "tricycle"), tricycle_shape, street, s + 1.3, -4.7, 0.9, 1.2, 0.4)


def leaves(trees):
    """Under the trees, and what the wind left along the kerbs. A few keep falling."""
    kinds = {"maple": ("leaf_red", "leaf_red", "leaf_orange"), "honey_locust": ("leaf_yellow", "leaf_yellow", "leaf_orange"), "oak": ("leaf_orange", "leaf_yellow", "leaf_orange")}
    meshes = {color: [shared(plants.fallen_leaf, "%s_%d" % (color, k), color, 50 + k, 0.085 + 0.016 * k) for k in range(3)] for color in ("leaf_red", "leaf_orange", "leaf_yellow")}
    blocked = lambda x, z: any(math.hypot(x - a, z - b) < reach for a, b, reach in obstacles)
    obstacles = [(*street.at(s, line_offset(s))[0], 3.6 if name == "pallets" else 1.4) for s, name, _ in STREET_JUMPS] + [(*street.at(STREET_JUMPS[0][0] + TWIN, line_offset(STREET_JUMPS[0][0] + TWIN))[0], 1.4)]
    obstacles += [(*street.at(161, -ROAD + 1.0)[0], 3.3), (*street.at(POOL, -8.8)[0], 3.5)] + [(*garden.at(s)[0], 3.0) for s, _, _ in GARDEN_JUMPS] + [(*street.at(s, side * GUTTER)[0], 2.4) for s, side in kerb_ramps]
    count = 0

    def lay(x, z, color, falls=0.0):
        nonlocal count
        if blocked(x, z):
            return
        distance = float(street.nearest(x, z)[0])
        if distance > WALK + 0.1 and float(garden.nearest(x, z)[0]) > GARDEN_HALF and rng.random() < 0.6:
            return                          # yards.litter covers the grass
        n = slope(x, z, 0.1) if distance < GUTTER - 0.15 or distance > CURB + 0.15 else UP
        lift = 0.010 if distance < WALK else 0.028
        scene.add("Leaves", meshes[color][int(rng.integers(3))], x, float(surface(x, z)) + lift, z, rng.uniform(0, 6.28), 1.0, n + rng.normal(0, 0.12, 3) * [1, 0, 1], "[Leaf]\nfallsFrom = %.1f" % falls)
        count += 1
    for x, z, name in trees:
        colors = kinds.get(name.split("_y")[0])
        if colors is None or (float(street.nearest(x, z)[0]) > 9 and float(garden.nearest(x, z)[0]) > 8):
            continue
        for k in range(50):
            r, a = abs(rng.normal(0, 1.9)) + 0.3, rng.uniform(0, 2 * math.pi)
            lay(x + r * math.cos(a), z + r * math.sin(a), colors[int(rng.integers(3))], rng.uniform(3.0, 5.5) if k < 2 else 0.0)
    for _ in range(2700):
        s, side = rng.uniform(0, street.length), rng.choice([-1, 1])
        x, z, _ = on_path(street, s + rng.normal(0, 0.3), side * (GUTTER - abs(rng.normal(0, 0.28)) - 0.05))
        lay(x, z, ("leaf_red", "leaf_orange", "leaf_yellow")[int(rng.integers(3))])
    print("%d leaves" % count)
