# The yard sale: furniture closes the road, the cars go round by the drive of the house, between what is for sale.
import math
import numpy as np
import props
from gltf import Mesh
from layout import CURB, SALE, detour, detour_half, street
from world import on_path, on_street, put, shared
from scans import scanned
from yards import around

plots = []                                  # yards.plan's


def plot_of_the_sale():
    return next(p for p in plots if p.side < 0 and p.s > 120 and p.car is None)


# ---------------------------------------------------------------- the furniture

def cushion(m, material, lo, hi, puff=0.35):
    """A stuffed block: rounded everywhere, fuller in the middle."""
    lo, hi = np.array(lo, float), np.array(hi, float)
    middle, half = (lo + hi) / 2, (hi - lo) / 2
    soft = lambda v: np.sign(v) * np.abs(v) ** puff
    a, rows = -np.linspace(0, 2 * math.pi, 32, endpoint=False), []
    for lat in np.linspace(-math.pi / 2, math.pi / 2, 13):
        flat = max(math.cos(lat), 0.0) ** puff
        rows.append(np.stack([middle[0] + half[0] * soft(np.cos(a)) * flat, np.full(len(a), middle[1] + half[1] * soft(math.sin(lat))), middle[2] + half[2] * soft(np.sin(a)) * flat], 1))
    m.grid(material, rows, closed=True)


def couch(name, material, seats=3):
    """Sat on for twenty years. It looks towards +Z."""
    m, w = Mesh(name), 0.31 * seats
    m.box("wood_dark", (-w - 0.10, 0.09, -0.36), (w + 0.10, 0.15, 0.36))
    for x in (-w - 0.04, w + 0.04):
        for z in (-0.32, 0.32):
            m.cylinder("wood_dark", (x, 0, z), 0.020, 0.10, 10, 0.028)
    cushion(m, material, (-w - 0.02, 0.13, -0.38), (w + 0.02, 0.30, 0.38), 0.12)
    for k in range(seats):
        x, sag = -w + 0.62 * k, 0.012 * (k % 2)
        cushion(m, material, (x + 0.004, 0.28 - sag, -0.20), (x + 0.616, 0.46 - sag, 0.41), 0.30)
        with m.at(0, 0.44, -0.26, pitch=-0.20):
            cushion(m, material, (x + 0.006, 0.0, -0.10), (x + 0.614, 0.46, 0.11), 0.33)
    with m.at(0, 0.14, -0.36, pitch=-0.16):
        cushion(m, material, (-w - 0.02, 0.0, -0.09), (w + 0.02, 0.68, 0.06), 0.15)
    for s in (-1, 1):
        a, b = sorted((s * w, s * (w + 0.19)))
        cushion(m, material, (a, 0.12, -0.40), (b, 0.62, 0.42), 0.22)
    if seats > 1:
        with m.at(-w + 0.24, 0.45, 0.0, yaw=0.5, pitch=-0.5):
            cushion(m, "sofa_mustard", (-0.19, 0.0, -0.06), (0.19, 0.36, 0.06), 0.5)
    props.flat_sign(m, "sign_price", -0.13, 0.13, 0.17, 0.295, 0.40, "cardboard")
    return m


def dresser(name):
    """Three rows of drawers, one left open."""
    m = Mesh(name)
    m.box("wood_trim", (-0.55, 0.10, -0.24), (0.55, 0.88, 0.22), grain=(1, 0, 0))
    m.box("wood_trim", (-0.58, 0.88, -0.25), (0.58, 0.915, 0.25), grain=(1, 0, 0))
    for x in (-0.50, 0.50):
        for z in (-0.20, 0.18):
            m.cylinder("wood_dark", (x, 0, z), 0.018, 0.11, 10, 0.028)
    for row, y in enumerate((0.13, 0.38, 0.63)):
        for k, (a, b) in enumerate(((-0.53, -0.006), (0.006, 0.53))):
            out = 0.20 if (row, k) == (2, 1) else 0.0
            m.box("wood_trim", (a, y, 0.20 + out), (b, y + 0.235, 0.238 + out), grain=(1, 0, 0))
            if out:
                m.box("wood", (a + 0.02, y + 0.02, 0.0), (b - 0.02, y + 0.03, 0.20 + out))
                for x in (a + 0.02, b - 0.032):
                    m.box("wood", (x, y + 0.02, 0.0), (x + 0.012, y + 0.19, 0.20 + out), grain=(0, 0, 1))
                cushion(m, "seat_blue", (a + 0.06, y + 0.06, 0.24), (b - 0.10, y + 0.25, 0.39))
            for x in (a + 0.13, b - 0.13):
                m.sphere("brass", (x, y + 0.12, 0.252 + out), 0.017, 10)
    m.lathe_at("terracotta", (-0.32, 0.915, 0.0), [(0.05, 0), (0.085, 0.09), (0.06, 0.20), (0.035, 0.24), (0.05, 0.27), (0.038, 0.265)], 18)
    return m


def bookcase(name):
    m, rng = Mesh(name), np.random.default_rng(3)
    colors = ("plastic_red", "plastic_blue", "plastic_green", "suitcase", "seat_tan", "seat_blue", "linen_yellow")
    for x in (-0.42, 0.40):
        m.box("wood_dark", (x, 0, -0.14), (x + 0.022, 1.55, 0.14), grain=(0, 1, 0))
    m.box("wood_dark", (-0.40, 0.05, -0.14), (0.40, 1.55, -0.13), grain=(0, 1, 0))
    for y in (0.06, 0.44, 0.82, 1.18, 1.53):
        m.box("wood_dark", (-0.40, y, -0.13), (0.40, y + 0.022, 0.14), grain=(1, 0, 0))
    for k, y in enumerate((0.082, 0.462, 0.842)):
        x, stop = -0.39, 0.38 - 0.25 * k
        while x < stop:
            w, h = rng.uniform(0.018, 0.05), rng.uniform(0.19, 0.29)
            m.box(colors[int(rng.integers(7))], (x, y, -0.11), (x + w - 0.002, y + h, rng.uniform(0.04, 0.09)))
            x += w
    return m


def floor_lamp(name):
    m = Mesh(name)
    m.lathe("brass", [(0.15, 0), (0.145, 0.02), (0.03, 0.045), (0.013, 0.07), (0.013, 1.42), (0, 1.43)], 20)
    m.lathe("linen", [(0.23, 1.30), (0.145, 1.60)], 28)
    m.tube("rubber", [(0.14, 0.012, 0), (0.30, 0.006, 0.10), (0.42, 0.006, 0.02), (0.36, 0.006, -0.12), (0.52, 0.006, -0.18)], 0.004, 6)
    return m


def old_television(name):
    """On four splayed legs, its aerial up."""
    m = Mesh(name)
    m.box("wood_trim", (-0.42, 0.30, -0.22), (0.42, 0.84, 0.20), grain=(1, 0, 0))
    for s in (-1, 1):
        for z in (-1, 1):
            m.tube("wood_dark", [(s * 0.34, 0.31, z * 0.15), (s * 0.40, 0, z * 0.20)], (0.020, 0.012), 10)
    cushion(m, "glass", (-0.37, 0.36, 0.13), (0.19, 0.79, 0.222), 0.22)
    m.box("grille", (0.23, 0.36, 0.20), (0.38, 0.58, 0.203))
    for y in (0.64, 0.74):
        with m.at(0.305, y, 0.20, pitch=math.pi / 2):
            m.cylinder("brass", (0, 0, 0), 0.032, 0.024, 16)
    for s in (-1, 1):
        m.tube("steel", [(0, 0.84, -0.05), (s * 0.30, 1.26, -0.08)], 0.003, 5)
    m.sphere("plastic_black", (0, 0.845, -0.05), (0.05, 0.03, 0.05), 12)
    return m


def coffee_table(name):
    m = Mesh(name)
    m.box("wood_trim", (-0.55, 0.38, -0.28), (0.55, 0.415, 0.28), grain=(1, 0, 0))
    for x in (-0.46, 0.46):
        for z in (-0.20, 0.20):
            m.tube("wood_dark", [(x, 0.38, z), (x * 1.08, 0, z * 1.15)], (0.022, 0.014), 10)
    for k in range(5):
        with m.at(-0.28, 0.415 + 0.012 * k, 0.02, yaw=0.12 * math.sin(3 * k)):
            m.box(("plastic_white", "plastic_yellow", "plastic_red")[k % 3], (-0.105, 0, -0.14), (0.105, 0.011, 0.14))
    m.lathe_at("plastic_white", (0.25, 0.415, 0.0), [(0.05, 0), (0.12, 0.05), (0.125, 0.055), (0.05, 0.012)], 20)
    return m


def rolled_rug(name, length=2.0):
    m = Mesh(name)
    turns = np.linspace(0, 5 * math.pi, 90)
    r = 0.045 + 0.0062 * turns
    spiral = np.stack([r * np.cos(turns), 0.143 + r * np.sin(turns)], 1)
    for a, b, material in ((-1.0, -0.93, "linen"), (-0.93, -0.70, "rug_red"), (-0.70, -0.62, "linen_yellow"), (-0.62, 0.62, "rug_red"), (0.62, 0.70, "linen_yellow"), (0.70, 0.93, "rug_red"), (0.93, 1.0, "linen")):
        m.grid(material, [[(x * length / 2, y, z) for z, y in spiral[::-1]] for x in (a, b)])
    for x in (-0.5, 0.5):
        m.tube("straw", [(x, 0.143 + 0.148 * math.sin(t), 0.148 * math.cos(t)) for t in np.linspace(0, 2 * math.pi, 25)], 0.006, 6)
    return m


def mattress(name):
    """Leaning on its headboard."""
    m = Mesh(name)
    m.box("wood_trim", (-0.72, 0.0, -0.20), (0.72, 1.02, -0.155), grain=(1, 0, 0))
    for x in (-0.72, 0.66):
        m.box("wood_dark", (x, 0, -0.215), (x + 0.06, 1.12, -0.14), grain=(0, 1, 0))
    m.beam("wood_dark", (-0.5, 0.75, -0.21), (-0.5, 0.02, -0.62), 0.04)
    m.beam("wood_dark", (0.5, 0.75, -0.21), (0.5, 0.02, -0.62), 0.04)
    with m.at(0, 0.02, 0.05, pitch=-0.13):
        cushion(m, "mattress", (-0.68, 0.0, -0.09), (0.68, 1.35, 0.10), 0.14)
        for x in np.linspace(-0.55, 0.55, 5):
            for y in np.linspace(0.15, 1.2, 6):
                m.sphere("cloth_blue", (x, y, 0.099), (0.014, 0.014, 0.006), 8)
    return m


def dining_chair(name):
    m = Mesh(name)
    for x in (-0.19, 0.19):
        m.tube("wood_trim", [(x, 0.44, 0.18), (x * 1.08, 0, 0.21)], 0.016, 8)
        m.tube("wood_trim", [(x * 1.05, 0, -0.23), (x, 0.44, -0.18), (x * 0.95, 0.95, -0.26)], 0.017, 8)
        m.tube("wood_trim", [(x * 1.04, 0.20, 0.195), (x * 1.03, 0.20, -0.205)], 0.010, 8)
    cushion(m, "sofa_red", (-0.22, 0.42, -0.21), (0.22, 0.48, 0.22), 0.25)
    for y in (0.62, 0.76, 0.90):
        z = -0.18 - 0.08 * (y - 0.44) / 0.51
        m.box("wood_trim", (-0.18, y, z - 0.010), (0.18, y + 0.055, z + 0.010), grain=(1, 0, 0))
    return m


# ---------------------------------------------------------------- where it all stands

def on_the_road():
    """From one sidewalk to the other: what is too heavy to be carried back in."""
    first, last = SALE
    sofa, chair, seat = shared(couch, "couch", "sofa_green"), shared(couch, "armchair", "sofa_mustard", 1), shared(dining_chair, "dining_chair")
    for mesh, s, o, turn, flat in ((chair, first + 0.2, 2.75, 0.35, (0.4, 0.4)), (sofa, first, 0.95, -0.10, (1.0, 0.4)), (shared(dresser, "dresser"), first + 0.5, -0.85, 0.12, (0.5, 0.2)), (shared(mattress, "mattress"), first + 0.9, -2.55, -0.18, (0.6, 0.2)),
                                   (shared(old_television, "television"), first + 2.2, 2.1, 0.5, (0.35, 0.2)), (shared(bookcase, "bookcase"), first + 2.6, 0.55, -0.2, (0.35, 0.15)), (shared(coffee_table, "coffee_table"), first + 2.4, -1.5, 0.9, (0.45, 0.2)),
                                   (shared(rolled_rug, "rolled_rug"), first + 4.0, 1.6, 0.25, (0.9, 0.1)), (seat, first + 4.2, -0.4, 0.6, (0.2, 0.2)), (seat, first + 4.9, -1.5, -1.1, (0.2, 0.2)), (seat, last - 1.0, 2.6, 2.4, (0.2, 0.2))):
        on_street(mesh, s, o, math.pi + turn, lift=0.004, flat=flat)
    on_street(shared(floor_lamp, "floor_lamp"), first + 1.4, 1.95, 0.4)
    on_street(shared(floor_lamp, "floor_lamp"), first + 3.3, -2.7, 2.0)
    on_street(shared(rolled_rug, "rolled_rug"), first - 0.2, CURB + 0.75, 0.15, flat=(0.6, 0.1))       # the verge is closed too
    on_street(shared(props.board_sign, "sale_sign", "sign_sale", 1.3, 0.55), first - 1.6, 1.9, math.pi + 0.15, flat=(0.4, 0.3))
    on_street(shared(props.barricade, "barricade"), last + 0.6, 1.6, 0.1, flat=(0.7, 0.3))


def along_the_drive():
    """The tables and the clothes, where the cars turn between them."""
    plot = plot_of_the_sale()
    at, _, _, centre, front = around(plot)
    for k, (u, v, turn) in enumerate(((-1.98, 3.3, math.pi / 2), (-1.98, 5.3, math.pi / 2), (0.55, 0.7, 0.0))):
        put(shared(props.sale_table, "sale_table_%d" % (k % 2), k % 2), *at(centre + u, front + v), plot.yaw + turn, lift=0.02, clear=0.9)
    put(shared(props.clothes_rail, "clothes_rail"), *at(centre - 1.3, front + 1.4), plot.yaw + 0.3, lift=0.02, clear=0.7)
    put(shared(props.lawn_chair, "chair_fabric_blue", "fabric_blue"), *at(centre + 2.0, front + 1.5), plot.yaw + 0.3, lift=0.02, clear=0.4)
    for mesh, s, side, turn, room in ((shared(floor_lamp, "floor_lamp"), 17.6, 1, 0.0, 0.25), (shared(props.adirondack_chair, "adirondack_chair"), 20.5, 1, -1.5, 0.45)):
        put(mesh, *on_path(detour, s, side * (float(detour_half(s)) + 0.5), turn), clear=room)


def ways():
    """Which way to turn: arrows on the outside of both bends, and the sidewalk closed where cars would go straight on."""
    left = shared(props.chevron_board, "chevrons_left", True)
    for s, o in ((7.6, -1.67), (10.4, -1.67), (13.2, -1.67), (32.0, -1.95), (34.2, -2.30)):       # each looks at who comes, 8 m before it
        (x, z), eye = detour.at(s, o)[0], detour.at(s - 8.0)[0]
        put(left, x, z, math.atan2(eye[0] - x, eye[1] - z))
    closed, drum = scanned("folding_barricade", props.barricade, "barricade"), scanned("drum", props.barrel, "barrel")
    for s, o in ((8.6, -2.5), (9.4, -3.5)):
        put(closed, *on_path(detour, s, o, math.pi + 0.2), flat=(0.4, 0.3))
    for s, o in ((3.4, -1.85), (4.9, -1.95)):
        put(drum, *on_path(detour, s, o))


def boxes(leave, box, box_shape, small, small_shape):
    """What did not fit on the tables, light enough to be pushed around."""
    first, _ = SALE
    for k, (path, s, o) in enumerate(((street, first + 1.7, -3.2), (street, first + 3.4, 2.9), (street, first + 3.7, 0.7), (street, first + 5.6, 1.0), (street, first + 5.9, -0.6))):
        light = k % 3 == 1
        leave(small if light else box, path, s, o, k * 0.9, 0.2 if light else 0.33, small_shape if light else box_shape, 0.12 if light else 0.25)
    leave(shared(props.tricycle, "tricycle"), detour, 21.0, -1.85, 0.9, 0.4)
