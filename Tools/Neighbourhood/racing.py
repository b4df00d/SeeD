# The race: gates, jumps, roadworks, the pool, the signs, and everything the cars can push around.
import math
import numpy as np
import garden_stairs, plants, props, sale
from gltf import Mesh, UP, look, vec
from layout import (COURSE, CURB, GARDEN_HALF, GARDEN_JUMPS, GATES, GUTTER, HOP, JUMPS, LEAP, LEAVES, ROAD, SANDBOX, START, STREET_JUMPS, TRAILER, TWIN, WALK, WALL, WORKS, Path,
                    course_checkpoints, detour, garden, garden_half, line_offset, line_turn, on_a_jump, raced, slope, street, trail, surface, walkway, way_home)
from scans import scanned
from yards import hoops, mouths
from world import add, frame, kerb_is_whole, loose, on_path, on_street, put, rng, scene, shared

BRIGHT = ("plastic_red", "plastic_yellow", "plastic_blue", "plastic_green", "plastic_orange", "plastic_pink", "plastic_violet")
PARKED = (13, 238, 329, 356)               # metres along the street of the cars at the kerb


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
    ramps = {"plywood": (shared(props.plywood_ramp, "plywood"), (0.75, 0.75)), "pallets": (shared(props.pallet_table, "pallets"), (1.2, 3.3)), "kicker": (shared(props.kicker, "kicker"), (1.3, 0.65))}
    for s, name, _ in STREET_JUMPS:
        mesh, flat = ramps[name]
        on_street(mesh, s, line_offset(s), line_turn(s), lift=0.004, flat=flat)
        if name == "plywood":               # its twin to land on
            on_street(mesh, s + TWIN, line_offset(s + TWIN), math.pi + line_turn(s + TWIN), lift=0.004, flat=flat)
    for s, name, _ in GARDEN_JUMPS:
        x, z, yaw = on_path(garden, s)
        if name == "loading_ramp":          # left at the end of the road, towards the gate of the garden
            put(shared(props.loading_ramp, "loading_ramp"), x, z, yaw, lift=0.004, flat=(0.95, 3.0))
        elif name == "kicker":
            put(ramps["kicker"][0], x, z, yaw, lift=0.022, flat=ramps["kicker"][1])
        elif name == "stairs":
            garden_stairs.build()
        elif name == "trampoline":
            put(shared(props.trampoline, "trampoline"), x, z, yaw, flat=(HOP[0] - 0.1, HOP[0] - 0.1))
            put(shared(props.lawn_ramp, "lawn_ramp"), *on_path(garden, s + (LEAP[0] + LEAP[1]) / 2), lift=0.004, flat=(1.4, 0.65))
        elif name == "sandbox":
            sandbox(x, z, yaw)              # the pool is pool.build's


def sandbox(x, z, yaw):
    """On the level, wider than the heap of its own sand cars jump from: seen on both sides of it. The lane goes around."""
    right, ahead = frame(yaw)
    floor = float(surface(x, z))
    at = lambda u, v: (x + u * right[0] + v * ahead[0], z + u * right[1] + v * ahead[1])
    put(shared(props.sandbox, "sandbox"), x, z, yaw)
    put(shared(props.sandbox_takeoff, "sandbox_takeoff"), *at(0, -props.SAND[1] - 0.10), yaw)
    castle, mould = shared(props.sand_castle, "sand_castle"), shared(props.sand_mould, "sand_mould")
    for mesh, u, v, turn, scale in ((castle, 1.50, 0.15, 0.4, 1.6), (castle, -1.50, 0.45, 1.3, 1.25), (mould, 1.65, -0.75, 0.0, 1.3), (mould, 1.25, -0.90, 0.5, 1.0), (mould, -1.60, -0.55, 0.9, 1.3), (mould, 0.45, 1.00, 0.2, 1.0)):
        px, pz = at(u, v)
        add("Detail", mesh, px, floor + props.sand_height(u, v) - 0.01, pz, yaw + turn, scale)
    hulls = {"bucket": round_hull("hull_bucket", [(0.065, 0), (0.09, 0.16), (0, 0.16)]), "spade": box_hull("hull_spade", (-0.05, 0, -0.20), (0.05, 0.03, 0.20)),
             "rake": box_hull("hull_rake", (-0.07, 0, -0.20), (0.07, 0.04, 0.20)), "star": round_hull("hull_star", [(0.075, 0), (0.075, 0.04), (0, 0.04)]),
             "truck": box_hull("hull_truck", (-0.08, 0, -0.17), (0.08, 0.17, 0.17))}
    toys = {"bucket": props.toy_bucket, "spade": props.toy_spade, "rake": props.toy_rake, "star": props.star_mould, "truck": props.toy_truck}
    for k, (toy, color, u, v, turn, mass) in enumerate((("bucket", "plastic_red", 0.12, 0.62, 0.0, 0.08), ("bucket", "plastic_blue", -1.20, -1.05, 1.0, 0.08), ("spade", "plastic_yellow", 0.20, -0.35, 0.9, 0.04),
                                                        ("spade", "plastic_green", -1.10, 1.15, 2.2, 0.04), ("rake", "plastic_blue", -0.55, 0.80, 2.3, 0.05), ("star", "plastic_orange", -0.15, -1.00, 0.3, 0.03),
                                                        ("star", "plastic_pink", 1.05, -0.75, 1.1, 0.03), ("truck", "plastic_yellow", -1.05, -0.15, 0.7, 0.25), ("bucket", "plastic_green", 0.70, -1.20, 2.0, 0.08))):
        px, pz = at(u, v)
        inside = floor + props.sand_height(u, v) + 0.012 - float(surface(px, pz))
        loose(shared(toys[toy], "toy_%s_%s" % (toy, color), color), px, pz, yaw + turn, mass, hull=hulls[toy], lift=inside, friction=0.7, bounce=0.1)


# ---------------------------------------------------------------- roadworks and signs

def roadworks():
    """A trench across the street, closed at both ends; the way on is over the trailer."""
    s0, s1 = WORKS
    fence, pipes = shared(props.barricade, "barricade"), shared(props.concrete_pipes, "pipes")
    for s, offsets, turn in ((s0 + 0.8, (0.35, -1.30, -2.85), math.pi), (s1, (2.5, 0.85, -0.85, -2.5), 0)):
        for k, o in enumerate(offsets):
            on_street(fence, s + 0.2 * (k % 2), o, turn + 0.10 * (k - 1), flat=(0.7, 0.3))
    on_street(shared(props.board_sign, "sign_closed", "sign_closed", 1.3, 0.72), s0 - 1.6, -1.9, math.pi, flat=(0.4, 0.3))
    for s, o, turn in ((2.6, -1.2, math.pi / 2 + 0.05), (5.6, -1.5, math.pi / 2 - 0.08), (17.0, 1.6, 0.1)):
        on_street(pipes, s0 + s, o, turn, flat=(0.7, 0.6))
    on_street(shared(props.gravel_heap, "gravel_heap", 3), s0 + 9.0, -1.2, flat=(0.8, 0.8))
    on_street(shared(props.gravel_heap, "sand_heap", 4, 1.1, 0.6, "dirt"), s0 + 12.5, 1.2, flat=(0.8, 0.8))
    for s, o in ((1.3, 0.9), (s1 - s0 - 1.5, -0.3), (s1 - s0 - 3.0, 0.5)):
        on_street(scanned("drum", props.barrel, "barrel"), s0 + s, o)
    for name, s, o, turn, scale, flat in (("rubble", 11.0, 1.6, 0.4, 0.45, (0.7, 0.7)), ("cable_reel", 6.2, 1.9, 0.6, 1.0, None), ("cement_bags", 8.2, 2.3, 1.2, 1.0, None), ("wheelbarrow", 14.4, -0.4, 2.2, 1.0, (0.3, 0.5)),
                                          ("toolbox", 7.6, 1.2, 0.3, 1.0, None), ("rubble_bucket", 12.9, 0.1, 0.0, 1.0, None), ("jersey_barrier", s1 - s0 + 1.6, -1.7, 0.10, 1.0, (0.8, 0.2)), ("jersey_barrier", s1 - s0 + 1.8, 1.7, -0.08, 1.0, (0.8, 0.2))):
        if scanned(name):
            on_street(scanned(name), s0 + s, o, turn, scale=scale, flat=flat)
    for s in (LEAVES - 16.0, LEAVES - 8.0):
        on_street(shared(props.board_sign, "sign_detour", "sign_detour", 1.2, 0.42), s, -CURB - 0.7, math.pi, flat=(0.4, 0.3))


def signs():
    for s, side in ((START, 1), (START, -1)):
        on_street(shared(props.balloons, "balloons_%d" % side, ("red", "yellow", "blue", "green", "pink", "orange")[::side], 3 + side), s, side * (CURB + 0.75), group="Foliage", lift=1.3)
    for k, (path, s, o) in enumerate(((garden, WALL - 5.5, 2.6), (garden, garden.length - 11.0, -2.4), (detour, 12.0, 2.3), (street, 137, -5.2), (street, 24, 5.0))):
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


def chicane():
    """Rows of straw bales, each from one kerb to past the middle of the street, in turn from both sides."""
    bales = [shared(props.straw_bale, "straw_bale_%d" % k, k) for k in range(3)]
    for s in GATES:
        side = 1 if line_offset(s) > 0 else -1
        for k, o in enumerate(np.arange(0.35, -GUTTER + 0.3, -0.94)):
            on_street(bales[k % 3], s + rng.uniform(-0.05, 0.05), side * o, math.pi * (k % 2) + rng.uniform(-0.06, 0.06), clear=0.4)


def cones():
    cone, hull = shared(props.cone, "cone"), shared(round_hull, "hull_cone", [(0.17, 0.0), (0.17, 0.022), (0.03, 0.36), (0, 0.36)])

    def stand(path, s, offset):
        loose(cone, *on_path(path, s, offset, rng.uniform(0, 1.5)), mass=0.12, hull=hull, flat=(0.12, 0.12), friction=0.7, bounce=0.1)
    for s in np.arange(0.5, 7.5, 1.2):      # towards the drive, and back on the road after it
        stand(detour, s, 1.45)
        stand(detour, detour.length - s, 1.45)
    for s in np.arange(34.0, 41.0, 1.2):    # its outside, back to the road
        stand(detour, s, -1.45)
    for s in np.arange(0.5, TRAILER - 3.0, 1.2):        # towards the trailer
        for o in (-1.35, 1.35):
            stand(garden, s, o)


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
    count, tries = 0, 0
    while count < 7 and tries < 6000:
        tries += 1
        if tries % 4:
            s = rng.uniform(8, street.length)
            o = line_offset(s) + rng.choice([-1, 1]) * rng.uniform(0.7, 2.4)
            path, limit = street, ROAD - 0.1
        else:
            s, o, path, limit = rng.uniform(18, garden.length - 8), rng.choice([-1, 1]) * rng.uniform(0.6, GARDEN_HALF - 0.15), garden, GARDEN_HALF
        if abs(o) > limit or on_a_jump(path, s, 5.0, 7.0) or path is street and (abs(s - START) < 3 or not raced(s)):
            continue
        name, make, radius, mass, bounce = BALLS[int(rng.integers(len(BALLS)))]
        x, z, yaw = on_path(path, s, o)
        if alone(x, z, radius):
            loose(shared(make, "ball_" + name), x, z, rng.uniform(0, 6), mass, radius, lift=0.026 if path is garden else 0.004, bounce=bounce)
            count += 1
    basket = shared(BASKET[1], "ball_basket")
    for k, (x, z, yaw) in enumerate(hoops[:1]):             # where children shoot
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
    can_shape = shared(box_hull, "hull_can", (-0.10, 0, -0.12), (0.10, 0.28, 0.24))

    def leave(mesh, path, s, o, turn=0.0, size=0.15, hull=None, mass=0.3):
        """With a hull to hit, the cars push it around. Without one it is too large for that, and stands still."""
        if path is garden:                  # beside the lane, however wide
            o += math.copysign(garden_half(s) - GARDEN_HALF, o)
        x, z, yaw = on_path(path, s, o, turn)
        if not alone(x, z, size):
            return
        if hull:
            loose(mesh, x, z, yaw, mass, hull=hull, flat=(size, size), friction=0.6, bounce=0.1)
        else:
            put(mesh, x, z, yaw, flat=(size, size))
    for k, (s, o) in enumerate(((SANDBOX + 12.0, 1.95), (SANDBOX + 12.5, 2.25), (SANDBOX + 13.0, 1.98), (WALL + 68.3, 2.0), (WALL + 68.9, 2.3))):
        coat, hat = (("plastic_blue", "plastic_red"), ("plastic_green", "plastic_orange"), ("plastic_red", "plastic_green"))[k % 3]
        leave(shared(props.garden_figure, "figure_" + coat, coat, hat), garden, s, o, math.pi, 0.11, figure_shape, 0.25)
    for k, (path, s, o) in enumerate(((garden, WALL + 52.0, 2.0), (garden, WALL + 52.0, -2.0), (garden, WALL + 52.5, -2.1), (walkway, 3.2, 2.05), (walkway, 3.2, -2.05))):       # one on each side of where the gravel starts
        leave(shared(props.plant_pot, "pot_%d" % (k % 3), k, ("plastic_violet", "plastic_yellow", "plastic_pink")[k % 3]), path, s, o, 0, 0.21)
    leave(shared(props.watering_can, "watering_can"), way_home, 12.5, -1.95, 1.0, 0.2, can_shape, 0.2)
    sale.boxes(leave, box, box_shape, small, small_shape)
    taken = [*(j for j, _, _ in STREET_JUMPS), START, *GATES, *PARKED]
    for k, (s, side) in enumerate(sorted(mouths)):         # bins out for the morning, beside the driveway
        s += 3.5
        if k % 2 or not raced(s) or any(abs(s - other) < 6 for other in taken) or not kerb_is_whole(s, side, 0.2):
            continue
        for i, color in enumerate(("plastic_grey", "plastic_blue")):
            leave(shared(props.trash_bin, "bin_" + color, color), street, s + 0.85 * i, side * 2.8, side * -math.pi / 2, 0.36)
        leave(small, street, s + 1.55, side * 2.85, 0.4 * k, 0.2, small_shape, 0.12)
    for s, o in ((WORKS[0] + 7.5, 1.0), (WORKS[0] + 14.5, -1.7), (WORKS[1] - 5.0, -2.0)):
        leave(scanned("drum", props.barrel, "barrel"), street, s, o, 0, 0.33)


def leaves(trees):
    """Under the trees, and what the wind left along the kerbs. A few keep falling."""
    kinds = {"maple": ("leaf_red", "leaf_red", "leaf_orange"), "honey_locust": ("leaf_yellow", "leaf_yellow", "leaf_orange"), "oak": ("leaf_orange", "leaf_yellow", "leaf_orange")}
    meshes = {color: [shared(plants.fallen_leaf, "%s_%d" % (color, k), color, 50 + k, 0.085 + 0.016 * k) for k in range(3)] for color in ("leaf_red", "leaf_orange", "leaf_yellow")}
    blocked = lambda x, z: any(math.hypot(x - a, z - b) < reach for a, b, reach in obstacles)
    obstacles = [(*path.at(at + d, offset)[0], 1.6) for path, at, offset, start, end in JUMPS for d in np.arange(start, end + 1, 1.0)]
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
