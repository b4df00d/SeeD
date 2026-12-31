# The closed back garden on the hill: cars jump from its terrace, over a pool that stands on a level deck, down to the stairs and the lawn below.
import math
import numpy as np
import colliders, props
from gltf import Mesh, UP, vec
from layout import DECK, DROP, GARDEN_HALF, KICK, POOL, POOL_LONG, Terrace, WALL, WAY_OUT, garden, height, pool_terraces
from world import add, frame, ground, off_the_street, on_path, put, rng, scene, shared, unseen, loose
from yards import dry_stone, fence, fence_boards, along_street

RAMP_HALF = 2.00                            # the boards laid over the middle of the stairs
STEPS = 6
TIMBER = 4.40                               # half the width of the timber in the wall, behind the deck; dry stone beyond


def build():
    terrace = pool_terraces[0]
    place = lambda mesh, u, v, up, yaw=0.0, group="Detail": scene.add(group, mesh, *at(terrace, u, v, up), terrace.yaw + yaw)
    ground.taken |= ground.rectangle(terrace.x, terrace.z, terrace.yaw, -DECK[3] - 0.2, DECK[3] + 0.2, KICK[0] - 0.2, DECK[2] + 0.3)
    wall(terrace)
    under = lambda u, v: float(height(*terrace.world(u, v))) - terrace.level
    place(deck("pool_deck", terrace.top, under), 0, 0, 0)
    start, flat, end, half = DECK
    for felt in (colliders.deck("collider_pool_deck", (start, 0, flat, half), terrace.top), colliders.stairs("collider_pool_stairs", flat, end, RAMP_HALF, terrace.top, treads(terrace.top))):
        unseen.add("Colliders", felt, terrace.x, terrace.level, terrace.z, terrace.yaw)
    add("Detail", shared(inflatable_pool, "inflatable_pool"), *at(terrace, 0, POOL[0], 0), terrace.yaw)
    add("Detail", shared(props.pool_takeoff, "pool_takeoff"), *at(terrace, 0, (KICK[0] + KICK[1]) / 2, DROP + 0.004), terrace.yaw)
    place(shared(ladder, "pool_ladder"), POOL_LONG + POOL[1] + 0.02, POOL[0], 0, math.pi / 2, "Solid")
    ball = shared(props.beach_ball, "ball_pool", ("plastic_yellow", "plastic_white", "plastic_orange"), 0.12)
    for u, v in ((-2.7, 2.5), (0.6, 3.6)):
        x, y, z = at(terrace, u, v, POOL[2])
        loose(ball, x, z, u, 0.04, 0.12, lift=y - float(terrace.level) - 0.02)
    hull = Mesh("hull_flamingo")
    hull.lathe("asphalt", [(0.36, 0.0), (0.50, 0.15), (0.12, 1.24), (0, 1.24)], 10)
    x, z = terrace.world(2.45, POOL[0])     # beside the flight, tall enough to be seen from the gate
    loose(shared(props.flamingo, "flamingo"), x, z, terrace.yaw + math.pi - 0.6, 0.3, hull=hull, lift=POOL[2] - 0.20)
    enclosure()
    furniture(terrace)


def at(terrace, u, v, up):
    x, z = terrace.world(u, v)
    return x, terrace.level + up, z


# ---------------------------------------------------------------- the wall that holds the terrace

def wall(terrace):
    """Timber between posts behind the deck, dry stone on both sides until the ground meets."""
    m, stones = Mesh("pool_wall"), Mesh("pool_wall_wings")
    rows = math.ceil((DROP + 0.35) / 0.2)
    for k in range(rows):
        y = DROP - 0.2 * (k + 1)
        joints = [-TIMBER, *(np.arange(-TIMBER + (1.1 if k % 2 else 1.9), TIMBER - 0.4, 1.9)), TIMBER]
        for a, b in zip(joints, joints[1:]):
            m.box("wood_dark" if (k + int(4 * a)) % 3 else "wood_grey", (a + 0.004, y + 0.003, -0.16 + 0.004 * (k % 3)), (b - 0.004, y + 0.197, 0.0 - 0.005 * (k % 2)), grain=(1, 0, 0))
    for u in np.linspace(-TIMBER + 0.08, TIMBER - 0.08, 6):
        m.box("wood_grey", (u - 0.07, -1.1, 0.0), (u + 0.07, DROP + 0.02, 0.13), grain=(0, 1, 0))
        m.box("steel_worn", (u - 0.02, DROP - 0.16, 0.13), (u + 0.02, DROP - 0.12, 0.138))
    for a, b in zip(np.linspace(-TIMBER, TIMBER, 4), np.linspace(-TIMBER, TIMBER, 4)[1:]):       # its cap, over the edge of the lawn
        m.box("wood_grey", (a + 0.004, DROP - 0.01, -0.42), (b - 0.004, DROP + 0.028, 0.05), grain=(1, 0, 0))
    scene.add("Solid", m, terrace.x, terrace.level, terrace.z, terrace.yaw)
    for side in (-1, 1):
        u = np.arange(TIMBER + 0.05, Terrace.WIDE + Terrace.WINGS, 0.2) * side
        dry_stone(stones, np.stack(terrace.world(u, np.full(len(u), -0.17)), 1))
    scene.spread("Solid", stones)


# ---------------------------------------------------------------- the deck and its stairs

def treads(top):
    """The stairs, never above the ramp between them: (x0, x1, height, z0, z1)."""
    (_, flat, end, half), run = DECK, (DECK[2] - DECK[1]) / STEPS
    for side in (-1, 1):
        x0, x1 = sorted((side * RAMP_HALF, side * half))
        for k in range(STEPS):
            z1 = flat + run * (k + 1)
            yield x0, x1, float(top(side * half, z1)) + 0.004, z1 - run, z1


def deck(name, top, under):
    """Level boards on posts, then stairs on both sides of a ramp of boards. top, under: heights at (x, z)."""
    m, (start, flat, end, half) = Mesh(name), DECK
    level = lambda x, z: float(top(x, z))

    def board(x0, x1, z0, z1, material="wood_grey", thick=0.035):
        p = [vec(x, level(x, z), z) for x, z in ((x0, z1), (x1, z1), (x1, z0), (x0, z0))]
        low = [q - vec(0, thick, 0) for q in p]
        m.face(material, p, grain=(1, 0, 0))
        for i in range(4):
            j = (i + 1) % 4
            m.face(material, [low[i], low[j], p[j], p[i]], grain=(1, 0, 0) if i % 2 == 0 else (0, 0, 1))
    for k, z in enumerate(np.arange(start + 0.14, flat - 0.05, 0.145)):
        cut = -half + 2 * half * (0.33 + 0.17 * (k % 3))
        for a, b in ((-half, cut - 0.002), (cut + 0.002, half)):
            board(a, b, z + 0.003, min(z + 0.140, flat))
    for z in np.arange(flat, end - 0.03, 0.145):
        board(-RAMP_HALF, RAMP_HALF, z + 0.003, min(z + 0.140, end))
    for x0, x1, y, z0, z1 in treads(top):
        for i in range(6):
            m.box("wood_grey", (x0 + 0.03, y - 0.035, z0 + (z1 - z0) * i / 6 + 0.003), (x1, y, z0 + (z1 - z0) * (i + 1) / 6 - 0.003), grain=(1, 0, 0))
        m.box("wood_dark", (x0 + 0.03, y - 0.035, z0 + 0.004), (x1, level((x0 + x1) / 2, z0) - 0.03, z0 + 0.026), grain=(1, 0, 0))      # the riser behind it
    for side in (-1, 1):
        for x in (side * (RAMP_HALF + 0.02), side * (half - 0.02)):       # the beams that carry them
            for z0, z1 in zip(np.linspace(flat, end, 9), np.linspace(flat, end, 9)[1:]):
                m.beam("wood_dark", (x, level(x, z0) - 0.17, z0), (x, level(x, z1) - 0.17, z1), 0.04, 0.24)
    for x in np.linspace(-half + 0.06, half - 0.06, 5):     # joists, and posts wherever the ground is far enough below
        m.box("wood_dark", (x - 0.022, -0.20, start + 0.14), (x + 0.022, -0.036, flat), grain=(0, 0, 1))
        for z in (1.4, 2.8, flat - 0.10):
            if under(x, z) < -0.22:
                m.box("wood_dark", (x - 0.055, under(x, z) - 0.25, z - 0.055), (x + 0.055, -0.20, z + 0.055), grain=(0, 1, 0))
                m.cylinder("concrete", (x, under(x, z) - 0.12, z), 0.13, 0.16, 14)
    m.box("wood_dark", (-half, -0.22, flat - 0.045), (half, -0.036, flat - 0.005), grain=(1, 0, 0))
    for side in (-1, 1):
        x = side * (half + 0.045)
        m.box("wood_dark", (side * half - 0.02, -0.22, start + 0.14), (side * half + 0.02, -0.036, flat), grain=(0, 0, 1))
        stops = np.concatenate([[start + 0.14], np.linspace(flat, end, 5)])
        rail = [vec(x, level(side * half, z) + 0.05, z) for z in stops]
        for a, b in zip(rail, rail[1:]):    # keeps the wheels on the boards
            m.beam("paint_white", a, b, 0.05, 0.10)
    return m


# ---------------------------------------------------------------- the pool

def inflatable_pool(name):
    """A ring of air that floats up as the pool fills, and a skin that bulges under it."""
    m, (_, radius, high) = Mesh(name), POOL
    ring, sides = 0.115, 64
    top = high - ring
    m.lathe("pool_skin", [(radius - 0.10, 0.0), (radius - 0.02, 0.08 * high), (radius + 0.045, 0.29 * high), (radius + 0.05, 0.47 * high), (radius - 0.02, 0.68 * high), (radius - 0.10, top - 0.05)], sides)
    m.lathe("pool_ring", [(radius - 0.115 + ring * math.sin(a), top - ring * math.cos(a)) for a in np.linspace(0.15, 2 * math.pi - 0.15, 17)], sides)
    m.lathe("pool_skin", [(radius - 0.19, top - 0.02), (radius - 0.20, top - 0.16)], sides)
    for k in range(12):                     # the straps that hold the ring to the skin
        a = (k + 0.5) * math.pi / 6
        with m.at((radius - 0.01) * math.cos(a), 0, (radius - 0.01) * math.sin(a), yaw=math.pi / 2 - a):
            m.box("plastic_white", (-0.035, top - 0.13, -0.03), (0.035, top - 0.02, 0.012))
    m.lengthen(POOL_LONG)
    turn, spread = -np.linspace(0, 2 * math.pi, 96, endpoint=False), np.linspace(1, 0.004, 30)
    waves = lambda x, z: 0.006 * np.sin(7.1 * x + 2.0 * np.sin(1.9 * z)) + 0.005 * np.sin(8.3 * z - 1.7 * np.sin(2.3 * x)) + 0.003 * np.sin(15 * x + 13 * z)
    long = (radius - 0.185) * np.cos(turn)
    X, Z = np.outer(spread, long + POOL_LONG * np.clip(long / 0.12, -1, 1)), np.outer(spread, np.sin(turn) * (radius - 0.185))
    m.grid("pool_water", np.stack([X, water() + waves(X, Z), Z], 2), closed=True)
    m.tube("plastic_white", [(0.1, 0.30, radius + 0.03), (0.1, 0.30, radius + 0.16), (0.3, 0.10, radius + 0.28), (0.9, 0.03, radius + 0.20)], 0.019, 10)      # to the filter
    m.lathe_at("plastic_white", (1.05, 0, radius + 0.12), [(0.12, 0), (0.12, 0.26), (0.10, 0.30), (0, 0.31)], 20)
    with m.at(-1.2, water() + 0.03, 0.30):  # a swimming ring left in it
        m.lathe("plastic_pink", [(0.30 + 0.085 * math.sin(a), -0.085 * math.cos(a) + 0.02) for a in np.linspace(0, 2 * math.pi, 15)], 28)
    return m


def water():
    return POOL[2] - 0.13


def ladder(name):
    """Two steps and two rails beside the ring, towards +Z."""
    m = Mesh(name)
    for s in (-1, 1):
        m.tube("plastic_white", [(s * 0.24, 0, 0.52), (s * 0.24, 0.80, 0.22), (s * 0.24, 1.22, 0.12), (s * 0.24, 1.26, 0.0), (s * 0.24, 1.20, -0.10)], 0.020, 10)
    for y, z in ((0.22, 0.43), (0.46, 0.34), (0.70, 0.25)):
        m.box("plastic_blue", (-0.24, y - 0.015, z - 0.07), (0.24, y + 0.015, z + 0.07))
    return m


# ---------------------------------------------------------------- what closes the garden, and what is in it

def enclosure():
    """Boards along the sidewalk and between the neighbours, a gate at each end of the lane."""
    boards, side = fence_boards(), along_street(263.0, 325.0, 7.25, 2.4)
    entrance, way_out = off_the_street(garden, 0.0)[0] + 0.75, WAY_OUT
    right, left = (garden.at(way_out, o)[0] for o in (-5.0, 5.0))
    fence(side, boards, 2.4)
    fence([side[-1], right, left, (6.5, -29.0), (12.5, -26.5), (21.0, -28.5)], boards, 2.4)
    for s in (entrance, way_out):
        gateway(s)


def gateway(s):
    """Two posts and two leaves, open the way the cars go."""
    leaf, post, clear = shared(gate_leaf, "gate_leaf"), shared(gate_post, "gate_post"), GARDEN_HALF + 0.6
    for side in (-1, 1):
        x, z, yaw = on_path(garden, s, side * clear)
        put(post, x, z, yaw, clear=0.2)
        put(leaf, x, z, yaw - math.pi / 2 + side * 0.30, clear=0.2)         # +X of the leaf goes along the lane
        for d in np.arange(0.2, 1.7, 0.2):
            ground.take(*on_path(garden, s + d, side * (clear + 0.3 * d))[:2], 0.15)


def gate_post(name):
    m = Mesh(name)
    m.box("wood_grey", (-0.07, -0.4, -0.07), (0.07, 1.95, 0.07), grain=(0, 1, 0))
    m.box("wood_dark", (-0.09, 1.95, -0.09), (0.09, 1.985, 0.09))
    return m


def gate_leaf(name, width=1.65, height=1.7):
    """Boards on a braced frame, hinged at the origin."""
    m = Mesh(name)
    n = round(width / 0.14)
    for k in range(n):
        a = 0.09 + k * width / n
        m.box("wood_grey" if k % 4 else "wood", (a + 0.003, 0.07 + 0.006 * (k % 3), 0.0), (a + width / n - 0.003, height - 0.012 * (k % 2), 0.018), grain=(0, 1, 0))
    for y in (0.25, height - 0.25):
        m.box("wood_dark", (0.09, y - 0.045, -0.032), (0.09 + width, y + 0.045, 0.0), grain=(1, 0, 0))
        m.box("iron", (0.02, y - 0.02, 0.018), (0.45, y + 0.02, 0.024))
    m.beam("wood_dark", (0.14, 0.29, -0.016), (0.04 + width, height - 0.29, -0.016), 0.030, 0.085)
    return m


def parasol(name):
    m = Mesh(name)
    m.lathe("concrete", [(0.24, 0), (0.24, 0.05), (0.05, 0.09), (0.03, 0.3)], 20)
    m.tube("paint_white", [(0, 0.05, 0), (0, 2.35, 0)], 0.019, 10)
    for k in range(8):
        a, b = k * math.pi / 4, (k + 1) * math.pi / 4
        rim = [vec(1.25 * math.cos(t), 1.93 + 0.03 * math.cos(4 * (t - a)), 1.25 * math.sin(t)) for t in (b, a)]
        m.face("cloth_red" if k % 2 else "linen", [vec(0, 2.36, 0), *rim])
        m.tube("steel", [(0, 2.33, 0), rim[1] - UP * 0.012], 0.006, 5)
    return m


def furniture(terrace):
    """A table in the shade, chairs that look at the jump, lamps over it all."""
    def stand(mesh, u, v, yaw=0.0, room=0.6, **how):
        x, z = terrace.world(u, v)
        if ground.free(x, z, room):
            put(mesh, x, z, terrace.yaw + yaw, clear=room, **how)
        else:
            print("no room for %s in the pool's garden" % mesh.name)
    stand(shared(props.picnic_table, "picnic_table"), 4.2, -5.2, 0.3, 1.0)
    stand(shared(parasol, "parasol"), 5.9, -5.4, 0.0, 0.5)
    stand(shared(props.adirondack_chair, "adirondack_chair"), 5.6, 4.4, -1.9, 0.5, flat=(0.3, 0.35))
    stand(shared(props.adirondack_chair, "adirondack_chair"), 5.8, 5.8, -1.7, 0.5, flat=(0.3, 0.35))
    stand(shared(props.lawn_chair, "chair_fabric_red", "fabric_red"), -5.4, 6.4, 1.6, 0.45)
    stand(shared(props.lawn_chair, "chair_fabric_blue", "fabric_blue"), -5.3, 7.6, 1.4, 0.45)
    lights, posts = Mesh("pool_lights"), []
    for k, v in enumerate((-9.5, -5.5, -0.8, 6.0, 11.5)):
        u = (4.8, -4.8)[k % 2]
        x, z = terrace.world(u, v)
        y = float(height(x, z))
        lights.tube("wood_dark", [(x, y - 0.2, z), (x, y + 3.1, z)], 0.04, 10, grain=True)
        posts.append(vec(x, y + 3.05, z))
        ground.take(x, z, 0.2)
    for a, b in zip(posts, posts[1:]):
        props.string_lights(lights, a, b)
    scene.add("Foliage", lights)
