# Street furniture, toys and garden objects. Every function returns a Mesh standing on the origin.
import math
import numpy as np
import plants
from gltf import Mesh, UP, cross, unit, vec
from layout import HOP, KICK, LEAP


def ring(radius, y=0.0, count=24, phase=0.0):
    return [vec(radius * math.cos(a + phase), y, radius * math.sin(a + phase)) for a in np.linspace(0, 2 * math.pi, count + 1)]


def wheel(m, x, y, z, radius, width, hub="chrome"):
    """Axle along X."""
    with m.at(x, y, z, roll=math.pi / 2):
        w = width / 2
        m.lathe("rubber", [(radius * 0.60, -w), (radius * 0.93, -w), (radius, -w * 0.72), (radius, w * 0.72), (radius * 0.93, w), (radius * 0.60, w)], 28)
        for s in (-1, 1):
            m.cylinder(hub, (0, s * w * 0.75 - 0.01, 0), radius * 0.62, 0.02, 24)
            m.cylinder(hub, (0, s * w * 0.85 - 0.015, 0), radius * 0.18, 0.03, 12)
            for k in range(5):
                a = k * 2 * math.pi / 5
                m.beam(hub, (0, s * w * 0.85, 0), (radius * 0.58 * math.cos(a), s * w * 0.88, radius * 0.58 * math.sin(a)), radius * 0.14, 0.03)


# ---------------------------------------------------------------- street

def mailbox(name, color, seed=0):
    m = Mesh(name)
    m.box("wood_grey", (-0.05, -0.3, -0.05), (0.05, 1.02, 0.05), grain=(0, 1, 0))
    m.beam("wood_grey", (0, 0.68, 0.04), (0, 0.99, 0.32), 0.05)
    for k in range(3):
        m.box("wood_grey", (-0.10 + 0.068 * k, 1.02, -0.20), (-0.036 + 0.068 * k, 1.045, 0.40), grain=(0, 0, 1))
    for y, z in ((0.76, 0.05), (0.95, 0.05), (0.62, 0.05)):
        m.sphere("steel_worn", (0.0, y, z + 0.002), (0.012, 0.012, 0.007), 8)

    def hoop(r, z):
        a = np.linspace(0, math.pi, 15)
        return [(r, 1.045, z)] + [(r * math.cos(t), 1.165 + r * math.sin(t), z) for t in a] + [(-r, 1.045, z)]
    m.grid(color, [hoop(0.095, -0.18), hoop(0.095, 0.40)])
    m.face(color, hoop(0.095, -0.18)[::-1])
    for z in (-0.18, 0.02, 0.38):           # rolled edges and a rib
        m.tube(color, hoop(0.0955, z), 0.0045, 6)
    m.grid(color, [hoop(0.100, 0.392), hoop(0.101, 0.418), hoop(0.094, 0.425)])        # the door laps over the box
    m.face(color, hoop(0.094, 0.425))
    m.tube("steel_worn", [(-0.06, 1.052, 0.424), (0.06, 1.052, 0.424)], 0.005, 6)
    m.tube("chrome", [(-0.022, 1.215, 0.424), (-0.018, 1.222, 0.446), (0.018, 1.222, 0.446), (0.022, 1.215, 0.424)], 0.005, 6)
    for turn in (math.pi / 2, -math.pi / 2):                                     # the number on both sides
        with m.at(0, 0, 0.12, yaw=turn):
            flat_sign(m, "sign_number", -0.085, 0.085, 1.075, 1.135, 0.0965, color)
    m.cylinder("steel_worn", (0.102, 1.105, 0.29), 0.012, 0.004, 10)
    m.box("plastic_red", (0.099, 1.095, 0.28), (0.104, 1.30, 0.30))
    m.box("plastic_red", (0.099, 1.245, 0.30), (0.104, 1.30, 0.37))
    m.sphere("steel", (0.105, 1.105, 0.29), 0.007, 8)
    return m


def trash_bin(name, color):
    m = Mesh(name)
    rows = [[(-w, y, -d), (w, y, -d), (w, y, d), (-w, y, d)] for w, d, y in ((0.225, 0.245, 0.05), (0.23, 0.25, 0.06), (0.285, 0.325, 0.90), (0.31, 0.35, 0.905), (0.31, 0.35, 0.985))]
    for a, b in zip(rows, rows[1:]):
        for i in range(4):
            m.face(color, [a[(i + 1) % 4], a[i], b[i], b[(i + 1) % 4]])
    m.face(color, rows[0])
    side = lambda y: (0.23 + 0.0655 * (y - 0.06), 0.25 + 0.0893 * (y - 0.06))       # half the width and depth at a height
    for x in (-0.15, -0.05, 0.05, 0.15):    # moulded ribs, front and sides
        for (y0, y1) in ((0.12, 0.52),):
            m.beam(color, (x, y0, side(y0)[1]), (x, y1, side(y1)[1]), 0.014)
            for s in (-1, 1):
                m.beam(color, (s * side(y0)[0], y0, x), (s * side(y1)[0], y1, x), 0.014)
    for y in (0.57, 0.84):
        w, d = side(y)
        m.box(color, (-w - 0.006, y, -d - 0.006), (w + 0.006, y + 0.018, d + 0.006))
    lid = lambda x, z: 1.0 + 0.055 * math.cos(x / 0.33 * 1.4) + 0.012 * math.cos(z / 0.38 * 1.5) - 0.012
    X, Z = np.linspace(-0.325, 0.325, 11), np.linspace(0.385, -0.37, 7)
    m.grid(color, [[(x, lid(x, z), z) for x in X] for z in Z])
    for z in (0.385, -0.37):
        q = [(X[0], 0.985, z), (X[-1], 0.985, z)] + [(x, lid(x, z), z) for x in X[::-1]]
        m.face(color, q if z > 0 else q[::-1])
    for x in X[[0, -1]]:
        q = [(x, 0.985, 0.385), (x, 0.985, -0.37)] + [(x, lid(x, z), z) for z in Z[::-1]]
        m.face(color, q if x > 0 else q[::-1])
    for x in (-0.16, 0.0, 0.16):
        m.beam(color, (x, lid(x, 0.30), 0.30), (x, lid(x, -0.30), -0.30), 0.022, 0.012)
    m.tube(color, [(-0.22, 0.93, -0.34), (-0.22, 0.98, -0.42), (0.22, 0.98, -0.42), (0.22, 0.93, -0.34)], 0.016, 8)
    for x in (-0.13, 0.13):                 # the hinge
        m.box(color, (x - 0.03, 0.955, -0.435), (x + 0.03, 1.02, -0.36))
    w, d = 0.075, side(0.70)[1] + 0.004
    m.face("sign_bin", [(-w, 0.63, d), (w, 0.63, d), (w, 0.78, d + 0.012), (-w, 0.78, d + 0.012)], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
    for s in (-0.25, 0.25):
        wheel(m, s, 0.12, -0.24, 0.12, 0.05, "plastic_grey")
    m.beam("iron", (-0.25, 0.12, -0.24), (0.25, 0.12, -0.24), 0.02)
    return m


def hydrant(name):
    m, paint = Mesh(name), "enamel_yellow"
    m.lathe(paint, [(0.17, -0.02), (0.17, 0.035), (0.165, 0.042), (0.118, 0.045), (0.112, 0.058), (0.108, 0.07), (0.105, 0.46), (0.112, 0.485), (0.150, 0.490), (0.152, 0.512)], 32)
    m.lathe(paint, [(0.150, 0.516), (0.152, 0.538), (0.146, 0.544), (0.126, 0.548), (0.122, 0.60), (0.105, 0.655), (0.075, 0.695), (0.045, 0.712), (0.042, 0.728), (0, 0.730)], 32)
    m.cylinder("enamel_red", (0, 0.728, 0), 0.026, 0.05, 5)
    for k in range(8):
        a = k * math.pi / 4 + 0.2
        c, s = math.cos(a), math.sin(a)
        m.cylinder("steel_worn", (0.143 * c, 0.036, 0.143 * s), 0.013, 0.022, 6)
        m.cylinder("steel_worn", (0.137 * c, 0.476, 0.137 * s), 0.010, 0.080, 6)
        m.tube(paint, [(0.120 * c, 0.555, 0.120 * s), (0.101 * c, 0.655, 0.101 * s), (0.055 * c, 0.708, 0.055 * s)], 0.006, 6)       # ribs of the bonnet
    for yaw, r in ((0, 0.075), (math.pi / 2, 0.050), (-math.pi / 2, 0.050)):
        with m.at(0, 0.36, 0, yaw=yaw, pitch=math.pi / 2):
            m.lathe(paint, [(r * 1.25, 0.095), (r * 1.25, 0.108), (r, 0.112), (r, 0.145)], 24)
            m.lathe("enamel_red", [(r * 1.18, 0.142), (r * 1.22, 0.150), (r * 1.22, 0.172), (r * 1.10, 0.182), (r * 0.5, 0.188), (0, 0.189)], 24)
            m.cylinder("enamel_red", (0, 0.186, 0), r * 0.32, 0.028, 5)
            for k in range(6):
                m.cylinder("enamel_red", (r * 1.20 * math.cos(k * 1.047), 0.148, r * 1.20 * math.sin(k * 1.047)), 0.008, 0.026, 6)
        c, s = math.sin(yaw), math.cos(yaw)                                       # the chain that keeps the cap
        side = vec(s, 0, -c)
        hang = [vec(c, 0, s) * (0.165 - 0.055 * t) + side * (r + 0.004 + 0.012 * math.sin(math.pi * t)) + UP * (0.36 - 0.09 * math.sin(math.pi * t ** 0.8)) for t in np.linspace(0, 1, 13)]
        for k, (p, q) in enumerate(zip(hang, hang[1:])):
            m.beam("steel_worn", p, q, 0.009 if k % 2 else 0.003, 0.003 if k % 2 else 0.009)
    return m


def power_pole(name, transformer=False):
    m = Mesh(name)
    m.tube("wood_grey", [(0, -0.5, 0), (0, 9.2, 0)], [0.15, 0.10], 20, grain=True)
    for k, (turn, length) in enumerate(((0.4, 1.9), (2.2, 2.6), (3.9, 1.5), (5.3, 2.2))):      # the sun split it
        c, s, y = math.cos(turn), math.sin(turn), 0.25 + 0.3 * k
        m.tube("rubber", [((0.1475 - 0.0054 * (y + length * f)) * math.cos(turn + 0.05 * math.sin(9 * f + k)), y + length * f, (0.1475 - 0.0054 * (y + length * f)) * math.sin(turn + 0.05 * math.sin(9 * f + k))) for f in np.linspace(0, 1, 9)], [0.001] + [0.005] * 7 + [0.001], 4)
    m.tube("plastic_grey", [(0.03, -0.1, 0.148), (0.03, 2.4, 0.135)], 0.013, 8)              # the ground wire in its guard
    for y in (0.35, 1.0, 1.65, 2.3):
        m.box("steel_worn", (0.0, y, 0.12), (0.06, y + 0.02, 0.166 - 0.0055 * y))
    with m.at(yaw=2.1):                     # facing who drives by
        flat_sign(m, "sign_lost", -0.085, 0.085, 0.72, 0.95, 0.153)
        flat_sign(m, "sign_tag", -0.035, 0.035, 1.30, 1.37, 0.150)
        for x, y in ((-0.075, 0.94), (0.075, 0.935), (-0.07, 0.73), (0.03, 1.12), (-0.05, 1.18), (0.06, 0.62), (-0.03, 0.55)):       # and staples of older ones
            m.box("steel", (x - 0.006, y, 0.14), (x + 0.006, y + 0.0015, 0.1555))
    m.box("wood_grey", (-1.15, 8.45, 0.09), (1.15, 8.57, 0.19))
    for s in (-1, 1):
        m.beam("iron", (s * 0.75, 8.47, 0.14), (0, 7.85, 0.12), 0.03)
    for x in (-1.05, -0.45, 1.05):
        m.cylinder("plastic_grey", (x, 8.57, 0.14), 0.045, 0.16, 10, 0.025)
    for y in np.arange(2.6, 7.4, 0.42):
        m.beam("iron", (-0.24 if int(y * 10) % 2 else 0.10, y, 0), (-0.10 if int(y * 10) % 2 else 0.24, y, 0), 0.018)
    if transformer:
        with m.at(0.42, 0, 0):
            m.lathe("paint_grey", [(0.02, 6.55), (0.25, 6.56), (0.27, 6.62), (0.27, 7.35), (0.24, 7.42), (0.01, 7.45)], 18)
            for s in (-0.1, 0.1):
                m.cylinder("plastic_grey", (s, 7.42, 0), 0.03, 0.22, 8)
        m.box("iron", (0.08, 6.9, -0.05), (0.2, 7.0, 0.05))
    return m


def street_lamp(name):
    """Cast iron: a stepped foot with its little door, a fluted post, a caged globe."""
    m = Mesh(name)
    m.lathe("concrete", [(0.21, -0.10), (0.21, 0.012), (0.195, 0.022), (0, 0.022)], 24)
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        m.cylinder("steel_worn", (0.150 * math.cos(a), 0.03, 0.150 * math.sin(a)), 0.012, 0.035, 6)
    m.lathe("iron", [(0.175, 0.020), (0.175, 0.040), (0.135, 0.055), (0.128, 0.075), (0.128, 0.30), (0.136, 0.315), (0.136, 0.335), (0.110, 0.350), (0.082, 0.42), (0.070, 0.47), (0.078, 0.485), (0.078, 0.505), (0.060, 0.52)], 8)
    with m.at(0, 0.19, 0, yaw=math.pi / 8 - math.pi / 2):
        m.box("iron", (-0.036, -0.075, 0.115), (0.036, 0.075, 0.124))
        m.sphere("steel_worn", (0.026, 0.0, 0.125), (0.006, 0.006, 0.004), 8)
    a = -np.linspace(0, 2 * math.pi, 48, endpoint=False)                          # twelve flutes
    m.grid("iron", [[(r * (1 - 0.10 * (k % 4 == 2) - 0.05 * (k % 4 % 2)) * math.cos(t), y, r * (1 - 0.10 * (k % 4 == 2) - 0.05 * (k % 4 % 2)) * math.sin(t)) for k, t in enumerate(a)] for r, y in ((0.058, 0.52), (0.042, 3.02))], closed=True)
    m.lathe("iron", [(0.040, 3.00), (0.060, 3.02), (0.060, 3.04), (0.045, 3.06), (0.050, 3.12), (0.085, 3.18), (0.085, 3.22), (0.05, 3.22)], 20)
    m.lathe("lamp", [(0.07, 3.22), (0.15, 3.32), (0.17, 3.45), (0.12, 3.6), (0.02, 3.65)], 20)
    for k in range(4):
        c, s = math.cos(k * math.pi / 2), math.sin(k * math.pi / 2)
        m.tube("iron", [(r * c, y, r * s) for r, y in ((0.078, 3.21), (0.157, 3.32), (0.178, 3.45), (0.155, 3.56))], 0.006, 6)
    m.lathe("iron", [(0.17, 3.545), (0.20, 3.55), (0.20, 3.565), (0.12, 3.68), (0.045, 3.73), (0.03, 3.76), (0.035, 3.79), (0.012, 3.83), (0, 3.88)], 20)
    return m


def flat_sign(m, material, x0, x1, y0, y1, z, back="steel"):
    m.face(material, [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
    m.face(back, [(x1, y0, z - 0.006), (x0, y0, z - 0.006), (x0, y1, z - 0.006), (x1, y1, z - 0.006)])


def stop_sign(name):
    m = Mesh(name)
    m.box("steel_worn", (-0.022, -0.3, -0.016), (0.022, 2.75, -0.012))          # a punched U channel
    for s in (-1, 1):
        m.box("steel_worn", (s * 0.022, -0.3, -0.038), (s * 0.026, 2.75, -0.012))
        m.box("steel_worn", (s * 0.026, -0.3, -0.038), (s * 0.044, 2.75, -0.035))
    for y in np.arange(0.06, 1.75, 0.075):
        m.box("rubber", (-0.006, y, -0.0165), (0.006, y + 0.012, -0.0115))
    corners = [(0.38 / math.cos(math.pi / 8) * math.cos(a), 2.2 + 0.38 / math.cos(math.pi / 8) * math.sin(a)) for a in np.arange(8) * math.pi / 4 + math.pi / 8]
    m.face("plastic_white", [(x, y, 0.0) for x, y in corners])
    m.face("steel", [(x, y, -0.006) for x, y in corners[::-1]])
    inner = [(x * 0.94, 2.2 + (y - 2.2) * 0.94) for x, y in corners]
    m.face("sign_stop", [(x, y, 0.003) for x, y in inner], uv=[(0.5 + x / 0.72, 0.5 - (y - 2.2) / 0.52) for x, y in inner])
    for y in (1.92, 2.48):
        m.sphere("steel", (0, y, 0.004), (0.012, 0.012, 0.007), 8)
    for yaw, y in ((0, 2.68), (math.pi / 2, 2.86)):
        with m.at(0, 0, 0, yaw=yaw):
            flat_sign(m, "sign_street", -0.46, 0.46, y, y + 0.16, 0.004)
            with m.at(yaw=math.pi):
                flat_sign(m, "sign_street", -0.46, 0.46, y, y + 0.16, 0.006)
    return m


def basketball_hoop(name):
    m = Mesh(name)
    m.box("plastic_black", (-0.40, 0, -0.95), (0.40, 0.18, -0.25))
    m.beam("iron", (0, 0.15, -0.6), (0, 3.2, -0.45), 0.09)
    for y in (2.75, 3.15):
        m.beam("iron", (0, y, -0.47), (0, y, 0), 0.05)
    m.box("plastic_white", (-0.68, 2.72, 0), (0.68, 3.60, 0.035))
    for x0, x1, y0, y1 in ((-0.24, 0.24, 2.86, 2.90), (-0.24, 0.24, 3.20, 3.24), (-0.24, -0.20, 2.86, 3.24), (0.20, 0.24, 2.86, 3.24), (-0.68, 0.68, 2.72, 2.76), (-0.68, 0.68, 3.56, 3.60)):
        m.box("plastic_red", (x0, y0, 0.03), (x1, y1, 0.04))
    with m.at(0, 2.88, 0.30):
        m.tube("plastic_orange", ring(0.225), 0.010, 6, caps=False)
        m.box("plastic_orange", (-0.06, -0.05, -0.27), (0.06, 0.02, -0.22))
        for k in range(12):
            for d in (-1, 1):
                a = [2 * math.pi * (k + d * 0.5 * j) / 12 for j in range(5)]
                m.tube("plastic_white", [(r * math.cos(b), y, r * math.sin(b)) for b, r, y in zip(a, (0.225, 0.20, 0.17, 0.145, 0.14), (0, -0.1, -0.2, -0.3, -0.4))], 0.003, 3, caps=False)
    return m


def manhole(name):
    m = Mesh(name)
    m.lathe("iron", [(0.40, 0), (0.39, 0.012), (0.34, 0.012), (0.335, 0.006), (0.32, 0.010), (0, 0.010)], 32)
    for i in range(-5, 6):
        half = math.sqrt(max(0, 0.30 ** 2 - (i * 0.052) ** 2))
        for j in np.arange(-half, half - 0.03, 0.052):
            m.box("iron", (j, 0.010, i * 0.052 - 0.013), (j + 0.026, 0.017, i * 0.052 + 0.013), skip="y")
    return m


def valve_cover(name):
    m = Mesh(name)
    m.lathe("iron", [(0.085, -0.004), (0.085, 0.004), (0.070, 0.004), (0.068, 0.001), (0.062, 0.003), (0, 0.003)], 20)
    m.box("iron", (-0.03, 0.003, -0.006), (0.03, 0.006, 0.006), skip="y")
    return m


def newspaper(name):
    """Rolled up, a band around it."""
    m = Mesh(name)
    m.tube("paint_white", [(-0.17, 0.028, 0), (0.17, 0.028, 0)], 0.028, 12)
    for r in (0.009, 0.018):
        for s in (-1, 1):
            m.tube("plastic_grey", [(s * 0.1702, 0.028 + r * math.cos(a), r * math.sin(a)) for a in np.linspace(0, 5.6, 12)], 0.0011, 3, caps=False)
    m.tube("plastic_red", [(-0.012, 0.028, 0), (0.012, 0.028, 0)], 0.0292, 12, caps=False)
    return m


def garden_hose(name):
    """Coiled in the grass, its end left lying."""
    m = Mesh(name)
    coil = [((0.24 - 0.004 * a) * math.cos(a) + 0.01 * math.sin(3.1 * a), 0.016 + 0.008 * (a / 6.283), (0.24 - 0.004 * a) * math.sin(a)) for a in np.linspace(0, 27, 170)]
    tail = [(0.24 + 0.09 * k, 0.014, -0.05 * k * (1 if k < 4 else 2.2)) for k in range(7, 0, -1)]
    m.tube("hose", tail + coil, 0.009, 7)
    m.tube("brass", [(0.93, 0.016, -0.80), (0.87, 0.014, -0.77)], 0.012, 8)
    return m


def bird(name, back, breast):
    """Perched, looking along +Z."""
    m = Mesh(name)
    m.sphere(back, (0, 0.062, -0.012), (0.030, 0.034, 0.058), 12)
    m.sphere(breast, (0, 0.056, 0.012), (0.028, 0.032, 0.040), 12)
    m.sphere(back, (0, 0.104, 0.034), (0.019, 0.019, 0.022), 12)
    m.tube("plastic_yellow", [(0, 0.103, 0.052), (0, 0.099, 0.076)], [0.0055, 0.0008], 6)
    for s in (-1, 1):
        m.sphere("glass", (s * 0.016, 0.109, 0.042), 0.0032, 6)
        m.tube("plastic_yellow", [(s * 0.012, 0.034, 0.0), (s * 0.012, 0.0, 0.008)], 0.0018, 4)
        with m.at(s * 0.027, 0.066, -0.022, yaw=s * 0.10, pitch=-0.25):
            m.sphere(back, (0, 0, 0), (0.008, 0.022, 0.056), 10)
    m.face(back, [(-0.014, 0.056, -0.055), (0.014, 0.056, -0.055), (0.020, 0.030, -0.128), (-0.020, 0.030, -0.128)][::-1])
    m.face(back, [(-0.014, 0.053, -0.055), (0.014, 0.053, -0.055), (0.020, 0.028, -0.128), (-0.020, 0.028, -0.128)])
    return m


def squirrel(name):
    """Sitting up, something in its paws."""
    m = Mesh(name)
    m.sphere("fur", (0, 0.068, -0.012), (0.042, 0.066, 0.050), 14)
    m.sphere("fur_pale", (0, 0.076, 0.014), (0.029, 0.050, 0.030), 12)
    m.sphere("fur", (0, 0.152, 0.018), (0.026, 0.026, 0.034), 14)
    m.sphere("fur_pale", (0, 0.143, 0.043), (0.013, 0.012, 0.014), 8)
    for s in (-1, 1):
        m.sphere("fur", (s * 0.016, 0.182, 0.008), (0.006, 0.014, 0.009), 8)
        m.sphere("glass", (s * 0.021, 0.158, 0.034), 0.0048, 8)
        m.sphere("fur", (s * 0.034, 0.030, 0.012), (0.018, 0.028, 0.036), 10)
        m.tube("fur", [(s * 0.030, 0.108, 0.018), (s * 0.026, 0.090, 0.046), (s * 0.007, 0.098, 0.056)], [0.009, 0.007, 0.005], 6)
    m.sphere("acorn", (0, 0.102, 0.060), 0.009, 8)
    m.tube("fur", [(0, 0.022, -0.050), (0, 0.040, -0.100), (0, 0.110, -0.112), (0, 0.180, -0.088), (0, 0.215, -0.102), (0, 0.212, -0.132)], [0.012, 0.028, 0.036, 0.036, 0.028, 0.008], 12)
    return m


def rounded(half_x, half_z, corner, steps=5):
    """A rectangle with round corners, seen from above."""
    a = np.concatenate([np.linspace(k, k + 1, steps) * math.pi / 2 for k in range(4)])
    x, z = np.cos(a), np.sin(a)
    middle = np.repeat([(1, 1), (-1, 1), (-1, -1), (1, -1)], steps, 0) * [half_x - corner, half_z - corner]
    return middle + np.stack([x, z], 1) * corner


def shell(m, material, outline, profile, cap=True):
    """Rings of an outline going up the outside. profile: (scale, height)."""
    rows = [np.stack([outline[::-1, 0] * f, np.full(len(outline), y), outline[::-1, 1] * f], 1) for f, y in profile]
    m.grid(material, rows, closed=True)
    if cap:
        m.face(material, rows[-1])


def plank(m, material, a, b, width, thick, worn=0.004):
    """A board from a to b, flat side up, its edges rounded over."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = unit(b - a)
    side = unit(cross(UP, d)) if abs(d[1]) < 0.99 else vec(1, 0, 0)
    top, w, h = cross(d, side), width / 2, thick / 2
    ring = [(w - worn, -h), (w, worn - h), (w, h - worn), (w - worn, h), (worn - w, h), (-w, h - worn), (-w, worn - h), (worn - w, -h)]
    ends = [[p + d * inset + side * x * f + top * y * f for x, y in ring] for p, inset, f in ((a, 0, 0.94), (a, worn, 1), (b, -worn, 1), (b, 0, 0.94))]
    for low, high in zip(ends, ends[1:]):
        for k in range(8):
            m.face(material, [low[k], low[(k + 1) % 8], high[(k + 1) % 8], high[k]][::-1], grain=d)
    m.face(material, ends[0], grain=side)
    m.face(material, ends[-1][::-1], grain=side)


def tyre(m, x, y, z, radius, width, lugs, hub):
    """A small wheel with its tread, its rim and its bolts. Axle along X."""
    with m.at(x, y, z, roll=math.pi / 2):
        w = width / 2
        m.lathe("rubber", [(radius * 0.62, -w * 0.8), (radius * 0.80, -w), (radius * 0.94, -w * 0.9), (radius * 0.97, 0), (radius * 0.94, w * 0.9), (radius * 0.80, w), (radius * 0.62, w * 0.8)], 30)
        for k in range(lugs):
            a = 2 * math.pi * k / lugs
            for s in (-1, 1):
                p = lambda t, r, y: vec(math.cos(a + t) * r, y, math.sin(a + t) * r)
                m.beam("rubber", p(0.35 / lugs * 6, radius * 0.955, s * w * 0.08), p(0, radius * 0.95, s * w * 0.9), radius * 0.09, radius * 0.09)
        m.lathe(hub, [(radius * 0.64, -w * 0.62), (radius * 0.64, w * 0.62), (radius * 0.58, w * 0.66), (radius * 0.52, w * 0.40), (radius * 0.26, w * 0.34), (radius * 0.22, w * 0.95), (0.001, w * 1.0)], 24)
        m.lathe(hub, [(0.001, -w * 1.0), (radius * 0.22, -w * 0.95), (radius * 0.26, -w * 0.34), (radius * 0.52, -w * 0.40), (radius * 0.58, -w * 0.66), (radius * 0.64, -w * 0.62)], 24)
        for s in (-1, 1):
            m.cylinder("steel", (0, s * w - 0.005, 0), radius * 0.10, 0.012, 6)


def adirondack_chair(name):
    """Slats, a low seat, wide arms; it looks along +Z. Its paint has seen a few winters."""
    m, wood = Mesh(name), "paint_worn"
    for k in range(6):
        z = 0.30 - k * 0.095
        y = 0.372 - 0.022 * k - 0.014 * math.sin(math.pi * (k + 0.5) / 6)
        plank(m, wood, (-0.275, y, z), (0.275, y - 0.001 * (k % 2), z), 0.084, 0.020)
        for x in (-0.262, 0.262):
            m.cylinder("screw", (x, y + 0.0085, z), 0.0045, 0.002, 6)
    for k in range(7):                      # a fan
        t = k - 3
        foot, head = vec(0.062 * t, 0.235, -0.20), vec(0.090 * t, 1.00 - 0.020 * abs(t) ** 1.7, -0.53)
        side, d = vec(1, 0, 0), unit(head - foot)
        out = cross(side, d)
        rows = []
        for f in np.linspace(0, 1, 9):
            w = (0.027 + 0.014 * f) * (1 if f < 0.93 else math.sqrt(max(0.0, 1 - ((f - 0.93) / 0.075) ** 2)))
            rows.append([foot + (head - foot) * f + side * x * w + out * y for x, y in ((-1, 0.007), (-0.88, 0.0095), (0.88, 0.0095), (1, 0.007), (1, -0.007), (0.88, -0.0095), (-0.88, -0.0095), (-1, -0.007))])
        for low, high in zip(rows, rows[1:]):
            for i in range(8):
                m.face(wood, [low[i], low[(i + 1) % 8], high[(i + 1) % 8], high[i]], grain=d)
        for y, z in ((0.33, -0.241), (0.68, -0.392)):
            m.sphere("screw", (foot + (head - foot) * ((y - 0.235) / (head[1] - 0.235)) + out * 0.0095), 0.0045, 6)
    for s in (-1, 1):
        plank(m, wood, (s * 0.292, 0.335, 0.33), (s * 0.292, 0.03, -0.70), 0.024, 0.115)
        plank(m, wood, (s * 0.318, 0.0, 0.265), (s * 0.318, 0.545, 0.265), 0.024, 0.09)
        arm = rounded(0.072, 0.42, 0.05, 6)
        with m.at(s * 0.335, 0.545, -0.02):
            shell(m, wood, arm, [(0.97, 0), (1, 0.004), (1, 0.017), (0.985, 0.021)])
        plank(m, wood, (s * 0.332, 0.47, 0.30), (s * 0.332, 0.545, 0.17), 0.022, 0.05)
        for z in (0.24, 0.29):
            m.cylinder("screw", (s * 0.33, 0.565, z), 0.0045, 0.002, 6)
    plank(m, wood, (-0.33, 0.53, -0.375), (0.33, 0.53, -0.375), 0.05, 0.025)
    plank(m, wood, (-0.28, 0.255, -0.255), (0.28, 0.255, -0.255), 0.05, 0.025)
    plank(m, wood, (-0.28, 0.33, 0.345), (0.28, 0.33, 0.345), 0.022, 0.10)
    return m


def leaning_ladder(name, height=3.1):
    """Against the wall behind it."""
    m = Mesh(name)
    foot, head = vec(0, 0, 0.78), vec(0, height, -0.02)
    for s in (-1, 1):
        m.beam("steel", foot + [s * 0.20, 0, 0], head + [s * 0.20, 0, 0], 0.025, 0.07)
        m.box("rubber", (s * 0.20 - 0.03, -0.02, 0.73), (s * 0.20 + 0.03, 0.04, 0.83))
    for f in np.arange(0.09, 0.98, 0.095):
        p = foot + (head - foot) * f
        m.tube("steel", [p - [0.19, 0, 0], p + [0.19, 0, 0]], 0.014, 8, caps=False)
    return m


def wheelbarrow(name):
    """A pressed steel tray on ash handles, full of leaves."""
    m = Mesh(name)
    tray = [(0.20, 0.25, 0.012, 0.235, 0.06), (0.225, 0.275, 0.015, 0.243, 0.07), (0.262, 0.335, 0.015, 0.33, 0.08), (0.305, 0.415, 0.012, 0.455, 0.09), (0.325, 0.450, 0.010, 0.535, 0.09), (0.340, 0.466, 0.010, 0.538, 0.095)]
    rows = [np.stack([(p := rounded(w, l, c, 6)[::-1])[:, 0], np.full(24, y) - 0.05 * p[:, 1], p[:, 1] + dz], 1) for w, l, dz, y, c in tray]
    m.grid("enamel_green", rows, closed=True)
    m.grid("enamel_green", [r[::-1] * [0.985, 1, 0.985] + [0, 0.004, 0] for r in rows], closed=True)
    m.face("enamel_green", rows[0][::-1])
    m.tube("enamel_green", [*rows[-1], rows[-1][0]], 0.0095, 7, caps=False)
    tyre(m, 0, 0.19, 0.60, 0.19, 0.085, 22, "enamel_red")
    m.tube("steel", [(-0.115, 0.19, 0.60), (0.115, 0.19, 0.60)], 0.009, 8)
    for s in (-1, 1):
        m.tube("wood", [(s * 0.085, 0.185, 0.66), (s * 0.11, 0.205, 0.45), (s * 0.19, 0.25, 0.05), (s * 0.235, 0.33, -0.42), (s * 0.275, 0.455, -0.88)], [0.017, 0.019, 0.020, 0.019, 0.016], 8, grain=True)
        m.tube("rubber", [(s * 0.271, 0.443, -0.84), (s * 0.274, 0.452, -0.87), (s * 0.284, 0.482, -0.99), (s * 0.285, 0.485, -1.0)], [0.020, 0.022, 0.0205, 0.012], 10)
        for z, y in ((0.60, 0.19),):
            m.box("steel", (s * 0.070, y - 0.03, z - 0.045), (s * 0.077, y + 0.03, z + 0.045))
        m.tube("steel", [(s * 0.205, 0.265, 0.02), (s * 0.235, 0.12, -0.16), (s * 0.245, 0.012, -0.24), (s * 0.245, 0.010, -0.33), (s * 0.238, 0.13, -0.37), (s * 0.228, 0.31, -0.36)], 0.0115, 8)
        m.beam("steel", (s * 0.10, 0.215, 0.50), (s * 0.15, 0.40, 0.42), 0.022, 0.004)
        for z, y in ((0.22, 0.235), (-0.20, 0.292)):
            m.cylinder("chrome", (s * (0.165 if z > 0 else 0.212), y + 0.006, z), 0.010, 0.012, 6)
    m.beam("steel", (-0.24, 0.125, -0.165), (0.24, 0.125, -0.165), 0.020, 0.004)
    rng = np.random.default_rng(230)
    for _ in range(260):                    # leaves to the brim
        x, z = rng.uniform(-0.29, 0.29), rng.uniform(-0.41, 0.43)
        a, b = rng.uniform(0, 6.28), rng.uniform(-0.6, 0.6)
        c, u = vec(x, 0.505 - 0.05 * z + 0.12 * (1 - (x / 0.31) ** 2) * (1 - (z / 0.46) ** 2) + rng.uniform(-0.02, 0.02), z), vec(math.cos(a), b * 0.5, math.sin(a)) * 0.048
        w = cross(u, unit(vec(b * 0.5, 1, 0.2)))
        m.face(("leaf_red", "leaf_orange", "leaf_yellow", "leaf_brown")[rng.integers(4)], [c - u + w, c + u + w, c + u - w, c - u - w], uv=[(0, 1), (0, 0), (1, 0), (1, 1)])
    return m


def leaf_rake(name):
    m = Mesh(name)
    m.tube("wood", [(0, 0.012, -0.95), (0, 0.022, 0.40)], 0.013, 8)
    for k in np.linspace(-1, 1, 15):
        m.tube("plastic_green", [(0, 0.022, 0.38), (k * 0.20, 0.034, 0.72), (k * 0.23, 0.0, 0.76)], 0.0042, 4)
    m.tube("plastic_green", [(-0.12, 0.030, 0.58), (0.12, 0.030, 0.58)], 0.005, 4)
    return m


def utility_box(name):
    """The green transformer in front of every third lawn."""
    m, green = Mesh(name), "cabinet"
    m.box("concrete", (-0.62, -0.25, -0.55), (0.62, 0.05, 0.55))
    m.box("concrete", (-0.60, 0.05, -0.53), (0.60, 0.062, 0.53))
    m.box("rubber", (-0.50, 0.062, -0.40), (0.50, 0.08, 0.40))
    m.box(green, (-0.52, 0.08, -0.42), (0.52, 0.72, 0.42))
    for x0, x1 in ((-0.50, -0.008), (0.008, 0.50)):                               # two doors, pressed
        m.box(green, (x0, 0.10, 0.42), (x1, 0.69, 0.432))
        m.box(green, (x0 + 0.05, 0.16, 0.432), (x1 - 0.05, 0.63, 0.437))
        for y in (0.17, 0.40, 0.62):
            x = x0 if x0 < -0.1 else x1
            m.tube(green, [(x, y - 0.035, 0.434), (x, y + 0.035, 0.434)], 0.009, 8)
    m.face(green, [(-0.56, 0.745, 0.47), (0.56, 0.745, 0.47), (0.56, 0.845, -0.46), (-0.56, 0.845, -0.46)])
    m.face(green, [(-0.56, 0.71, -0.46), (0.56, 0.71, -0.46), (0.56, 0.71, 0.47), (-0.56, 0.71, 0.47)])
    for s in (-1, 1):
        q = [(s * 0.56, 0.71, 0.47), (s * 0.56, 0.71, -0.46), (s * 0.56, 0.845, -0.46), (s * 0.56, 0.745, 0.47)]
        m.face(green, q if s > 0 else q[::-1])
        for k in range(7):                                                      # louvres
            with m.at(s * 0.52, 0.40 + 0.036 * k, 0, roll=s * 0.6):
                m.box(green, (-0.014, 0, -0.26), (0.014, 0.004, 0.26))
        m.box("steel_worn", (s * 0.40 - 0.02, 0.062, 0.44), (s * 0.40 + 0.02, 0.070, 0.50))
        m.cylinder("steel_worn", (s * 0.40, 0.068, 0.475), 0.010, 0.014, 6)
    m.face(green, [(-0.56, 0.71, 0.47), (0.56, 0.71, 0.47), (0.56, 0.745, 0.47), (-0.56, 0.745, 0.47)])
    m.face(green, [(0.56, 0.71, -0.46), (-0.56, 0.71, -0.46), (-0.56, 0.845, -0.46), (0.56, 0.845, -0.46)])
    m.tube("steel_worn", [(0.045, 0.34, 0.436), (0.045, 0.345, 0.462), (0.045, 0.455, 0.462), (0.045, 0.46, 0.436)], 0.007, 8)
    m.tube("steel", [(0.035, 0.335, 0.446), (0.035, 0.300, 0.448), (0.055, 0.300, 0.448), (0.055, 0.335, 0.446)], 0.004, 6)       # its padlock
    m.box("brass", (0.027, 0.262, 0.438), (0.063, 0.300, 0.456))
    flat_sign(m, "sign_volts", -0.38, -0.14, 0.40, 0.57, 0.4385, green)
    flat_sign(m, "sign_tag", 0.30, 0.39, 0.52, 0.60, 0.4385, green)
    return m


def storm_drain(name):
    """A cast grate in the gutter; the kerb behind it (+Z) has a slot."""
    m, w, d = Mesh(name), 0.45, 0.15
    m.box("rubber", (-w, -0.02, -d), (w, -0.003, d))
    for z in (-d, d - 0.022):
        m.box("iron", (-w, -0.02, z), (w, 0.006, z + 0.022))
    for x in (-w, -0.011, w - 0.022):
        m.box("iron", (x, -0.02, -d), (x + 0.022, 0.006, d))
    for x in np.arange(-w + 0.055, w - 0.04, 0.041):
        if abs(x) > 0.03:
            m.beam("iron", (x - 0.012, -0.004, -d + 0.02), (x + 0.012, -0.004, d - 0.02), 0.017, 0.018)
    inner, outer = [(-w, -d), (w, -d), (w, d), (-w, d)], [(-w - 0.09, -d - 0.07), (w + 0.09, -d - 0.07), (w + 0.09, d + 0.02), (-w - 0.09, d + 0.02)]
    for k in range(4):                      # the concrete it is set in, sunk at its outer edge
        a, b, c, e = inner[k], inner[(k + 1) % 4], outer[(k + 1) % 4], outer[k]
        m.face("concrete", [(e[0], -0.022, e[1]), (a[0], 0.004, a[1]), (b[0], 0.004, b[1]), (c[0], -0.022, c[1])])
    m.box("rubber", (-w + 0.04, 0.012, d + 0.035), (w - 0.04, 0.085, d + 0.052))
    for y in (0.004, 0.085):
        m.box("iron", (-w + 0.01, y, d + 0.03), (w - 0.01, y + 0.014, d + 0.060))
    for x in (-w + 0.01, -0.012, w - 0.034):
        m.box("iron", (x, 0.004, d + 0.03), (x + 0.024, 0.095, d + 0.058))
    return m


# ---------------------------------------------------------------- racing

def cone(name):
    m, orange, white = Mesh(name), "barrel_orange", "barrel_white"
    for r, y0, y1 in ((0.14, 0, 0.014), (0.128, 0.014, 0.026)):
        c = r - 0.03
        ring = [(r, c), (c, r), (-c, r), (-r, c), (-r, -c), (-c, -r), (c, -r), (r, -c)]
        for p, q in zip(ring, ring[1:] + ring[:1]):
            m.face("rubber", [(q[0], y0, q[1]), (p[0], y0, p[1]), (p[0], y1, p[1]), (q[0], y1, q[1])])
        m.face("rubber", [(x, y1, z) for x, z in ring[::-1]])
    m.lathe(orange, [(0.112, 0.024), (0.108, 0.032), (0.098, 0.040), (0.0775, 0.128)], 28)
    m.lathe(white, [(0.0775, 0.127), (0.0800, 0.129), (0.0560, 0.232), (0.0535, 0.234)], 28)
    m.lathe(orange, [(0.0535, 0.233), (0.0275, 0.345), (0.0265, 0.354), (0.0225, 0.359), (0.0175, 0.356), (0.0165, 0.30)], 28)
    m.lathe("rubber", [(0.017, 0.32), (0, 0.32)], 12)
    return m


def plywood_ramp(name, width=1.5, length=1.5, height=0.28, back=0.54, dip=0.19):
    """Up towards +Z: a board on bricks, the neighbourhood's first jump. A shorter board goes down to its twin's, both on the same bricks."""
    m = Mesh(name)
    up = curve(-length / 2, length / 2, 0.022, height + PLY, steps=2)
    down = curve(length / 2 + 0.004, length / 2 + back, height + PLY - 0.004, dip, steps=1)
    sheet(m, up, width, grain=(0, 0, 1))
    sheet(m, down, width, tracks=())
    slope = (height - 0.004) / length
    for x in (-0.12, 0.12):
        m.face("mark_orange", [(x - 0.04, up[0, 1] + 0.0016, up[0, 0]), (x - 0.04, up[-1, 1] + 0.0016, up[-1, 0]), (x + 0.04, up[-1, 1] + 0.0016, up[-1, 0]), (x + 0.04, up[0, 1] + 0.0016, up[0, 0])])
    for s in (1, -1):
        for z, k, tall in ((length / 2 - 0.16, 0, height - 0.16 * slope), (0.12, 1, height - (length / 2 - 0.12) * slope), (length / 2 + back - 0.10, 2, dip - PLY)):
            for i in range(int((tall - 0.02 * (k < 2)) / 0.057)):
                slip = 0.012 * math.sin(7 * i + 3 * k + s)
                a, b = sorted((s * (width / 2 - 0.27) + slip, s * (width / 2 - 0.05) + slip))
                m.box("brick_edge" if (i + k) % 3 else "brick_edge_dark", (a, i * 0.057, z), (b, i * 0.057 + 0.055, z + 0.10))
    return m


def ladder(m, x, height=2.6):
    for s in (-1, 1):
        for side in (-1, 1):
            m.beam("plastic_orange", (x + side * 0.28, 0, s * 0.62), (x + side * 0.20, height, s * 0.06), 0.035, 0.07)
    for i in range(1, 9):
        y = i * height / 9
        t = y / height
        z, w = 0.62 - 0.56 * t, 0.28 - 0.08 * t
        m.beam("steel", (x - w, y, z), (x + w, y, z), 0.07, 0.025)
        if i % 3 == 0:
            m.beam("steel", (x - w, y, -z), (x + w, y, -z), 0.03, 0.02)
    m.box("plastic_red", (x - 0.24, height, -0.16), (x + 0.24, height + 0.04, 0.16))


def start_gate(name, span=8.6):
    """Two stepladders, a plank and a painted bed sheet."""
    m = Mesh(name)
    half = span / 2
    for s in (-1, 1):
        ladder(m, s * half)
    m.box("wood", (-half - 0.5, 2.64, -0.13), (half + 0.5, 2.68, 0.13))
    for side in (1, -1):
        with m.at(yaw=0 if side > 0 else math.pi):
            flat_sign(m, "sign_race", -1.9, 1.9, 1.62, 2.62, 0.135, "fabric_red")
    for k in range(27):                     # bunting
        x = -half + 0.45 + k * (span - 0.9) / 26
        if abs(x) > 2.0:
            y = 2.62 - 0.05 * abs(math.sin(k * 1.1))
            color = ("plastic_red", "plastic_yellow", "plastic_blue", "plastic_green")[k % 4]
            for z in (0.140, -0.140):
                tri = [(x - 0.11, y, z), (x, y - 0.26, z + 0.02 * math.sin(k * 2.0)), (x + 0.11, y, z)]
                m.face(color, tri)
                m.face(color, tri[::-1])
    return m


def lemonade_stand(name):
    m = Mesh(name)
    for i in range(6):
        m.box("wood", (-0.8, 0.05 + i * 0.13, 0.26), (0.8, 0.17 + i * 0.13, 0.285))
    for x in (-0.78, 0.74):
        for z in (-0.28, 0.24):
            m.box("wood_dark", (x, 0, z), (x + 0.045, 0.85 if z < 0 else 2.0, z + 0.045))
    m.box("wood", (-0.88, 0.85, -0.34), (0.88, 0.885, 0.36))
    flat_sign(m, "sign_lemonade", -0.55, 0.55, 0.20, 0.72, 0.295, "wood")
    m.face("fabric_blue", [(-0.95, 1.86, 0.55), (0.95, 1.86, 0.55), (0.95, 2.12, -0.15), (-0.95, 2.12, -0.15)], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
    for x in (-0.76, 0.76):
        m.beam("wood_dark", (x, 0.85, -0.26), (x, 2.10, -0.12), 0.04)
    m.lathe("glass", [(0.085, 0.885), (0.10, 0.95), (0.09, 1.12), (0.07, 1.17), (0.08, 1.19)], 18)
    with m.at(0.4, 0, 0):
        m.lathe("plastic_yellow", [(0.075, 0.885), (0.085, 0.95), (0.08, 1.10), (0, 1.10)], 18)
    for i in range(5):
        with m.at(-0.6 + i * 0.09, 0.885, 0.1 - 0.05 * (i % 2)):
            m.lathe("plastic_red", [(0.026, 0), (0.036, 0.095), (0.032, 0.09), (0.024, 0.01), (0, 0.01)], 14)
    for p in ((-0.2, 0.92, -0.1), (-0.13, 0.92, -0.06), (-0.17, 0.92, 0.0), (-0.16, 0.975, -0.06)):
        m.sphere("plastic_yellow", p, (0.042, 0.034, 0.034), 10)
    return m


def cardboard_box(name, w=0.55, h=0.42, d=0.45):
    """Opened, its flaps hanging; tape down the sides, print on the front."""
    m, a, b, t = Mesh(name), w / 2, d / 2, 0.004
    m.box("cardboard", (-a, 0, -b), (a, h, b), skip="Y")
    for lo, hi in (((-a, 0.02, -b), (-a + t, h, b)), ((a - t, 0.02, -b), (a, h, b)), ((-a, 0.02, -b), (a, h, -b + t)), ((-a, 0.02, b - t), (a, h, b))):
        m.box("cardboard_inside", lo, hi, skip="y")
    m.box("cardboard_inside", (-a, 0.02, -b), (a, 0.024, b), skip="y")
    for k, (p, q, out) in enumerate((((-a, -b), (-a, b), (-1, 0)), ((a, b), (a, -b), (1, 0)), ((-a, b), (a, b), (0, 1)), ((a, -b), (-a, -b), (0, -1)))):
        reach, fall = d * 0.46, (0.55, -0.35, -0.75, 0.25)[k]           # each flap has its own angle
        rows = []
        for f, bend in ((0, 0), (0.45, 0.02), (1, 0.0)):
            out_by, up = reach * f * math.cos(fall), reach * f * math.sin(fall) + bend
            rows.append([(c[0] + out[0] * out_by, h + up, c[1] + out[1] * out_by) for c in (p, q)])
        m.grid("cardboard", rows[::-1])
        m.grid("cardboard_inside", [[(x, y - 0.003, z) for x, y, z in row] for row in rows])
        m.grid("ply_dark", [[(x, y - 0.003, z) for x, y, z in rows[2]], rows[2]])
    for s in (-1, 1):                       # brown tape over the bottom seam
        q = [(-0.03, 0.0, s * (b + 0.001)), (0.03, 0.0, s * (b + 0.001)), (0.03, h * 0.17, s * (b + 0.001)), (-0.03, h * 0.17, s * (b + 0.001))]
        m.face("tape_brown", q if s > 0 else q[::-1])
        q = [(-w * 0.36, h * 0.22, s * (b + 0.0012)), (w * 0.36, h * 0.22, s * (b + 0.0012)), (w * 0.36, h * 0.22 + w * 0.18, s * (b + 0.0012)), (-w * 0.36, h * 0.22 + w * 0.18, s * (b + 0.0012))]
        m.face("sign_box", q if s > 0 else [q[1], q[0], q[3], q[2]], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
    return m


# ---------------------------------------------------------------- toys

def patterned_ball(name, radius, paint, sides=24):
    """paint(direction) -> material, face by face."""
    m = Mesh(name)
    corner = lambda t, a: vec(math.sin(t) * math.cos(-a), -math.cos(t), math.sin(t) * math.sin(-a))
    T, A = np.linspace(0.02, math.pi - 0.02, sides // 2 + 1), np.linspace(0, 2 * math.pi, sides + 1)
    for t0, t1 in zip(T, T[1:]):
        for a0, a1 in zip(A, A[1:]):
            n = [corner(t0, a0), corner(t0, a1), corner(t1, a1), corner(t1, a0)]
            m.face(paint(unit(sum(n))), [p * radius + UP * radius for p in n], normals=n)
    return m


def beach_ball(name, colors, radius=0.17):
    panel = lambda n: "plastic_white" if abs(n[1]) > 0.965 else colors[int((math.atan2(n[2], n[0]) / math.pi + 1) * 3 - 1e-6) % len(colors)]
    return patterned_ball(name, radius, panel)


def soccer_ball(name, ink="plastic_black", radius=0.11):
    g = (1 + math.sqrt(5)) / 2
    corners = np.array([unit(vec(*np.roll([0, a, b * g], k))) for a in (-1, 1) for b in (-1, 1) for k in range(3)])
    return patterned_ball(name, radius, lambda n: ink if (corners @ n).max() > 0.945 else "plastic_white", 40)


def seamed_ball(name, skin, seam, radius, width, sides=36):
    """Tennis balls and basketballs: a seam winding round."""
    def paint(n):
        x, y, z = n
        wound = min(abs(x), abs(y), abs(abs(z) - 0.62 - 0.25 * y * y)) if width < 0.1 else abs(y - 0.55 * math.sin(2 * math.atan2(z, x)))
        return seam if wound < width else skin
    return patterned_ball(name, radius, paint, sides)


def balloon(m, material, top, radius=0.14):
    with m.at(*top):
        m.lathe(material, [(0.012, -radius * 1.42), (0.020, -radius * 1.36), (0.008, -radius * 1.30), (radius * 0.42, -radius * 0.95), (radius * 0.78, -radius * 0.52), (radius * 0.97, -radius * 0.05),
                           (radius * 0.95, radius * 0.38), (radius * 0.70, radius * 0.76), (radius * 0.36, radius * 0.97), (0.001, radius * 1.03)], 20)


def balloons(name, colors, seed, height=1.1):
    """A bunch tied at the origin."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    for k, color in enumerate(colors):
        a, out = k * 2.4, 0.10 + 0.055 * k
        top = vec(math.cos(a) * out, height + 0.16 * (k % 3) + rng.uniform(-0.05, 0.05), math.sin(a) * out)
        balloon(m, "balloon_" + color, top, rng.uniform(0.125, 0.155))
        m.tube("plastic_white", [(0, 0, 0), top * 0.5 + vec(0.02, 0, 0), top - UP * 0.2], 0.0015, 3, caps=False)
    return m


def bicycle(name, color):
    """On its kickstand, leaning a little; it looks along +Z."""
    m, R = Mesh(name), 0.27
    with m.at(roll=0.16):
        for z in (-0.47, 0.47):
            with m.at(0, R, z, roll=math.pi / 2):
                m.lathe("rubber", [(R - 0.036, -0.012), (R - 0.022, -0.021), (R - 0.006, -0.014), (R, 0), (R - 0.006, 0.014), (R - 0.022, 0.021), (R - 0.036, 0.012)], 44)
                m.lathe("chrome", [(R - 0.050, -0.006), (R - 0.046, -0.014), (R - 0.034, -0.014), (R - 0.034, 0.014), (R - 0.046, 0.014), (R - 0.050, 0.006), (R - 0.050, -0.006)], 44)
                for k in range(66):         # knobs
                    a = k * 2 * math.pi / 66
                    m.beam("rubber", (math.cos(a) * (R - 0.004), -0.010, math.sin(a) * (R - 0.004)), (math.cos(a + 0.03) * (R - 0.004), 0.010, math.sin(a + 0.03) * (R - 0.004)), 0.006, 0.008)
                for k in range(28):         # laced: they leave the hub sideways
                    a, side = k * 2 * math.pi / 28, (-1) ** k
                    b = a + 0.75 * (1 if k % 4 < 2 else -1)
                    m.tube("chrome", [(0.024 * math.cos(b), side * 0.026, 0.024 * math.sin(b)), ((R - 0.049) * math.cos(a), 0, (R - 0.049) * math.sin(a))], 0.0011, 3, caps=False)
                m.lathe("chrome", [(0.006, -0.048), (0.012, -0.046), (0.012, -0.030), (0.028, -0.028), (0.028, -0.024), (0.013, -0.020), (0.013, 0.020), (0.028, 0.024), (0.028, 0.028), (0.012, 0.030), (0.012, 0.046), (0.006, 0.048)], 14)
                m.box("lamp_amber", (0.12, -0.004, -0.018), (0.155, 0.004, 0.018))
            arc = np.linspace(-0.3, 2.6, 22) if z < 0 else np.linspace(0.75, 2.35, 15)
            m.grid(color, [[(x, R + (R + 0.020 - 40 * x * x * 0.35) * math.sin(a), z - (R + 0.020 - 40 * x * x * 0.35) * math.cos(a) * (1 if z < 0 else -1) * -1) for x in (0.026, 0.017, 0, -0.017, -0.026)] for a in arc])
            m.grid(color, [[(x, R + (R + 0.018 - 40 * x * x * 0.35) * math.sin(a), z - (R + 0.018 - 40 * x * x * 0.35) * math.cos(a) * (1 if z < 0 else -1) * -1) for x in (-0.026, -0.017, 0, 0.017, 0.026)] for a in arc])
        crank, seat, low, high = vec(0, 0.25, -0.05), vec(0, 0.60, -0.195), vec(0, 0.545, 0.335), vec(0, 0.655, 0.292)
        for a, b, r in ((crank, seat, 0.0155), (crank, low, 0.0175), (seat - [0, 0.05, 0], high - [0, 0.02, 0], 0.0155), (low, high, 0.021)):
            m.tube(color, [a, b], r, 12)
        for p, d in ((crank, vec(1, 0, 0)), (seat - [0, 0.03, 0], unit(seat - crank)), (low, unit(high - low)), (high, unit(high - low))):
            m.tube("chrome", [p - d * (0.036 if p is crank else 0.010), p + d * (0.036 if p is crank else 0.010)], 0.0235, 12)
        for s in (-1, 1):
            for a in (crank, seat - [0, 0.035, 0]):
                m.tube(color, [a + [s * 0.012, 0, 0], (a + vec(0, R, -0.47)) / 2 + [s * 0.034, 0, 0], (s * 0.046, R, -0.47)], [0.011, 0.010, 0.008], 8)
            m.tube(color, [(s * 0.030, 0.55, 0.335), (s * 0.034, 0.45, 0.375), (s * 0.044, R, 0.47)], [0.012, 0.011, 0.008], 8)
            m.tube("steel", [(s * 0.05, R, -0.47), (s * 0.055, 0.60, -0.52)], 0.004, 6)
            m.beam("iron", crank + [s * 0.045, 0, 0], crank + vec(s * 0.055, s * 0.125, s * 0.055), 0.016, 0.009)
            pedal = crank + vec(s * 0.10, s * 0.125, s * 0.055)
            for z in (-0.032, 0.032):
                m.box("plastic_black", pedal + vec(-0.042, -0.009, z - 0.008), pedal + vec(0.042, 0.009, z + 0.008))
                m.box("lamp_amber", pedal + vec(-0.030, -0.006, z * 1.27 - 0.0015), pedal + vec(0.030, 0.006, z * 1.27 + 0.0015))
            m.tube("steel", [pedal - [s * 0.045, 0, 0], pedal + [s * 0.042, 0, 0]], 0.007, 8)
            m.tube("rubber", [(s * 0.215, 0.850, 0.185), (s * 0.222, 0.850, 0.181), (s * 0.305, 0.846, 0.128), (s * 0.312, 0.846, 0.124)], [0.016, 0.0175, 0.0165, 0.018], 10)
            m.tube("chrome", [(s * 0.19, 0.846, 0.205), (s * 0.215, 0.838, 0.225), (s * 0.285, 0.832, 0.180)], [0.007, 0.006, 0.004], 6)
            m.tube("plastic_black", [(s * 0.19, 0.846, 0.21), (s * 0.13, 0.84, 0.33), (s * 0.03, 0.73, 0.36), (0, 0.60, 0.345) if s > 0 else (0, 0.52, 0.10)], 0.0028, 5, caps=False)
            m.tube("chrome", [(s * 0.052, 0.60, -0.52), (s * 0.055, 0.615, -0.30), (s * 0.03, 0.605, -0.215)], 0.005, 6)
        m.tube("chrome", [(0, 0.64, 0.297), (0, 0.735, 0.262), (0, 0.742, 0.275), (0, 0.742, 0.305)], 0.0115, 10)
        m.tube("chrome", [(-0.31, 0.846, 0.125), (-0.20, 0.852, 0.195), (-0.11, 0.80, 0.27), (-0.05, 0.745, 0.305), (0.05, 0.745, 0.305), (0.11, 0.80, 0.27), (0.20, 0.852, 0.195), (0.31, 0.846, 0.125)], 0.0105, 10)
        for z in np.linspace(-0.62, -0.32, 5):                                  # the rack
            m.tube("chrome", [(-0.052, 0.605 - 0.00 * z, z), (0.052, 0.605, z)], 0.004, 6)
        for s in (-1, 1):
            m.tube("chrome", [(s * 0.052, 0.603, -0.63), (s * 0.052, 0.603, -0.30)], 0.005, 6)
        m.box("lamp_red", (-0.018, 0.50, -0.76), (0.018, 0.535, -0.745))
        with m.at(0, 0.655, 0.375):                                             # its headlamp
            m.tube("chrome", [(0, 0, -0.045), (0, 0, -0.030), (0, 0, 0.010), (0, 0, 0.015)], [0.010, 0.026, 0.034, 0.034], 14, caps=False)
            m.tube("lamp_glass", [(0, 0, 0.008), (0, 0, 0.018)], [0.033, 0.020], 14)
        m.tube("chrome", [seat - [0, 0.02, 0], seat + vec(0, 0.105, -0.04)], 0.0125, 10)
        rows = []
        for t, half, y in ((-0.125, 0.030, 0.012), (-0.11, 0.066, 0.020), (-0.07, 0.074, 0.020), (-0.02, 0.055, 0.012), (0.04, 0.028, 0.009), (0.10, 0.017, 0.010), (0.125, 0.008, 0.004)):
            rows.append([(half * math.cos(a), 0.722 + y + 0.018 * math.sin(a) if math.sin(a) > 0 else 0.722 + y + 0.030 * math.sin(a), -0.235 + t) for a in np.linspace(0, 2 * math.pi, 14, endpoint=False)])
        m.grid("rubber", rows, closed=True)
        m.face("rubber", rows[0][::-1])
        m.face("rubber", rows[-1])
        for s in (-1, 1):                                                       # its springs
            m.tube("chrome", [(s * 0.035 + 0.011 * math.cos(a), 0.672 + a * 0.0011, -0.31 + 0.011 * math.sin(a)) for a in np.linspace(0, 31, 60)], 0.0022, 4, caps=False)
        with m.at(0.048, 0.25, -0.05, roll=math.pi / 2):                        # chainring, guard
            m.lathe("chrome", [(0.062, -0.002), (0.076, -0.002), (0.076, 0.002), (0.062, 0.002)], 30)
            for k in range(5):
                a = k * 2 * math.pi / 5
                m.beam("chrome", (0, 0, 0), (0.066 * math.cos(a), 0, 0.066 * math.sin(a)), 0.012, 0.004)
            for k in range(30):
                a = k * 2 * math.pi / 30
                m.beam("chrome", (0.074 * math.cos(a), 0, 0.074 * math.sin(a)), (0.082 * math.cos(a), 0, 0.082 * math.sin(a)), 0.005, 0.003)
        for up in (-1, 1):                                                      # chain, link by link
            a, b = vec(0.048, 0.25 + up * 0.080, -0.05), vec(0.048, R + up * 0.030, -0.47)
            for k in range(34):
                p, q = a + (b - a) * k / 34, a + (b - a) * (k + 0.86) / 34
                m.beam("steel", p, q, 0.007 if k % 2 else 0.0045, 0.006)
        with m.at(0.048, R, -0.47, roll=math.pi / 2):
            m.lathe("steel", [(0.010, -0.002), (0.032, -0.002), (0.032, 0.002), (0.010, 0.002)], 16)
    m.tube("chrome", [(-0.02, 0.24, -0.15), (-0.12, 0.075, -0.17), (-0.170, 0.006, -0.175), (-0.195, 0.004, -0.175)], 0.0065, 8)
    return m


def tricycle(name):
    m = Mesh(name)
    wheel(m, 0, 0.16, 0.30, 0.16, 0.045, "plastic_white")
    for s in (-1, 1):
        wheel(m, s * 0.19, 0.10, -0.24, 0.10, 0.045, "plastic_white")
        m.beam("plastic_yellow", (0, 0.16, 0.30), (s * 0.12, 0.16, 0.30), 0.03)
    m.tube("plastic_red", [(0, 0.16, 0.30), (0, 0.34, 0.24), (0, 0.50, 0.19)], 0.014, 8)
    m.tube("chrome", [(-0.17, 0.50, 0.14), (0, 0.51, 0.19), (0.17, 0.50, 0.14)], 0.011, 8)
    m.tube("plastic_red", [(0, 0.36, 0.23), (0, 0.22, 0.02), (0, 0.13, -0.24)], 0.02, 8)
    m.beam("steel", (-0.19, 0.10, -0.24), (0.19, 0.10, -0.24), 0.018)
    m.sphere("plastic_blue", (0, 0.27, -0.06), (0.10, 0.03, 0.12), 14)
    m.box("plastic_red", (-0.15, 0.12, -0.33), (0.15, 0.14, -0.15))
    return m


def lawnmower(name):
    """A push mower with a season behind it. It looks along +Z."""
    m, rng = Mesh(name), np.random.default_rng(231)
    deck = rounded(0.265, 0.33, 0.13, 8)
    shell(m, "enamel_red", deck, [(0.985, 0.055), (1.0, 0.060), (1.0, 0.150), (0.985, 0.166), (0.94, 0.176), (0.80, 0.182), (0.76, 0.190), (0.72, 0.212), (0.68, 0.218), (0.45, 0.220)])
    shell(m, "underbody", deck[::-1] * 0.985, [(1, 0.16), (1, 0.056)], cap=False)
    m.face("underbody", np.stack([deck[:, 0] * 0.98, np.full(len(deck), 0.12), deck[:, 1] * 0.98], 1))
    for x in (-0.12, 0.12):                 # ribs pressed in the deck
        m.tube("enamel_red", [(x * 1.25, 0.176, 0.27), (x * 1.6, 0.180, 0.10), (x * 1.6, 0.180, -0.12), (x * 1.25, 0.176, -0.27)], 0.009, 8)
    chute = [(0.235, 0.165, 0.13), (0.235, 0.165, -0.11), (0.375, 0.075, -0.15), (0.375, 0.075, 0.17)]
    m.face("plastic_black", chute[::-1] if cross(np.subtract(chute[1], chute[0]), np.subtract(chute[2], chute[0]))[1] < 0 else chute)
    m.face("plastic_black", [np.subtract(p, (0, 0.006, 0)) for p in (chute if cross(np.subtract(chute[1], chute[0]), np.subtract(chute[2], chute[0]))[1] < 0 else chute[::-1])])
    for z in (0.13, -0.11):
        side = [(0.235, 0.165, z), (0.375, 0.075, z * 1.33), (0.375, 0.055, z * 1.33), (0.235, 0.075, z)]
        m.face("plastic_black", side)
        m.face("plastic_black", side[::-1])
    m.tube("steel", [(0.240, 0.170, -0.13), (0.240, 0.170, 0.15)], 0.005, 6)
    for x in (-1, 1):
        for z in (-0.255, 0.255):
            tyre(m, x * 0.300, 0.098, z, 0.098, 0.046, 20, "plastic_white")
            m.beam("steel", (x * 0.262, 0.098, z), (x * 0.262, 0.175, z - 0.05), 0.026, 0.004)       # the height lever
            m.sphere("plastic_black", (x * 0.265, 0.192, z - 0.062), (0.009, 0.014, 0.009), 8)
    for k in range(9):                      # the cylinder's fins
        shell(m, "steel_worn", rounded(0.075, 0.068, 0.012, 3) + [0.0, 0.115], [(0.98, 0.240 + 0.011 * k), (1, 0.241 + 0.011 * k), (1, 0.244 + 0.011 * k), (0.98, 0.245 + 0.011 * k)])
    shell(m, "steel_worn", rounded(0.060, 0.055, 0.012, 3) + [0.0, 0.115], [(1, 0.215), (1, 0.345), (0.9, 0.350)])
    shell(m, "steel_worn", rounded(0.105, 0.105, 0.03, 4), [(1, 0.216), (1, 0.262), (0.95, 0.272)])
    m.tube("iron", [(0, 0.325, 0.185), (0, 0.325, 0.215)], 0.008, 6)            # the plug and its wire
    m.tube("rubber", [(0, 0.325, 0.205), (0, 0.327, 0.235), (-0.05, 0.345, 0.225), (-0.10, 0.340, 0.12)], [0.010, 0.010, 0.004, 0.004], 7)
    m.lathe("plastic_black", [(0.112, 0.268), (0.118, 0.272), (0.118, 0.345), (0.112, 0.362), (0.092, 0.372), (0.088, 0.380), (0.070, 0.384), (0.001, 0.385)], 30)
    for k in range(18):                     # the slots of the starter
        a = k * 2 * math.pi / 18
        m.beam("grille", (0.078 * math.cos(a), 0.3835, 0.078 * math.sin(a)), (0.030 * math.cos(a), 0.3855, 0.030 * math.sin(a)), 0.006, 0.003)
    m.lathe("enamel_red", [(0.024, 0.384), (0.024, 0.390), (0.001, 0.391)], 16)
    with m.at(-0.135, 0.285, -0.01):        # tank, its cap
        shell(m, "enamel_red", rounded(0.038, 0.085, 0.022, 5), [(0.93, 0), (1, 0.010), (1, 0.072), (0.92, 0.084)])
        m.cylinder("plastic_black", (0, 0.084, 0.035), 0.021, 0.016, 14)
    with m.at(0.150, 0.262, 0.045):         # muffler
        shell(m, "steel", rounded(0.028, 0.058, 0.012, 4), [(0.95, 0), (1, 0.006), (1, 0.068), (0.95, 0.074)])
        for k in range(5):
            m.box("grille", (0.0275, 0.014 + 0.011 * k, -0.040), (0.0292, 0.019 + 0.011 * k, 0.040))
    with m.at(0.115, 0.270, -0.105, 0.6):   # air filter
        shell(m, "plastic_black", rounded(0.042, 0.050, 0.016, 4), [(1, 0), (1, 0.060), (0.9, 0.070)])
        m.cylinder("chrome", (0, 0.070, 0), 0.006, 0.010, 6)
    m.tube("steel", [(-0.075, 0.225, -0.095), (-0.075, 0.300, -0.115)], 0.010, 8)       # dipstick
    m.cylinder("plastic_yellow", (-0.075, 0.298, -0.115), 0.014, 0.014, 10)
    for s in (-1, 1):
        m.tube("chrome", [(s * 0.225, 0.165, -0.275), (s * 0.235, 0.300, -0.375), (s * 0.235, 0.620, -0.680)], 0.0115, 10)
        m.tube("chrome", [(s * 0.218, 0.560, -0.625), (s * 0.218, 0.930, -0.980), (s * 0.200, 0.965, -1.020), (s * 0.160, 0.972, -1.030)], 0.0115, 10)
        m.box("steel", (s * 0.212, 0.150, -0.300), (s * 0.236, 0.200, -0.255))
        for t in (0.575, 0.610):            # butterfly nuts
            p = vec(s * 0.244, t, -0.64 - (t - 0.575))
            m.cylinder("steel", p - [0, 0.006, 0], 0.008, 0.012, 8)
            m.beam("plastic_black", p + [s * 0.012, -0.018, 0], p + [s * 0.012, 0.018, 0], 0.012, 0.007)
    m.tube("chrome", [(-0.170, 0.971, -1.029), (0.170, 0.971, -1.029)], 0.0115, 10)
    m.tube("rubber", [(-0.165, 0.971, -1.029), (0.165, 0.971, -1.029)], 0.0165, 12)
    m.tube("chrome", [(-0.216, 0.740, -0.800), (0.216, 0.740, -0.800)], 0.0095, 8)
    m.tube("steel", [(-0.215, 0.875, -0.930), (-0.190, 0.935, -0.945), (-0.15, 0.945, -0.960), (0.15, 0.945, -0.960), (0.190, 0.935, -0.945), (0.215, 0.875, -0.930)], 0.0045, 6)      # the bar you hold
    m.tube("plastic_black", [(0.212, 0.875, -0.930), (0.226, 0.62, -0.70), (0.222, 0.36, -0.44), (0.12, 0.27, -0.22), (0.10, 0.28, -0.13)], 0.0035, 5)
    m.tube("linen", [(0.0, 0.350, -0.115), (0.10, 0.52, -0.42), (0.200, 0.705, -0.770)], 0.0022, 5)      # the cord, and its handle
    m.beam("plastic_black", (0.170, 0.715, -0.775), (0.235, 0.700, -0.768), 0.014, 0.018)
    rows = []                               # the bag sags behind the deck
    for t, half, low, high in ((-0.27, 0.13, 0.13, 0.30), (-0.32, 0.165, 0.10, 0.40), (-0.42, 0.185, 0.075, 0.455), (-0.55, 0.190, 0.065, 0.470), (-0.68, 0.180, 0.080, 0.450), (-0.76, 0.150, 0.115, 0.400), (-0.79, 0.090, 0.18, 0.33)):
        a = np.linspace(0, 2 * math.pi, 28, endpoint=False)
        c, s = np.cos(a), np.sin(a)
        square = (np.abs(c) ** 4 + np.abs(s) ** 4) ** -0.25
        crease = 1 + 0.018 * np.sin(5 * a + 14 * t) + 0.012 * np.sin(11 * a - 31 * t)
        rows.append(np.stack([half * c * square * crease, (low + high) / 2 + (high - low) / 2 * s * square * crease, np.full(28, t) + 0.008 * np.sin(4 * a)], 1))
    facing = np.cross(rows[1][1] - rows[1][0], rows[2][0] - rows[1][0])[0] > 0
    rows = rows if facing else [r[::-1] for r in rows]
    m.grid("canvas_dark", rows, closed=True)
    m.face("canvas_dark", rows[-1])
    m.face("canvas_dark", rows[-1][::-1])
    m.tube("steel", [(-0.17, 0.27, -0.30), (-0.17, 0.455, -0.36), (0.17, 0.455, -0.36), (0.17, 0.27, -0.30)], 0.006, 6)
    for _ in range(90):                     # clippings
        a, f = rng.uniform(0, 6.28), rng.uniform(0.62, 0.97)
        x, z = 0.262 * f * math.cos(a), 0.325 * f * math.sin(a)
        d, y = vec(math.cos(a * 7), 0, math.sin(a * 7)) * 0.012, 0.187 if f > 0.75 else 0.222
        m.face("blade", [vec(x, y, z) - d, vec(x, y + 0.002, z) + cross(UP, d) * 0.14, vec(x, y + 0.004, z) + d])
    return m


# ---------------------------------------------------------------- garden

def stone(m, x, y, z, yaw, length, height, depth, seed):
    """A split block of a dry wall: rough faces, worn edges."""
    rng = np.random.default_rng(seed)
    material = ("stone", "stone_warm", "stone_dark", "stone")[seed * 7 % 4]
    l, h, d, worn = length / 2 - 0.004, height - 0.006, depth / 2, 0.016
    with m.at(x, y, z, yaw):
        rings = []
        for up, inset in ((0, worn), (worn, 0), (h - worn, 0), (h, worn)):
            bulge = rng.uniform(-0.006, 0.010, 4)
            a, b = l - inset * 0.6, d - inset
            rings.append([(-a, up, b + bulge[0]), (0, up, b + bulge[1]), (a, up, b + bulge[0]), (a, up, -b - bulge[2]), (0, up, -b - bulge[3]), (-a, up, -b - bulge[2])])
        for low, top in zip(rings, rings[1:]):
            for k in range(6):
                m.face(material, [low[k], low[(k + 1) % 6], top[(k + 1) % 6], top[k]])
        m.face(material, rings[-1])


def terrace_deck(name, w, l, under):
    """Level boards on posts, half sizes w and l, with two steps towards +Z. under: the ground's height at (x, z)."""
    m = Mesh(name)
    for k, z in enumerate(np.arange(-l, l - 0.05, 0.145)):
        cut = -w + 2 * w * (0.35 + 0.3 * (k % 3) / 2)       # boards end over a joist
        for a, b in ((-w, cut - 0.002), (cut + 0.002, w)):
            m.box("wood_grey", (a, -0.032, z + 0.003), (b, 0, z + 0.140), skip="y")
    for s in (-1, 1):
        m.box("wood_dark", (-w, -0.22, s * (l - 0.05)), (w, -0.034, s * (l - 0.01)))
        m.box("wood_dark", (s * (w - 0.05), -0.22, -l), (s * (w - 0.01), -0.034, l))
    edge = [((x, s * (l - 0.03)), (1, 0)) for s in (-1, 1) for x in np.arange(-w + 0.05, w - 0.04, 0.115)] + [((s * (w - 0.03), z), (0, 1)) for s in (-1, 1) for z in np.arange(-l + 0.05, l - 0.04, 0.115)]
    for (x, z), (along, _) in edge:         # the skirt goes down to the lawn
        foot, h = under(x, z) - 0.06, (0.04, 0.009) if along else (0.009, 0.04)
        if foot < -0.27:
            m.box("wood_grey", (x - h[0], foot, z - h[1]), (x + h[0], -0.20, z + h[1]))
    for x in (-w + 0.1, -w / 3, w / 3, w - 0.1):
        for z in (-l + 0.1, l - 0.1):
            m.box("wood_dark", (x - 0.05, min(under(x, z), -0.1) - 0.2, z - 0.05), (x + 0.05, -0.04, z + 0.05))
    posts = [(-w + 0.06, z) for z in (-l + 0.06, 0, l - 0.06)] + [(w - 0.06, z) for z in (-l + 0.06, 0, l - 0.06)] + [(s * 1.1, l - 0.06) for s in (-1, 1)] + [(s * 2.7, l - 0.06) for s in (-1, 1)]
    for x, z in posts:
        m.box("wood", (x - 0.045, 0, z - 0.045), (x + 0.045, 0.92, z + 0.045))
        m.box("wood", (x - 0.06, 0.92, z - 0.06), (x + 0.06, 0.945, z + 0.06))
    for s in (-1, 1):
        for a, b in (((s * (w - 0.06), -l + 0.06), (s * (w - 0.06), l - 0.06)), ((s * 1.1, l - 0.06), (s * (w - 0.06), l - 0.06))):
            for y, thick in ((0.12, 0.05), (0.84, 0.06)):
                m.beam("wood", (a[0], y, a[1]), (b[0], y, b[1]), 0.04, thick)
            n = int(math.hypot(b[0] - a[0], b[1] - a[1]) / 0.12)
            for i in range(1, n):
                x, z = a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n
                m.box("wood", (x - 0.014, 0.14, z - 0.014), (x + 0.014, 0.82, z + 0.014), skip="yY")
    drop = -under(0, l + 0.5)
    steps = max(1, math.ceil(drop / 0.18) - 1)
    for k in range(steps):
        y, z = -drop * (k + 1) / (steps + 1), l + 0.28 * k
        m.box("wood_grey", (-1.0, y - 0.035, z), (1.0, y, z + 0.29))
        m.box("wood_dark", (-0.98, -drop - 0.08, z + 0.02), (0.98, y - 0.035, z + 0.26), skip="Y")
    return m


def sleepers(name, w, l):
    """Old railway timber around a bed of half sizes w and l."""
    m = Mesh(name)
    for s in (-1, 1):
        for k, x in enumerate(np.arange(-w, w - 0.1, 2 * w / 4)):
            m.box("wood_dark" if k % 2 else "wood_grey", (x + 0.006, -0.15, s * l - 0.08), (x + 2 * w / 4 - 0.006, 0.115 - 0.008 * (k % 3), s * l + 0.08))
        for k, z in enumerate((-l + 0.08, 0.0)):
            m.box("wood_grey" if k else "wood_dark", (s * w - 0.08, -0.15, z + 0.006), (s * w + 0.08, 0.110, z + l - 0.086))
    return m


def fence_panel(name, width=2.4, height=1.8, seed=0, missing=()):
    """Weathered dog-ear boards; missing: boards left out."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    m.box("wood_grey", (-width / 2 - 0.05, -0.3, -0.05), (-width / 2 + 0.05, height + 0.06, 0.05))
    m.box("wood_grey", (-width / 2 - 0.065, height + 0.06, -0.065), (-width / 2 + 0.065, height + 0.09, 0.065))
    for y in (0.28, 0.95, height - 0.25):
        m.box("wood_grey", (-width / 2 + 0.05, y, -0.055), (width / 2 - 0.05, y + 0.085, -0.018))
    count = int((width - 0.1) / 0.148)
    for i in range(count):
        if i in missing:
            continue
        x0 = -width / 2 + 0.055 + i * 0.148
        x1, h, d = x0 + 0.139, height + rng.uniform(-0.03, 0.02), rng.uniform(0, 0.006)
        outline = [(x0, 0.03), (x1, 0.03), (x1, h - 0.035), (x1 - 0.035, h), (x0 + 0.035, h), (x0, h - 0.035)]
        front, back = d, d - 0.018
        m.face("wood_grey", [(x, y, front) for x, y in outline], grain=UP)
        m.face("wood_grey", [(x, y, back) for x, y in outline[::-1]], grain=UP)
        for (ax, ay), (bx, by) in zip(outline, outline[1:] + outline[:1]):
            m.face("wood_grey", [(ax, ay, back), (bx, by, back), (bx, by, front), (ax, ay, front)], grain=UP)
    return m


def picket_panel(name, width=2.0):
    m = Mesh(name)
    for y in (0.22, 0.62):
        m.box("paint_white", (-width / 2, y, -0.045), (width / 2, y + 0.06, -0.012))
    m.box("paint_white", (-width / 2 - 0.045, -0.2, -0.05), (-width / 2 + 0.045, 0.95, 0.04))
    m.sphere("paint_white", (-width / 2, 0.99, -0.005), 0.05, 10)
    for i in range(int(width / 0.125)):
        x = -width / 2 + 0.085 + i * 0.125
        outline = [(x, 0.05), (x + 0.07, 0.05), (x + 0.07, 0.80), (x + 0.035, 0.87), (x, 0.80)]
        m.face("paint_white", [(a, b, 0.008) for a, b in outline])
        m.face("paint_white", [(a, b, -0.012) for a, b in outline[::-1]])
        for (ax, ay), (bx, by) in zip(outline, outline[1:] + outline[:1]):
            m.face("paint_white", [(ax, ay, -0.012), (bx, by, -0.012), (bx, by, 0.008), (ax, ay, 0.008)])
    return m


def picnic_table(name):
    m = Mesh(name)
    for i in range(5):
        m.box("wood", (-0.92, 0.72, -0.37 + i * 0.15), (0.92, 0.76, -0.23 + i * 0.15))
    for z in (-0.72, 0.72):
        for i in (0, 1):
            m.box("wood", (-0.92, 0.42, z - 0.14 + i * 0.145), (0.92, 0.46, z - 0.005 + i * 0.145))
    for x in (-0.62, 0.62):
        for s in (-1, 1):
            m.beam("wood", (x, 0, s * 0.68), (x, 0.72, s * 0.22), 0.04, 0.10)
        m.beam("wood", (x + 0.04, 0.38, -0.86), (x + 0.04, 0.38, 0.86), 0.04, 0.09)
        m.beam("wood", (x + 0.04, 0.68, -0.36), (x + 0.04, 0.68, 0.36), 0.04, 0.07)
        for s in (-1, 1):                   # bolts
            for y, z in ((0.38, 0.45), (0.68, 0.25)):
                m.sphere("steel_worn", (x + (0.065 if x > 0 else -0.022), y, s * z), (0.008, 0.014, 0.014), 8)
    with m.at(0.3, 0.76, 0.1):
        m.lathe("plastic_blue", [(0.09, 0), (0.12, 0.012), (0.11, 0.012), (0, 0.006)], 20)
        m.sphere("plastic_red", (0.02, 0.05, 0), 0.04, 10)
    with m.at(-0.35, 0.76, -0.08):
        m.lathe("plastic_white", [(0.05, 0), (0.08, 0.10), (0.09, 0.22), (0.08, 0.21), (0.045, 0.01), (0, 0.01)], 18)
    return m


def grill(name):
    m = Mesh(name)
    m.lathe("plastic_black", [(0.03, 0.55), (0.18, 0.60), (0.27, 0.72), (0.285, 0.80)], 24)
    m.lathe("plastic_red", [(0.29, 0.80), (0.285, 0.86), (0.22, 0.99), (0.10, 1.06), (0.01, 1.07)], 24)
    m.tube("wood_dark", [(-0.07, 1.06, 0), (-0.06, 1.11, 0), (0.06, 1.11, 0), (0.07, 1.06, 0)], 0.012, 8)
    for a in (0.5, 2.6, 4.7):
        m.tube("steel", [(0.15 * math.cos(a), 0.62, 0.15 * math.sin(a)), (0.33 * math.cos(a), 0.02, 0.33 * math.sin(a))], 0.012, 8)
    m.lathe("steel", [(0.02, 0.28), (0.18, 0.30), (0.19, 0.32), (0.02, 0.29)], 20)
    m.box("wood", (0.28, 0.74, -0.18), (0.62, 0.77, 0.18))
    return m


def lawn_chair(name, fabric):
    m = Mesh(name)
    for s in (-0.27, 0.27):
        m.tube("chrome", [(s, 0, 0.26), (s, 0.40, 0.24), (s, 0.58, 0.20), (s, 0.60, -0.18), (s, 0, -0.30)], 0.011, 8)
        m.tube("chrome", [(s, 0.36, 0.24), (s, 0.34, -0.16), (s, 0.92, -0.38)], 0.011, 8)
        m.box("plastic_white", (s - 0.025, 0.605, -0.16), (s + 0.025, 0.625, 0.20))
    m.face(fabric, [(-0.26, 0.365, 0.24), (0.26, 0.365, 0.24), (0.26, 0.345, -0.16), (-0.26, 0.345, -0.16)], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
    m.face(fabric, [(-0.26, 0.36, -0.165), (0.26, 0.36, -0.165), (0.26, 0.90, -0.37), (-0.26, 0.90, -0.37)], uv=[(0, 1), (1, 1), (1, 0), (0, 0)])
    return m


def raised_bed(name, length=2.2, width=1.0):
    m = Mesh(name)
    x, z = length / 2, width / 2
    for i in range(2):
        y = i * 0.15
        for s in (-1, 1):
            m.box("wood_grey", (-x, y, s * z), (x, y + 0.145, s * (z - 0.04)))
            m.box("wood_grey", (s * x, y, -z + 0.04), (s * (x - 0.04), y + 0.145, z - 0.04))
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.box("wood_grey", (sx * (x - 0.04), 0, sz * (z - 0.04)), (sx * (x - 0.12), 0.33, sz * (z - 0.12)))
    n = 12
    m.grid("soil", [[(-x + 0.03 + (length - 0.06) * i / n, 0.235 + 0.02 * math.sin(i * 2.1 + j), z - 0.03 - (width - 0.06) * j / 6) for i in range(n + 1)] for j in range(7)])
    return m


def chain(m, a, b, link=0.036):
    """Every other link is turned a quarter."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    down = unit(b - a)
    sides = unit(cross(down, [1, 0, 0])), [1.0, 0, 0]
    for k in range(int(np.linalg.norm(b - a) / link)):
        c, side = a + down * link * (k + 0.5), np.asarray(sides[k % 2])
        m.tube("steel", [c + down * y + side * x for x, y in ((0.009, -0.012), (0.009, 0.012), (0, 0.023), (-0.009, 0.012), (-0.009, -0.012), (0, -0.023), (0.009, -0.012))], 0.0028, 3, caps=False)


def swing_set(name):
    m = Mesh(name)
    for x in (-1.6, 1.6):
        for s in (-1, 1):
            m.tube("plastic_green", [(x, 0, s * 0.95), (x * 0.94, 2.25, 0)], 0.028, 12)
            m.lathe_at("rubber", (x, 0, s * 0.95), [(0.036, 0), (0.036, 0.06), (0.028, 0.07)], 12)
        m.beam("plastic_green", (x * 0.97, 0.95, -0.55), (x * 0.97, 0.95, 0.55), 0.035)
        m.box("steel_worn", (x * 0.94 - 0.05, 2.16, -0.06), (x * 0.94 + 0.05, 2.22, 0.06))
        for s in (-1, 1):
            m.sphere("steel", (x * 0.97, 0.95, s * 0.575), 0.013, 6)
    m.tube("plastic_yellow", [(-1.6, 2.25, 0), (1.6, 2.25, 0)], 0.032, 14)
    for x, push in ((-0.75, 0.22), (0.45, -0.08)):
        for s in (-0.21, 0.21):
            m.lathe_at("steel_worn", (x + s, 2.20, 0), [(0.004, 0), (0.014, 0.008), (0.014, 0.03), (0.004, 0.035)], 8)
            chain(m, (x + s, 2.20, 0), (x + s, 0.53, push))
            m.tube("steel_worn", [(x + s, 0.485, push - 0.07), (x + s, 0.545, push), (x + s, 0.485, push + 0.07)], 0.005, 6)
        u = np.linspace(-0.22, 0.22, 11)
        for y, turn in ((0.478, 1), (0.460, -1)):       # a rubber sling
            m.grid("plastic_red", [[(x + a, y + 0.07 * (a / 0.22) ** 2 - 0.004 * (abs(z) > 0.08), push + z) for a in u] for z in (0.09, 0.08, -0.08, -0.09)[::turn]])
        for z in (-0.09, 0.09):
            m.tube("plastic_red", [(x + a, 0.469 + 0.07 * (a / 0.22) ** 2, push + z) for a in u], 0.009, 8)
    return m


def slide(name):
    m = Mesh(name)
    path = [(1.55 - 2.3 * t, 1.40 - 1.22 * (t * 1.05 if t < 0.85 else 0.8925 + (t - 0.85) * 0.5)) for t in np.linspace(0, 1, 14)]
    section = [(-0.27, 0.13), (-0.24, 0.02), (-0.15, 0), (0.15, 0), (0.24, 0.02), (0.27, 0.13)]
    rows = [[(s, y + h, z) for s, h in section] for z, y in path]
    m.grid("plastic_yellow", rows)
    m.grid("plastic_yellow", [[(s, y - 0.012, z) for s, y, z in r[::-1]] for r in rows])
    for s in (-0.25, 0.25):
        m.tube("plastic_red", [(s, 0, 2.10), (s, 1.42, 1.60), (s, 1.85, 1.48), (s, 1.80, 1.30)], 0.018, 8)
        m.tube("plastic_red", [(s, 1.05, 0.98), (s, 0, 0.98)], 0.016, 8)
        m.tube("plastic_yellow", [(s * 1.07, y + 0.132, z) for z, y in path], 0.017, 10)        # the rolled edge
        for foot in (2.10, 0.98):
            m.lathe_at("rubber", (s, 0, foot), [(0.05, 0), (0.05, 0.012), (0.026, 0.03), (0.022, 0.06)], 12)
        for y, z in ((1.05, 0.98), (1.38, 1.61)):
            m.sphere("steel", (s * 1.08, y, z), 0.014, 6)
        m.tube("plastic_red", [(s, 0.42, 1.95), (s, 0.52, 0.98)], 0.011, 8)
    m.tube("plastic_red", [(-0.25, 0.52, 0.98), (0.25, 0.52, 0.98)], 0.011, 8)
    for i in range(1, 6):
        m.beam("plastic_red", (-0.25, i * 0.25, 2.10 - i * 0.088), (0.25, i * 0.25, 2.10 - i * 0.088), 0.07, 0.025)
    return m


def trampoline(name):
    """Cars land on it, or go under it between its feet. Four legs, one of them behind the ramp."""
    m, (radius, high) = Mesh(name), HOP
    pad, bed = radius - 0.34, high - 0.02
    m.lathe("plastic_black", [(pad + 0.02, bed), (0.01, bed)], 48)
    m.lathe("plastic_black", [(0.01, bed - 0.01), (pad + 0.02, bed - 0.01)], 48)
    m.lathe("plastic_blue", [(radius - 0.01, high - 0.05), (radius + 0.02, high - 0.035), (radius + 0.02, high + 0.01), (radius - 0.02, high + 0.03), (pad + 0.02, high + 0.03), (pad, high), (pad + 0.02, high - 0.03)], 64)
    m.tube("steel", ring(radius - 0.05, high - 0.06, 48), 0.028, 10, caps=False)
    for k in range(4):
        p, q = (vec(math.cos(t), 0, math.sin(t)) * (radius - 0.05) for t in (k * math.pi / 2 - HOP_LEG, k * math.pi / 2 + HOP_LEG))
        m.tube("steel_worn", [p + UP * (high - 0.07), p + UP * 0.03, q + UP * 0.03, q + UP * (high - 0.07)], 0.025, 10)
        for leg in (p, q):
            m.lathe_at("steel", leg + UP * 0.26, [(0.025, 0), (0.032, 0.004), (0.032, 0.12), (0.025, 0.124)], 12)
    for k in range(96):                     # springs, and the ties of the pad
        out = vec(math.cos(k * math.pi / 48), 0, math.sin(k * math.pi / 48))
        m.tube("steel", [out * pad + UP * (bed - 0.004), out * (radius - 0.06) + UP * (high - 0.055)], 0.009, 5, caps=False)
        if k % 8 == 4:
            m.tube("plastic_blue", [out * (radius + 0.022) + UP * high, out * (radius + 0.026) + UP * (high - 0.10), out * (radius - 0.02) + UP * (high - 0.15)], 0.006, 5)
    return m


HOP_LEG = 0.45                              # half the angle between its two feet: a metre stays open beside the ramp


def kiddie_pool(name, radius=0.95):
    m = Mesh(name)
    m.lathe("plastic_blue", [(radius - 0.03, 0), (radius, 0.03), (radius + 0.03, 0.22), (radius + 0.05, 0.24), (radius + 0.02, 0.26), (radius - 0.02, 0.24), (radius - 0.06, 0.03)], 40)
    m.lathe("pool_water", [(radius - 0.02, 0.17), (0.01, 0.17)], 40)
    for k in range(12):
        a = k * math.pi / 6
        m.sphere("plastic_yellow" if k % 2 else "plastic_pink", ((radius + 0.015) * math.cos(a), 0.12, (radius + 0.015) * math.sin(a)), 0.035, 8)
    with m.at(0.3, 0.17, 0.2):              # toy boat
        m.sphere("plastic_red", (0, 0.01, 0), (0.06, 0.035, 0.13), 12)
        m.box("plastic_white", (-0.03, 0.03, -0.05), (0.03, 0.09, 0.03))
        m.cylinder("plastic_yellow", (0, 0.09, -0.02), 0.014, 0.05, 8)
    return m


def doghouse(name):
    m = Mesh(name)
    X, Z, H, R = 0.42, 0.52, 0.55, 0.88
    for s in (-1, 1):
        m.box("paint_clay", (s * X, 0.05, -Z), (s * (X - 0.025), H, Z))
        top = [(s * (X + 0.10), H - 0.07, -Z - 0.10), (s * (X + 0.10), H - 0.07, Z + 0.10), (0, R, Z + 0.10), (0, R, -Z - 0.10)]
        m.face("roof_brown", top[::-1] if s > 0 else top)
        low = [(x, y - 0.03, z) for x, y, z in top]
        m.face("wood", low if s > 0 else low[::-1])
        for z in (-Z - 0.10, Z + 0.10):
            m.beam("paint_white", (s * (X + 0.10), H - 0.09, z), (0, R - 0.02, z), 0.025, 0.06)
        m.face("paint_clay", [(s * X, 0.05, Z), (s * X, H, Z), (s * 0.19, H, Z), (s * 0.19, 0.05, Z)] if s < 0 else [(0.19, 0.05, Z), (X, 0.05, Z), (X, H, Z), (0.19, H, Z)])
    m.face("paint_clay", [(-X, H, Z), (X, H, Z), (0, R - 0.03, Z)])
    m.face("paint_clay", [(X, 0.05, -Z), (-X, 0.05, -Z), (-X, H, -Z), (0, R - 0.03, -Z), (X, H, -Z)])
    m.face("wood", [(-X, 0.05, -Z + 0.012), (X, 0.05, -Z + 0.012), (X, H, -Z + 0.012), (0, R - 0.03, -Z + 0.012), (-X, H, -Z + 0.012)])
    m.box("wood", (-X, 0.02, -Z), (X, 0.05, Z))
    for s in (-1, 1):                       # trim, and a name over the door
        m.box("paint_white", (s * 0.19, 0.05, Z), (s * 0.235, H, Z + 0.014))
        m.box("paint_white", (s * (X - 0.04), 0.03, Z), (s * (X + 0.006), H - 0.03, Z + 0.012))
    m.box("paint_white", (-0.235, H - 0.045, Z), (0.235, H, Z + 0.016))
    flat_sign(m, "sign_rex", -0.13, 0.13, H + 0.05, H + 0.15, Z + 0.012, "wood")
    for k in range(1, 7):                   # courses of shingles
        t = k / 7
        for s in (-1, 1):
            x, y = s * (X + 0.10) * (1 - t), H - 0.07 + (R - H + 0.07) * t
            m.beam("roof_brown", (x, y + 0.004, -Z - 0.10), (x, y + 0.004, Z + 0.10), 0.020, 0.012)
    m.beam("roof_brown", (0, R + 0.004, -Z - 0.11), (0, R + 0.004, Z + 0.11), 0.07, 0.018)
    for k, (x, z, r) in enumerate(((-0.12, 0.18, 0.20), (0.10, 0.05, 0.22), (-0.05, -0.12, 0.21))):        # an old blanket
        m.sphere("seat_blue" if k % 2 else "fabric_red", (x, 0.055, z), (r, 0.045 + 0.012 * k, r * 0.8), 14)
    with m.at(-0.62, 0.022, 0.82, 0.7):     # his bone
        m.tube("bone", [(-0.07, 0, 0), (0.07, 0, 0)], 0.012, 8)
        for x in (-0.075, 0.075):
            for z in (-0.012, 0.012):
                m.sphere("bone", (x, 0, z), 0.018, 8)
    m.box("rubber", (-X + 0.03, 0.05, -Z + 0.01), (X - 0.03, H, -Z + 0.02))
    with m.at(0.65, 0, 0.75):
        m.lathe("plastic_red", [(0.12, 0), (0.095, 0.06), (0.085, 0.06), (0.08, 0.03), (0, 0.03)], 20)
        m.lathe("water", [(0.083, 0.046), (0, 0.046)], 20)
    return m


def birdbath(name):
    """A fluted foot, a shell of a bowl, moss where it overflows."""
    m, rng = Mesh(name), np.random.default_rng(232)
    m.lathe("stone_pale", [(0.215, -0.02), (0.215, 0.035), (0.205, 0.048), (0.185, 0.052), (0.180, 0.080), (0.150, 0.098), (0.110, 0.115), (0.085, 0.135)], 40)
    a = np.linspace(0, 2 * math.pi, 80, endpoint=False)
    rows = []
    for y, r in ((0.13, 0.085), (0.15, 0.078), (0.24, 0.066), (0.38, 0.058), (0.50, 0.062), (0.545, 0.072)):
        flute = r * (1 - 0.085 * np.abs(np.sin(a * 8)) ** 0.6 * (0.14 < y < 0.54))
        rows.append(np.stack([flute * np.cos(-a), np.full(80, y), flute * np.sin(-a)], 1))
    m.grid("stone_pale", rows, closed=True)
    m.lathe("stone_pale", [(0.072, 0.540), (0.092, 0.548), (0.096, 0.562), (0.084, 0.576), (0.100, 0.590)], 40)
    bowl = []
    for r, y, scallop in ((0.10, 0.588, 0), (0.20, 0.618, 0.004), (0.285, 0.665, 0.009), (0.335, 0.712, 0.014), (0.350, 0.735, 0.016), (0.348, 0.744, 0.016), (0.332, 0.742, 0.014), (0.312, 0.722, 0.008), (0.24, 0.694, 0.003), (0.10, 0.680, 0), (0.002, 0.678, 0)):
        reach = r + scallop * np.cos(a * 16)
        bowl.append(np.stack([reach * np.cos(-a), y + 0.4 * scallop * np.cos(a * 16), reach * np.sin(-a)], 1))
    m.grid("stone_pale", bowl, closed=True)
    m.lathe("water", [(0.317, 0.722), (0.002, 0.722)][::1], 40)
    for k in range(5):                      # leaves afloat
        x, z, turn = rng.uniform(-0.18, 0.18), rng.uniform(-0.18, 0.18), rng.uniform(0, 6.28)
        u, w = vec(math.cos(turn), 0, math.sin(turn)) * 0.04, vec(-math.sin(turn), 0, math.cos(turn)) * 0.04
        c = vec(x, 0.7245, z)
        m.face(("leaf_red", "leaf_orange", "leaf_yellow")[k % 3], [c - u + w, c + u + w, c + u - w, c - u - w], uv=[(0, 1), (0, 0), (1, 0), (1, 1)])
    m.grid("moss", [[(1.004 * (r + 0.001) * math.cos(-t), y, 1.004 * (r + 0.001) * math.sin(-t)) for t in np.linspace(0.6, 3.2, 24)] for y, r in ((0.13, 0.086), (0.24, 0.067), (0.38, 0.059), (0.50, 0.063))], uv=[[(k / 23, 1 - f) for k in range(24)] for f in (0, 0.3, 0.7, 1)])
    return m


def garden_figure(name, coat, hat):
    """A little bearded garden statue, with a lantern or a spade."""
    m = Mesh(name)
    m.lathe("stone", [(0.105, 0), (0.108, 0.012), (0.098, 0.024), (0.05, 0.030), (0, 0.030)], 18)
    m.lathe(coat, [(0.070, 0.045), (0.086, 0.055), (0.088, 0.075), (0.083, 0.12), (0.066, 0.18), (0.045, 0.215), (0.030, 0.235)], 24)
    m.lathe("rubber", [(0.0865, 0.092), (0.0905, 0.095), (0.0895, 0.112), (0.085, 0.114)], 24)
    for x0, x1, y0, y1 in ((-0.017, 0.017, 0.090, 0.094), (-0.017, 0.017, 0.112, 0.116), (-0.017, -0.013, 0.09, 0.116), (0.013, 0.017, 0.09, 0.116)):
        m.box("brass", (x0, y0, 0.086), (x1, y1, 0.094))
    for y in (0.135, 0.160):
        m.sphere("brass", (0, y, 0.081 - (y - 0.135) * 0.45), 0.006, 8)
    m.sphere("skin", (0, 0.258, 0.004), (0.044, 0.042, 0.043), 18)
    m.sphere("skin", (0, 0.254, 0.052), (0.0135, 0.012, 0.0125), 10)
    m.lathe(hat, [(0.040, 0.268), (0.052, 0.272), (0.054, 0.280), (0.050, 0.287), (0.041, 0.315), (0.024, 0.36), (0.010, 0.405), (0.0, 0.415)], 20)
    m.sphere(hat, (0.002, 0.413, -0.004), 0.010, 8)
    for x, y, z, r in ((0, 0.205, 0.040, (0.030, 0.050, 0.026)), (-0.022, 0.222, 0.034, (0.022, 0.036, 0.022)), (0.022, 0.222, 0.034, (0.022, 0.036, 0.022)), (0, 0.166, 0.054, (0.014, 0.030, 0.014)),
                       (-0.013, 0.240, 0.050, (0.015, 0.0065, 0.008)), (0.013, 0.240, 0.050, (0.015, 0.0065, 0.008))):       # beard and moustache
        m.sphere("plastic_white", (x, y, z), r, 12)
    for s in (-1, 1):
        m.sphere("plastic_black", (s * 0.016, 0.266, 0.0415), 0.0050, 8)
        m.sphere("plastic_white", (s * 0.017, 0.2755, 0.041), (0.010, 0.004, 0.005), 8)
        m.sphere("skin", (s * 0.044, 0.257, 0.0), (0.007, 0.012, 0.009), 8)
        m.tube(coat, [(s * 0.050, 0.200, 0), (s * 0.090, 0.160, 0.018), (s * 0.082, 0.130, 0.066)], [0.017, 0.021, 0.019], 12)
        m.sphere("skin", (s * 0.081, 0.126, 0.078), 0.0145, 10)
        m.sphere("rubber", (s * 0.036, 0.046, 0.060), (0.027, 0.021, 0.044), 12)
    x, z = 0.083, 0.092
    if hat == "plastic_orange":
        m.tube("wood", [(x, 0.034, z), (x, 0.230, z - 0.004)], 0.005, 8)
        m.box("steel_worn", (x - 0.018, 0.030, z - 0.003), (x + 0.018, 0.078, z + 0.003))
        m.tube("wood", [(x - 0.014, 0.232, z - 0.004), (x + 0.014, 0.232, z - 0.004)], 0.005, 8)
    else:
        m.tube("iron", [(x - 0.014, 0.100, z), (x - 0.008, 0.124, z), (x + 0.008, 0.124, z), (x + 0.014, 0.100, z)], 0.0022, 6)
        for y in (0.050, 0.094):
            m.cylinder("iron", (x, y, z), 0.019, 0.007, 10)
        m.cylinder("lamp", (x, 0.057, z), 0.0135, 0.038, 10)
        for k in range(4):
            c, s = 0.016 * math.cos(k * math.pi / 2), 0.016 * math.sin(k * math.pi / 2)
            m.tube("iron", [(x + c, 0.055, z + s), (x + c, 0.096, z + s)], 0.0016, 4)
    return m


def plant_pot(name, seed, petal):
    m = Mesh(name)
    m.lathe("terracotta", [(0.150, 0.0), (0.165, 0.004), (0.176, 0.030), (0.170, 0.032), (0.160, 0.012), (0.12, 0.010)], 32)         # saucer
    m.lathe("terracotta", [(0.128, 0.010), (0.134, 0.016), (0.176, 0.262), (0.198, 0.266), (0.204, 0.274), (0.207, 0.328), (0.201, 0.338), (0.186, 0.339), (0.180, 0.330), (0.176, 0.27)], 32)
    m.lathe("mulch", [(0.180, 0.296), (0.12, 0.304), (0, 0.310)], 20)
    with m.at(0, 0.30, 0):
        m.merge(plants.flowers(name, seed, petal, 20, 0.21, 0.15, 0.036))
    return m


def watering_can(name):
    m = Mesh(name)
    m.lathe("plastic_green", [(0.10, 0), (0.105, 0.20), (0.09, 0.215), (0.04, 0.22)], 20)
    m.tube("plastic_green", [(0, 0.05, 0.09), (0, 0.16, 0.20), (0, 0.27, 0.27)], [0.024, 0.016, 0.012], 10)
    m.sphere("plastic_yellow", (0, 0.285, 0.285), (0.038, 0.038, 0.02), 12)
    m.tube("plastic_green", [(0, 0.21, 0.05), (0, 0.32, 0.0), (0, 0.27, -0.11), (0, 0.09, -0.10)], 0.010, 8)
    return m


def flamingo(name):
    """Inflated, as tall as a child: seen over the edge of any pool."""
    m = Mesh(name)
    m.lathe("plastic_pink", [(0.36 + 0.15 * math.sin(a), 0.15 - 0.15 * math.cos(a)) for a in np.linspace(0, 2 * math.pi, 17)], 32)
    neck = [(0, 0.20, 0.42), (0, 0.42, 0.58), (0, 0.66, 0.56), (0, 0.86, 0.42), (0, 1.04, 0.40), (0, 1.14, 0.52)]
    for (a, b), r in zip(zip(neck, neck[1:]), (0.115, 0.10, 0.09, 0.085, 0.085)):
        m.tube("plastic_pink", [a, b], r, 14)
        m.sphere("plastic_pink", b, r, 14)
    m.sphere("plastic_pink", (0, 1.14, 0.55), (0.105, 0.10, 0.13), 16)
    m.sphere("plastic_white", (0, 1.10, 0.68), (0.06, 0.055, 0.08), 12)
    m.sphere("plastic_black", (0, 1.05, 0.75), (0.045, 0.06, 0.05), 12)
    for s in (-1, 1):
        m.sphere("plastic_black", (s * 0.095, 1.17, 0.58), 0.018, 8)
        m.sphere("plastic_pink", (s * 0.42, 0.36, -0.12), (0.07, 0.15, 0.27), 14)
    m.sphere("plastic_pink", (0, 0.40, -0.50), (0.13, 0.17, 0.10), 14)
    return m


def clothesline(name, span=5.0):
    m = Mesh(name)
    for z in (-span / 2, span / 2):
        m.cylinder("steel", (0, -0.3, z), 0.03, 2.35, 10)
        m.beam("steel", (-0.55, 2.0, z), (0.55, 2.0, z), 0.04)
    for x in (-0.5, 0.5):
        m.tube("plastic_white", [(x, 2.02 - 0.10 * (1 - (2 * t - 1) ** 2), span * (t - 0.5)) for t in np.linspace(0, 1, 9)], 0.004, 4)
    for i, (x, z, w, h, cloth) in enumerate(((0.5, -1.5, 1.5, 1.15, "linen"), (0.5, 0.4, 1.1, 0.8, "fabric_blue"), (-0.5, -0.4, 1.4, 1.1, "fabric_red"), (-0.5, 1.5, 0.7, 0.6, "linen_yellow"))):
        across, down = np.linspace(0, 1, 41), np.linspace(0, 1, 12)
        sag = lambda a: 0.022 * math.sin(math.pi * np.clip((a - 0.08) / 0.84, 0, 1))        # between the pegs
        fold = lambda a, v: (0.045 * math.sin(a * 9 + i) + 0.016 * math.sin(a * 31 + 2 * i) + 0.007 * math.sin(a * 67 + i)) * (0.12 + 0.88 * v ** 0.8)
        rows = [[(x + fold(a, v) + 0.03 * v * v, 1.95 - sag(a) * (1 - v) - h * v * (1 - 0.02 * math.sin(a * 9 + i)), z + w * (a - 0.5) * (1 - 0.05 * v)) for a in across] for v in down]
        m.grid(cloth, rows, [[(a, v) for a in across] for v in down])
        m.tube(cloth, [np.array(p) for p in rows[-1]], 0.004, 5)
        for a in (-0.42, 0.42):
            m.box("wood", (x - 0.008, 1.91, z + a * w - 0.006), (x + 0.008, 1.99, z + a * w + 0.006))
    return m


def pergola(name, width=5.2, depth=3.2, height=2.5):
    m = Mesh(name)
    for x in (-width / 2 + 0.2, 0, width / 2 - 0.2):
        m.box("paint_white", (x - 0.06, 0, depth - 0.26), (x + 0.06, height, depth - 0.14))
        for s in (-1, 1):
            m.beam("paint_white", (x, height - 0.5, depth - 0.2), (x + s * 0.42, height, depth - 0.2), 0.06, 0.07)
    m.box("paint_white", (-width / 2 - 0.2, height, depth - 0.28), (width / 2 + 0.2, height + 0.17, depth - 0.12))
    m.box("paint_white", (-width / 2 - 0.2, height, 0.02), (width / 2 + 0.2, height + 0.17, 0.09))
    for x in np.arange(-width / 2, width / 2 + 0.01, 0.52):
        m.box("paint_white", (x - 0.022, height + 0.17, 0.0), (x + 0.022, height + 0.31, depth + 0.25))
    for z in np.arange(0.1, depth + 0.2, 0.17):
        m.box("paint_white", (-width / 2 - 0.15, height + 0.31, z), (width / 2 + 0.15, height + 0.34, z + 0.05))
    return m


def sprinkler(name):
    m = Mesh(name)
    m.tube("plastic_yellow", [(-0.16, 0.02, -0.1), (0.16, 0.02, -0.1), (0.16, 0.02, 0.1), (-0.16, 0.02, 0.1), (-0.16, 0.02, -0.1)], 0.012, 6)
    m.tube("steel", [(-0.17, 0.07, 0), (0, 0.10, 0), (0.17, 0.07, 0)], 0.013, 8)
    m.box("plastic_green", (-0.20, 0.0, -0.035), (-0.15, 0.09, 0.035))
    return m


def rock(name, seed):
    m, rng = Mesh(name), np.random.default_rng(seed)
    bumps = rng.uniform(0.78, 1.1, (7, 10))
    bumps[0], bumps[-1] = bumps[0, 0], bumps[-1, 0]
    m.grid("stone", [[(math.sin(t) * math.cos(-a) * bumps[i, j], 0.35 - math.cos(t) * 0.6 * bumps[i, j], math.sin(t) * math.sin(-a) * bumps[i, j])
                      for j, a in enumerate(np.linspace(0, 2 * math.pi, 10, endpoint=False))] for i, t in enumerate(np.linspace(0.001, math.pi - 0.001, 7))], closed=True)
    return m


BALE = (0.92, 0.36, 0.46)               # long, high, deep


def straw_bale(name, seed):
    m, rng = Mesh(name), np.random.default_rng(seed)
    half = np.array(BALE) / 2
    m.box("hay", (-half[0], 0, -half[2]), (half[0], BALE[1], half[2]))
    for _ in range(1500):                   # stalks, flat on every side but the one below
        k = rng.choice(3, p=(0.2, 0.4, 0.4))
        side = 1 if k == 1 else rng.choice((-1, 1))
        p = rng.uniform(-1, 1, 3) * (half - 0.004)
        p[k] = side * (half[k] + rng.uniform(-0.002, 0.004))
        way = rng.normal(size=3) * (1, 0.35, 0.6)
        way[k] *= 0.12
        way *= rng.uniform(0.02, 0.055) / np.linalg.norm(way)
        a, b = (np.clip(p + s * way, (-9, -half[1] + 0.004, -9), 9) + (0, half[1], 0) for s in (-1, 1))
        m.tube("hay_stalk", [a, b], rng.uniform(0.0012, 0.0024), 4)
    for x in (-0.22, 0.22):                 # twine
        y, z = BALE[1] + 0.003, half[2] + 0.003
        m.tube("twine", [(x, 0, -z), (x, y, -z), (x, y, z), (x, 0, z)], 0.003, 5)
    return m


def boulder(name, seed):
    """A block split by frost, a metre in radius: a dozen flat faces, their edges worn."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    faces = rng.normal(size=(13, 3))
    faces /= np.linalg.norm(faces, axis=1)[:, None]
    away = rng.uniform(0.72, 1.0, len(faces))
    t, a = np.meshgrid(np.linspace(0.001, math.pi - 0.001, 30), np.linspace(0, 2 * math.pi, 52, endpoint=False), indexing="ij")
    way = np.stack([np.sin(t) * np.cos(-a), -np.cos(t), np.sin(t) * np.sin(-a)], 2)
    near = (np.maximum(way @ faces.T / away, 0) ** 45).sum(2) ** (-1 / 45)       # a rounded minimum of the distances to the faces
    near = np.minimum(near, 1.15) * (1 + 0.02 * np.sin(9 * way[..., 0] + seed) * np.sin(11 * way[..., 1]) + 0.012 * np.sin(23 * way[..., 2] + seed) * np.sin(19 * way[..., 0]))
    near[0], near[-1] = near[0, 0], near[-1, 0]
    m.grid("stone", way * near[..., None] * (1, 0.72, 1), closed=True)
    return m


def arrow_sign(name, material):
    """A child's sign on a stake, pointing to the right."""
    m = Mesh(name)
    m.box("wood_grey", (-0.03, -0.2, -0.05), (0.03, 0.80, -0.014), grain=(0, 1, 0))
    with m.at(0, 0, 0, roll=-0.06):
        outline = [(-0.40, 0.46), (0.44, 0.46), (0.62, 0.60), (0.44, 0.74), (-0.40, 0.74)]
        m.face("ply_light", [(x, y, 0) for x, y in outline], grain=(1, 0, 0))
        m.face("ply_dark", [(x, y, -0.014) for x, y in outline[::-1]], grain=(1, 0, 0))
        for (x0, y0), (x1, y1) in zip(outline, outline[1:] + outline[:1]):
            m.face("ply_dark", [(x0, y0, -0.014), (x1, y1, -0.014), (x1, y1, 0), (x0, y0, 0)])
        flat_sign(m, material, -0.38, 0.42, 0.49, 0.71, 0.002, "ply_dark")
        for y in (0.50, 0.70):
            m.sphere("steel_worn", (0, y, 0.003), (0.008, 0.008, 0.004), 8)
    return m


# ---------------------------------------------------------------- the park

BRIDGE_LONG, BRIDGE_RISE, BRIDGE_HALF = 3.6, 0.30, 0.75


def bridge_top(x, z):
    """A hump that starts and ends flat."""
    return 0.035 + BRIDGE_RISE * np.cos(np.pi * np.clip(np.asarray(z, float) / BRIDGE_LONG, -0.5, 0.5)) ** 2


def footbridge(name):
    m, half, L = Mesh(name), BRIDGE_HALF, BRIDGE_LONG
    top = lambda z: float(bridge_top(0, z))
    n = 30
    for k in range(n):                      # planks
        z0, z1 = -L / 2 + L * k / n + 0.004, -L / 2 + L * (k + 1) / n - 0.004
        y0, y1, out = top(z0), top(z1), 0.05 + 0.012 * math.sin(k * 2.7)
        m.face("wood_grey", [(-half - out, y0, z0), (-half - out, y1, z1), (half + out, y1, z1), (half + out, y0, z0)], grain=(1, 0, 0))
        m.face("wood_grey", [(-half - out, y0 - 0.03, z0), (half + out, y0 - 0.03, z0), (half + out, y1 - 0.03, z1), (-half - out, y1 - 0.03, z1)], grain=(1, 0, 0))
        for (z, y), order in (((z0, y0), 1), ((z1, y1), -1)):
            m.face("wood_grey", [(half + out, y - 0.03, z), (-half - out, y - 0.03, z), (-half - out, y, z), (half + out, y, z)][::order], grain=(1, 0, 0))
        for s in (-1, 1):
            e = [(s * (half + out), y0 - 0.03, z0), (s * (half + out), y0, z0), (s * (half + out), y1, z1), (s * (half + out), y1 - 0.03, z1)]
            m.face("wood_grey", e[::s], grain=(0, 0, 1))
            for x in (half - 0.06, half - 0.12):
                m.sphere("steel_worn", (s * x, (y0 + y1) / 2, (z0 + z1) / 2), (0.006, 0.003, 0.006), 6)
    Z = np.linspace(-L / 2, L / 2, 19)
    for s in (-1, 1):
        for za, zb in zip(Z, Z[1:]):        # beams under it, a kerb along it, the hand rail
            for x, low, high, thick in ((half - 0.02, -0.21, -0.03, 0.07), (half + 0.02, 0.0, 0.085, 0.07), (half + 0.02, 0.80, 0.85, 0.10), (half + 0.02, 0.42, 0.50, 0.035)):
                a, b = top(za), top(zb)
                q = lambda u, v: (s * x + u * thick / 2, (a if v[0] else b) + (high if v[1] else low), za if v[0] else zb)
                m.face("wood", [q(-1, (1, 1)), q(-1, (0, 1)), q(1, (0, 1)), q(1, (1, 1))], grain=(0, 0, 1))
                m.face("wood", [q(-1, (1, 0)), q(1, (1, 0)), q(1, (0, 0)), q(-1, (0, 0))], grain=(0, 0, 1))
                m.face("wood", [q(1, (1, 0)), q(1, (1, 1)), q(1, (0, 1)), q(1, (0, 0))], grain=(0, 0, 1))
                m.face("wood", [q(-1, (1, 0)), q(-1, (0, 0)), q(-1, (0, 1)), q(-1, (1, 1))], grain=(0, 0, 1))
        for z in np.linspace(-L / 2 + 0.10, L / 2 - 0.10, 5):
            x, y = s * (half + 0.085), top(z)
            m.box("wood", (x - 0.045, y - 0.30, z - 0.045), (x + 0.045, y + 0.90, z + 0.045), grain=(0, 1, 0))
            m.lathe_at("wood", (x, y + 0.90, z), [(0.062, 0), (0.062, 0.018), (0.0, 0.055)], 4)
            for h in (0.04, 0.46):
                m.sphere("steel_worn", (x + s * 0.046, y + h, z), (0.006, 0.013, 0.013), 8)
        for e in (-1, 1):                   # what it stands on
            m.box("stone", (min(s * 0.45, s * 1.0), -0.45, min(e * (L / 2 - 0.32), e * (L / 2 + 0.04))), (max(s * 0.45, s * 1.0), 0.0, max(e * (L / 2 - 0.32), e * (L / 2 + 0.04))))
    return m


def culvert(name):
    """The brook goes under the road: a pipe in a wall of stones, seen from +Z."""
    m = Mesh(name)
    for row in range(3):
        for k in range(6):
            if row == 2 or k not in (2, 3):
                stone(m, -0.72 + 0.29 * k + 0.14 * (row % 2) - 0.07, -0.05 + 0.17 * row, -0.02, 0.02 * math.sin(k * 5), 0.28, 0.165, 0.22, 7 * row + k)
    with m.at(0, 0.13, -0.10, pitch=math.pi / 2):
        m.lathe("concrete", [(0.17, 0), (0.17, 0.27), (0.14, 0.275), (0.135, 0.26), (0.135, 0)], 24)
        m.lathe("rubber", [(0.136, 0.05), (0, 0.05)], 24)
    return m


def duck(name):
    """A mallard afloat, looking along +Z; the water is at 0.02."""
    m = Mesh(name)
    m.sphere("duck_grey", (0, 0.045, -0.02), (0.062, 0.050, 0.125), 18)
    m.sphere("feather_brown", (0, 0.050, 0.065), (0.050, 0.046, 0.055), 14)
    m.sphere("feather_brown", (0, 0.072, -0.03), (0.052, 0.030, 0.105), 14)
    m.tube("rubber", [(0, 0.062, -0.12), (0, 0.082, -0.165), (0, 0.100, -0.170)], [0.030, 0.014, 0.004], 8)
    m.tube("duck_green", [(0, 0.070, 0.090), (0, 0.120, 0.100), (0, 0.150, 0.108)], [0.027, 0.020, 0.022], 12)
    m.lathe_at("plastic_white", (0, 0.098, 0.096), [(0.0235, 0), (0.0245, 0.004), (0.0225, 0.008)], 14)
    m.sphere("duck_green", (0, 0.163, 0.116), (0.024, 0.024, 0.031), 14)
    m.sphere("plastic_yellow", (0, 0.154, 0.153), (0.0125, 0.005, 0.024), 10)
    for s in (-1, 1):
        m.sphere("plastic_black", (s * 0.020, 0.170, 0.128), 0.0042, 6)
    return m


def park_bench(name, width=1.5):
    m, seat, back = Mesh(name), 0.43, 0.82
    for x in (-width / 2 + 0.12, 0, width / 2 - 0.12):
        m.tube("iron", [(x, 0, 0.24), (x, 0.20, 0.21), (x, 0.40, 0.23), (x, 0.415, 0.0), (x, 0.40, -0.17), (x, 0.60, -0.23), (x, back + 0.02, -0.29)], 0.016, 8)
        m.tube("iron", [(x, 0.40, -0.17), (x, 0.20, -0.20), (x, 0, -0.30)], 0.016, 8)
        for z in (0.24, -0.30):
            m.cylinder("iron", (x, 0, z), 0.038, 0.012, 10)
    for x in (-width / 2 + 0.12, width / 2 - 0.12):
        m.tube("iron", [(x, 0.40, 0.23), (x, 0.60, 0.22), (x, 0.635, 0.16), (x, 0.62, -0.10), (x, 0.61, -0.235)], 0.013, 8)
    for z in (-0.125, -0.035, 0.055, 0.145, 0.225):
        m.box("wood", (-width / 2, seat, z - 0.037), (width / 2, seat + 0.028, z + 0.037), grain=(1, 0, 0))
    with m.at(0, 0.50, -0.185, pitch=-0.24):
        for y in (0.0, 0.10, 0.20, 0.30):
            m.box("wood", (-width / 2, y, 0), (width / 2, y + 0.078, 0.026), grain=(1, 0, 0))
            for x in (-width / 2 + 0.12, 0, width / 2 - 0.12):
                m.sphere("steel_worn", (x, y + 0.04, 0.026), (0.010, 0.010, 0.004), 6)
        m.box("brass", (-0.07, 0.325, 0.0262), (0.07, 0.355, 0.028))
    return m


def litter_bin(name):
    m = Mesh(name)
    m.lathe("rubber", [(0.20, 0.05), (0.21, 0.72), (0.0, 0.70)], 20)
    for k in range(18):
        a = 2 * math.pi * k / 18
        c, s = math.cos(a), math.sin(a)
        m.beam("cabinet", (0.235 * c, 0.03, 0.235 * s), (0.245 * c, 0.76, 0.245 * s), 0.040, 0.012)
    for y in (0.03, 0.40, 0.74):
        m.lathe("cabinet", [(0.250, y), (0.258, y + 0.006), (0.258, y + 0.034), (0.250, y + 0.040)], 24)
    m.lathe("cabinet", [(0.265, 0.78), (0.270, 0.80), (0.22, 0.87), (0.13, 0.905), (0.125, 0.895), (0.21, 0.80)], 24)
    return m


def park_sign(name):
    """Routed letters on a green board between two posts, flowers at its foot."""
    m = Mesh(name)
    for x in (-0.88, 0.88):
        m.box("wood_dark", (x - 0.07, -0.4, -0.07), (x + 0.07, 1.12, 0.07), grain=(0, 1, 0))
        m.lathe_at("wood_dark", (x, 1.12, 0), [(0.115, 0), (0.115, 0.03), (0, 0.10)], 4)
    m.box("wood_dark", (-0.81, 0.40, -0.035), (0.81, 1.02, 0.025), grain=(1, 0, 0))
    flat_sign(m, "sign_park", -0.76, 0.76, 0.45, 0.97, 0.027, "wood_dark")
    for s in (-1, 1):
        with m.at(s * 0.45, 0, 0.20 + 0.05 * s):
            m.merge(plants.flowers("sign_flowers", 60 + s, "plastic_yellow" if s > 0 else "plastic_violet", 26, 0.30, 0.34, 0.042))
    return m


def seesaw(name):
    m = Mesh(name)
    for s in (-1, 1):
        m.tube("iron", [(s * 0.22, -0.05, 0.30), (s * 0.16, 0.42, 0.0), (s * 0.22, -0.05, -0.30)], 0.024, 10)
    m.tube("steel_worn", [(-0.20, 0.42, 0), (0.20, 0.42, 0)], 0.026, 12)
    with m.at(0, 0.46, 0, pitch=0.21):
        m.box("paint_chipped_red", (-0.13, -0.02, -1.55), (0.13, 0.028, 1.55), grain=(0, 0, 1))
        for s in (-1, 1):
            m.tube("steel_worn", [(-0.10, 0.02, s * 1.02), (-0.10, 0.24, s * 1.02), (0.10, 0.24, s * 1.02), (0.10, 0.02, s * 1.02)], 0.012, 8)
            m.sphere("plastic_yellow", (-0.105, 0.24, s * 1.02), 0.020, 8)
            m.sphere("plastic_yellow", (0.105, 0.24, s * 1.02), 0.020, 8)
            m.box("paint_chipped_blue", (-0.15, 0.028, min(s * 1.20, s * 1.52)), (0.15, 0.052, max(s * 1.20, s * 1.52)))
    for s in (-1, 1):                       # half a tire where the ends land
        m.tube("rubber", [(0.12 * math.cos(t) * 1.6, 0.16 * math.sin(t) - 0.03, s * 1.46) for t in np.linspace(0, math.pi, 9)], 0.05, 10)
    return m


# ---------------------------------------------------------------- the yard sale

def sale_table(name, seed):
    """A folding table and what an attic gives back."""
    m, rng, y = Mesh(name), np.random.default_rng(seed), 0.72
    m.box("plastic_white", (-0.9, y - 0.03, -0.36), (0.9, y, 0.36))
    for x in (-0.72, 0.72):
        m.tube("steel_worn", [(x, y - 0.03, -0.28), (x, 0.0, -0.30)], 0.014, 8)
        m.tube("steel_worn", [(x, y - 0.03, 0.28), (x, 0.0, 0.30)], 0.014, 8)
        m.tube("steel_worn", [(x, 0.30, -0.29), (x, 0.30, 0.29)], 0.010, 8)
    colors = ("plastic_red", "plastic_blue", "plastic_green", "suitcase", "seat_tan", "seat_blue", "linen_yellow")
    x = -0.82
    while x < -0.25:                        # books on their edge
        w, h = rng.uniform(0.018, 0.045), rng.uniform(0.17, 0.25)
        m.box(colors[int(rng.integers(7))], (x, y, -0.10), (x + w - 0.002, y + h, 0.05))
        x += w
    for k in range(4):                      # and a pile
        with m.at(-0.55, y + 0.032 * k, 0.21, yaw=rng.uniform(-0.3, 0.3)):
            m.box(colors[(k * 3 + seed) % 7], (-0.11, 0, -0.08), (0.11, 0.030, 0.08))
    m.lathe_at("terracotta", (-0.05, y, -0.12), [(0.045, 0), (0.075, 0.07), (0.060, 0.15), (0.028, 0.19), (0.040, 0.215), (0.030, 0.212)], 18)
    m.lathe_at("brass", (0.20, y, -0.10), [(0.075, 0), (0.070, 0.02), (0.018, 0.035), (0.016, 0.26), (0.022, 0.28)], 16)       # a lamp without a plug
    m.lathe_at("linen", (0.20, y, -0.10), [(0.135, 0.24), (0.085, 0.42)], 20)
    m.box("wood_dark", (0.42, y, -0.16), (0.76, y + 0.20, 0.02))                  # a radio
    m.box("grille", (0.44, y + 0.03, 0.02), (0.60, y + 0.17, 0.022))
    for k in (0, 1):
        with m.at(0.68, y + 0.065 + 0.075 * k, 0.02, pitch=math.pi / 2):
            m.cylinder("brass", (0, 0, 0), 0.020, 0.018, 14)
    for k in range(3):                      # mugs
        m.lathe_at(("plastic_yellow", "plastic_white", "plastic_blue")[k], (0.30 + 0.13 * k, y, 0.20 + 0.03 * (k % 2)), [(0.036, 0), (0.040, 0.005), (0.040, 0.085), (0.035, 0.085), (0.034, 0.01), (0, 0.01)], 16)
    flat_sign(m, "sign_price", -0.16, 0.10, y - 0.17, y - 0.045, 0.372, "cardboard")
    return m


def clothes_rail(name):
    m = Mesh(name)
    for x in (-0.65, 0.65):
        m.tube("steel_worn", [(x, 0.03, -0.24), (x, 0.03, 0.24)], 0.013, 8)
        m.tube("steel_worn", [(x, 0.03, 0), (x, 1.45, 0)], 0.013, 8)
    m.tube("steel_worn", [(-0.65, 1.45, 0), (0.65, 1.45, 0)], 0.013, 8)
    for k, cloth in enumerate(("cloth_red", "linen", "cloth_blue", "linen_yellow", "cloth_orange", "cloth_blue", "linen", "cloth_red")):
        x, long = -0.50 + 0.14 * k, 0.62 + 0.14 * math.sin(k * 2.1)
        m.tube("steel", [(x, 1.46, 0), (x, 1.40, 0), (x, 1.36, -0.17), (x, 1.36, 0.17), (x, 1.40, 0)], 0.003, 5)
        m.grid(cloth, [[(x + 0.018 * math.sin(v * 5 + 9 * u + k) * (0.3 + v), 1.395 - 0.10 * abs(u) - long * v, 0.20 * u * (1 - 0.12 * v)) for u in np.linspace(-1, 1, 9)] for v in np.linspace(0, 1, 7)])
    return m


# ---------------------------------------------------------------- jumps

PLY, RIB = 0.018, 0.075                     # the thickness of a sheet, the depth of the ribs under it


def curve(z0, z1, h0, h1, bend=0.0, steps=8):
    """(z, height) along a ramp, from the smallest z. bend > 0 curves it up."""
    t = np.linspace(0, 1, steps + 1)
    run = np.stack([z0 + (z1 - z0) * t, h0 + (h1 - h0) * t ** (1 + bend)], 1)
    return run if z1 > z0 else run[::-1]


def rib(m, material, x0, x1, run, high, low):
    """A board on edge along a ramp, from low to high under its surface, never under the ground."""
    top, bottom = np.maximum(run[:, 1] - high, 0.0), np.maximum(run[:, 1] - low, 0.0)
    for (za, zb), (ta, tb), (ba, bb) in zip(zip(run[:, 0], run[1:, 0]), zip(top, top[1:]), zip(bottom, bottom[1:])):
        m.face(material, [(x1, ba, za), (x1, ta, za), (x1, tb, zb), (x1, bb, zb)], grain=(0, 0, 1))
        m.face(material, [(x0, bb, zb), (x0, tb, zb), (x0, ta, za), (x0, ba, za)], grain=(0, 0, 1))
        m.face(material, [(x0, bb, zb), (x0, ba, za), (x1, ba, za), (x1, bb, zb)], grain=(0, 0, 1))
    for z, t, b, way in ((run[0, 0], top[0], bottom[0], -1), (run[-1, 0], top[-1], bottom[-1], 1)):
        m.face(material, [(x0, b, z), (x1, b, z), (x1, t, z), (x0, t, z)][::way], grain=(1, 0, 0))


def screw(m, x, z, run):
    y, slope = np.interp(z, run[:, 0], run[:, 1]), np.interp(z, run[:, 0], np.gradient(run[:, 1], run[:, 0]))
    m.face("screw", [(x + 0.0055 * math.sin(a), y + 0.0008 + slope * 0.0055 * math.cos(a), z + 0.0055 * math.cos(a)) for a in np.arange(6) * math.pi / 3])


def sheet(m, run, width, grain=(1, 0, 0), tracks=(-0.26, 0.17), top="plywood"):
    """Plywood bent over a run of (z, height): its layers on the edges, screwed down, marked by the tires."""
    w = width / 2
    rows = lambda x0, x1, up: [[(x0, y + up, z), (x1, y + up, z)] for z, y in run]
    for (za, ya), (zb, yb) in zip(run, run[1:]):
        m.face(top, [(-w, ya, za), (-w, yb, zb), (w, yb, zb), (w, ya, za)], grain=grain)
        m.face("wood_dark", [(w, max(ya - PLY, 0), za), (w, max(yb - PLY, 0), zb), (-w, max(yb - PLY, 0), zb), (-w, max(ya - PLY, 0), za)], grain=grain)
    for k in range(5):
        rib(m, "ply_dark" if k % 2 else "ply_light", -w, w, run, PLY * k / 5, PLY * (k + 1) / 5)
    metres = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(run, axis=0).T))])
    for k, x in enumerate(tracks):
        for half in (-0.085, 0.085):
            m.grid("rubber_marks", rows(x + half + 0.03, x + half - 0.03, 0.0012), uv=[[(0, s + 0.37 * k), (1, s + 0.37 * k)] for s in metres])
    inside = np.linspace(run[0, 0] + 0.045, run[-1, 0] - 0.045, max(3, int((run[-1, 0] - run[0, 0]) / 0.24)))
    for z in inside:
        for x in (-w + 0.03, w - 0.03) + ((0.0,) if width > 1.0 else ()):
            screw(m, x, z, run)
    for x in np.linspace(-w + 0.03, w - 0.03, int(width / 0.24) + 1)[1:-1]:
        for z in (inside[0], inside[-1]):
            screw(m, x, z, run)


def frame_under(m, material, run, width):
    """What a carpenter builds under a ramp: curved ribs on plates, studs, a header across the high end."""
    w = width / 2 - 0.012
    high = run[-1] if run[-1, 1] > run[0, 1] else run[0]
    for x in (-w, -0.019, w - 0.038):
        rib(m, material, x, x + 0.038, run, PLY, PLY + RIB)
        z0, z1 = run[:, 0].min(), run[:, 0].max()
        tall = run[run[:, 1] > PLY + RIB + 0.03]
        if len(tall) > 1:
            m.box(material, (x, 0, tall[:, 0].min()), (x + 0.038, 0.030, tall[:, 0].max()), grain=(0, 0, 1))
        for z in np.arange(z0 + 0.019, z1 + 0.001, (z1 - z0 - 0.038) / 4):
            head = float(np.interp(z, run[:, 0], run[:, 1])) - PLY - RIB
            if head > 0.05:
                m.box(material, (x + 0.002, 0.030, z - 0.019), (x + 0.036, head, z + 0.019), grain=(0, 1, 0))
    way = 1 if high[0] > 0 else -1
    a, b = sorted((high[0], high[0] - way * 0.025))
    m.box(material, (-w + 0.038, high[1] - PLY - RIB, a), (w - 0.038, high[1] - PLY, b), grain=(1, 0, 0))
    m.box(material, (-w + 0.038, 0, a), (w - 0.038, 0.038, b), grain=(1, 0, 0))


def toe_plate(m, run, width):
    """Thin steel where the ramp meets the ground, screwed on."""
    low = run if run[0, 1] < run[-1, 1] else run[::-1]
    way = 1 if low[0, 0] < low[-1, 0] else -1
    a, b = low[0, 0], low[0, 0] + way * 0.13
    height = lambda z: float(np.interp(z, run[:, 0], run[:, 1])) + 0.0025
    w = width / 2 - 0.01
    q = [(-w, height(a), a), (-w, height(b), b), (w, height(b), b), (w, height(a), a)]
    m.face("steel_worn", q if way > 0 else q[::-1], grain=(1, 0, 0))
    for x in np.linspace(-w + 0.05, w - 0.05, 6):
        z = a + way * 0.10
        m.cylinder("screw", (x, height(z) - 0.001, z), 0.006, 0.0015, 6)


def wooden_ramp(m, run, width, paint="wood", top="plywood"):
    sheet(m, run, width, top=top)
    frame_under(m, paint, run, width)
    toe_plate(m, run, width)


def pallet(m, x, y, z):
    """1.2 x 1.0 x 0.144 m, boards along X."""
    for i in range(3):
        m.box("wood", (x - 0.6, y, z - 0.5 + i * 0.45), (x + 0.6, y + 0.02, z - 0.4 + i * 0.45))
        for j in range(3):
            m.box("wood_dark", (x - 0.6 + j * 0.53, y + 0.02, z - 0.5 + i * 0.45), (x - 0.46 + j * 0.53, y + 0.10, z - 0.4 + i * 0.45))
    for j in range(3):
        m.box("wood", (x - 0.6 + j * 0.53, y + 0.10, z - 0.5), (x - 0.46 + j * 0.53, y + 0.122, z + 0.5))
    for i in range(7):
        m.box("wood", (x - 0.6, y + 0.122, z - 0.5 + i * 0.15), (x + 0.6, y + 0.144, z - 0.4 + i * 0.15))


def pallet_table(name):
    """Plywood up, two layers of pallets, plywood down."""
    m = Mesh(name)
    for x in (-0.61, 0.61):
        for z in (-1.01, 0, 1.01):
            for y in (0, 0.144):
                pallet(m, x, y, z)
    for a, b in ((-1.5, -0.002), (0.002, 1.5)):
        sheet(m, curve(a, b, 0.306, 0.306, steps=1), 2.4, grain=(0, 0, 1))
    for run in (curve(-3.3, -1.504, 0.018, 0.306, steps=2), curve(1.504, 3.3, 0.306, 0.018, steps=2)):
        sheet(m, run, 2.4, grain=(0, 0, 1))
        toe_plate(m, run, 2.4)
    return m


def loading_ramp(name, length=6.0, height=0.72, width=2.3):
    """A steel yard ramp on wheels, up towards +Z and off the end."""
    m = Mesh(name)
    slope, run = math.atan2(height, length), math.hypot(length, height)
    with m.at(0, 0, -length / 2, pitch=-slope):
        m.box("tread_plate", (-width / 2, -0.004, 0), (width / 2, 0.012, run), grain=(1, 0, 0))
        for z in np.arange(1.2, run - 0.3, 1.2):        # the plates' welds
            m.box("steel_worn", (-width / 2 + 0.02, 0.0115, z - 0.006), (width / 2 - 0.02, 0.0145, z + 0.006), skip="y")
        for z in np.arange(0.5, run, 0.6):              # cross members
            m.box("paint_chipped_orange", (-width / 2, -0.075, z - 0.03), (width / 2, -0.004, z + 0.03))
        for s in (-1, 1):                               # channels, open outwards
            web, out = sorted((s * width / 2, s * (width / 2 + 0.012))), sorted((s * width / 2, s * (width / 2 + 0.07)))
            m.box("paint_chipped_orange", (web[0], -0.10, 0.6), (web[1], 0.10, run), grain=(0, 0, 1))
            for y in (-0.10, 0.088):
                m.box("paint_chipped_orange", (out[0], y, 0.6), (out[1], y + 0.012, run), grain=(0, 0, 1))
            for z in np.arange(0.9, run - 0.1, 0.6):
                m.box("paint_chipped_orange", (out[0], -0.088, z - 0.006), (out[1] - 0.004 * (s > 0), 0.088, z + 0.006))
            for x in (-0.55, 0.0, 0.55):
                m.face("rubber_marks", [(x + s * 0.09 - 0.03, 0.0135, 0), (x + s * 0.09 - 0.03, 0.0135, run), (x + s * 0.09 + 0.03, 0.0135, run), (x + s * 0.09 + 0.03, 0.0135, 0)], uv=[(0, 0), (0, run), (1, run), (1, 0)])
    for s in (-1, 1):
        a, b = sorted((s * 1.00, s * 0.92))
        m.box("paint_chipped_orange", (a, 0.012, length / 2 - 0.30), (b, height - 0.08, length / 2 - 0.22))
        m.box("steel_worn", (a - 0.04, 0, length / 2 - 0.36), (b + 0.04, 0.012, length / 2 - 0.16))
        wheel(m, s * 0.92, 0.17, 0.6, 0.17, 0.10, "steel_worn")
    m.beam("iron", (-0.98, 0.17, 0.6), (0.98, 0.17, 0.6), 0.05)
    m.beam("paint_chipped_orange", (-0.96, 0.10, length / 2 - 0.26), (0.96, height - 0.16, length / 2 - 0.26), 0.035)
    return m


def kicker(name):
    m = Mesh(name)
    wooden_ramp(m, curve(-0.65, 0.65, 0.004, 0.24, 0.8, 12), 2.6)      # most of the lane: cars come out of the hairpin on its outside
    m.beam("steel_worn", (-1.3, 0.230, 0.655), (1.3, 0.230, 0.655), 0.028)
    return m


SAND = (2.10, 1.60)                         # half the sandbox, across and along


def sand_height(x, z):
    """The sand as it was left: heaped against both ends up to the frame, dug in the middle."""
    heap = min(max((abs(z) - 0.75) / (SAND[1] - 0.85), 0.0), 1.0)
    left = 0.085 + 0.022 * math.sin(2.1 * x + 0.6) * math.cos(1.7 * z - 0.4) + 0.011 * (x * x + z * z)
    return left + (0.163 - left) * heap * heap * (3 - 2 * heap)


def wheel_marks(x, z, tracks):
    """How deep wheels dug in the sand, and what they pushed up on both sides, here more and there less. tracks: (x at the lip, slope, wave, phase)."""
    y = 0.0
    for at, slope, wave, phase in tracks:
        d = abs(x - at - slope * z - wave * math.sin(2.6 * z + phase))
        if d < 0.13:
            deep = 0.65 + 0.35 * math.sin(3.7 * z + 5 * phase) * math.sin(1.9 * z + phase)
            tread = 0.70 + 0.30 * math.sin(z * 150 + 60 * d)
            crumbs = 0.6 + 0.4 * math.sin(37 * z + 11 * phase) * math.sin(23 * z)
            y += deep * (0.008 * crumbs * math.exp(-((d - 0.058) / 0.018) ** 2) - 0.028 * tread * math.exp(-(d / 0.036) ** 4))
    return y


both_wheels = lambda cars: [(o + side, *way) for o, *way in cars for side in (-0.125, 0.125)]
TAKEOFFS = both_wheels([(-0.42, 0.16, 0.05, 0.4), (0.02, -0.10, 0.07, 2.0), (0.50, 0.09, 0.05, 4.1)])
LANDINGS = both_wheels([(-0.50, 0.16, 0.06, 1.0), (0.12, -0.10, 0.07, 3.0), (0.62, 0.05, 0.04, 0.2)])


def sandbox(name):
    m, (w, d) = Mesh(name), SAND
    ripple = lambda x, z: 0.0075 * (1 - abs(math.sin(24 * (z + 0.05 * math.sin(3.1 * x) + 0.03 * math.sin(7.3 * x + 2 * z))))) ** 0.8 * (0.6 + 0.4 * math.sin(2.3 * x - 1.1 * z))
    marks = lambda x, z: 0.8 * wheel_marks(x, z, LANDINGS) * min(max((z + 0.55) / 0.5, 0.0), 1.0)        # where they come down
    m.grid("sand", [[(x, sand_height(x, z) + ripple(x, z) + marks(x, z), z) for x in np.linspace(-w, w, 181)] for z in np.linspace(d, -d, 161)])
    for k, s in enumerate((-1, 1)):
        m.box("wood", (s * w, -0.12, -d - 0.05), (s * (w + 0.05), 0.165, d + 0.05))
        m.box("wood", (-w, -0.12, s * d), (w, 0.165, s * (d + 0.05)))
        for t in (-1, 1):                   # seats in the corners
            corner = [(s * (w + 0.06), t * (d + 0.06)), (s * (w - 0.30), t * (d + 0.06)), (s * (w + 0.06), t * (d - 0.30))]
            corner = corner if s * t < 0 else corner[::-1]
            color = "plastic_yellow" if s == t else "plastic_blue"
            m.face(color, [(x, 0.190, z) for x, z in corner])
            m.face(color, [(x, 0.165, z) for x, z in corner[::-1]])
            for (ax, az), (bx, bz) in zip(corner, corner[1:] + corner[:1]):
                m.face(color, [(ax, 0.165, az), (bx, 0.165, bz), (bx, 0.190, bz), (ax, 0.190, az)])
    return m


HEAP = 0.30                                 # high


def sandbox_takeoff(name, half=0.9):
    """Sand shovelled out of the box and patted into a ramp, dug up by the wheels since: who jumps it knows what comes. Its lip is at the origin."""
    m, bend = Mesh(name), lambda t: HEAP * min(max(t, 0.0), 1.0) ** 1.4

    def y(x, z):
        spill = 0.06 * math.sin(5.1 * z + 1.0) + 0.05 * math.sin(9.7 * z)
        flank = min(max((half + 0.42 + spill * math.copysign(1, x) - abs(x)) / 0.42, 0.0), 1.0)
        foot = 1.55 + 0.05 * math.sin(6 * x)
        along = bend((z + foot) / 1.55) if z < 0 else HEAP - 0.20 * min(z / 0.35, 1.0)
        thrown = 0.022 * math.exp(-(x / 0.75) ** 2) * min(max((z + foot + 0.42 + 0.10 * math.sin(7 * x) + 0.05 * math.sin(17 * x)) / 0.30, 0.0), 1.0) * min(max(-z / 0.6, 0.0), 1.0)      # back onto the lane, by the wheels
        lumps = 0.007 * math.sin(11 * x + 2 * math.sin(5 * z)) * math.sin(9 * z + 1.5 * math.sin(4 * x)) + 0.004 * math.sin(23 * x + 3 * math.sin(4 * z)) * math.sin(19 * z) + 0.003 * math.sin(61 * x + 5 * math.sin(9 * z)) * math.sin(53 * z + 2 * math.sin(13 * x))
        marks = wheel_marks(x, z, TAKEOFFS) * min(max((z + foot + 0.45) / 0.35, 0.0), 1.0)
        return max(along, thrown) * flank * flank * (3 - 2 * flank) - 0.012 + (lumps + marks) * flank
    m.grid("sand", [[(x, y(x, z), z) for x in np.linspace(-half - 0.5, half + 0.5, 155)] for z in np.linspace(0.38, -2.10, 170)])
    return m


def lawn_ramp(name):
    """Plywood on a frame, narrower than what it is for."""
    m = Mesh(name)
    half = (LEAP[1] - LEAP[0]) / 2
    wooden_ramp(m, curve(-half, half, 0.004, LEAP[2], steps=4), 2.8)
    return m


def sand_mould(name):
    """What a bucket leaves when it is lifted."""
    m = Mesh(name)
    m.lathe("sand_wet", [(0.105, -0.01), (0.084, 0.02), (0.064, 0.15), (0.056, 0.156), (0, 0.156)], 24)
    return m


def sand_castle(name):
    """Turned out of buckets: four towers, their walls, a keep with a flag."""
    m = Mesh(name)

    def tower(x, z, r, y, h):
        with m.at(x, y, z):
            m.lathe("sand_wet", [(r, 0), (r * 0.80, h), (0, h)], 18)
            for k in range(6):
                with m.at(yaw=k * math.pi / 3):
                    m.box("sand_wet", (-r * 0.22, h - 0.003, r * 0.52), (r * 0.22, h + r * 0.34, r * 0.80))
    m.lathe("sand_wet", [(0.36, -0.03), (0.30, 0.035), (0, 0.04)], 28)
    for x in (-1, 1):
        for z in (-1, 1):
            tower(x * 0.17, z * 0.17, 0.066, 0.03, 0.13)
    for k in range(4):
        with m.at(yaw=k * math.pi / 2):
            m.box("sand_wet", (-0.13, 0.03, 0.150), (0.13, 0.115, 0.190))
            for x in (-0.075, 0.0, 0.075):
                m.box("sand_wet", (x - 0.018, 0.112, 0.152), (x + 0.018, 0.140, 0.188))
    m.box("soil", (-0.028, 0.03, 0.188), (0.028, 0.090, 0.193))         # the gate
    tower(0, 0, 0.098, 0.03, 0.17)
    tower(0, 0, 0.060, 0.20, 0.10)
    m.tube("wood", [(0, 0.28, 0), (0, 0.46, 0)], 0.003, 6)
    for turn in (0, math.pi):
        m.face("plastic_red", [(0, 0.455, 0), (0, 0.395, 0), (0.09, 0.425, 0)][::1 if turn else -1])
    for k in range(9):                                                  # shells
        a = k * 0.7
        m.sphere("paint_white", (0.315 * math.cos(a), 0.034, 0.315 * math.sin(a)), (0.014, 0.008, 0.011), 8)
    return m


def toy_bucket(name, color):
    m = Mesh(name)
    m.lathe(color, [(0.065, 0), (0.086, 0.155), (0.094, 0.158), (0.094, 0.168), (0.082, 0.168), (0.062, 0.012), (0, 0.012)], 24)
    m.tube("plastic_white", [(0.092 * math.cos(a), 0.158 + 0.085 * math.sin(a), 0.03 * math.sin(a)) for a in np.linspace(0, math.pi, 13)], 0.004, 6)
    return m


def toy_spade(name, color):
    m = Mesh(name)
    m.tube(color, [(0, 0.014, -0.17), (0, 0.016, 0.05)], 0.010, 8)
    m.tube(color, [(-0.035, 0.014, -0.18), (0.035, 0.014, -0.18)], 0.010, 8)
    blade = [[(x * (1 - 0.35 * t ** 3), 0.006 + 0.012 * (x / 0.048) ** 2 + 0.006 * (1 - t), 0.05 + 0.15 * t) for x in np.linspace(-0.048, 0.048, 7)] for t in np.linspace(1, 0, 8)]
    m.grid(color, blade)
    m.grid(color, [[(x, y - 0.004, z) for x, y, z in row] for row in blade[::-1]])
    return m


def toy_rake(name, color):
    m = Mesh(name)
    m.tube(color, [(0, 0.030, -0.19), (0, 0.030, 0.17)], 0.010, 8)
    m.tube(color, [(-0.065, 0.030, 0.17), (0.065, 0.030, 0.17)], 0.010, 8)
    for x in np.linspace(-0.06, 0.06, 5):
        m.tube(color, [(x, 0.030, 0.17), (x, 0.002, 0.185)], 0.006, 6)
    return m


def star_mould(name, color):
    m = Mesh(name)
    star = [((0.075 if k % 2 == 0 else 0.036) * math.sin(k * math.pi / 5), (0.075 if k % 2 == 0 else 0.036) * math.cos(k * math.pi / 5)) for k in range(10)]
    for (ax, az), (bx, bz) in zip(star, star[1:] + star[:1]):
        m.face(color, [(ax, 0, az), (bx, 0, bz), (bx * 0.85, 0.036, bz * 0.85), (ax * 0.85, 0.036, az * 0.85)])
        m.face(color, [(0, 0.038, 0), (ax * 0.85, 0.036, az * 0.85), (bx * 0.85, 0.036, bz * 0.85)])
    return m


def toy_truck(name, color):
    m = Mesh(name)
    m.box("plastic_red", (-0.055, 0.045, 0.045), (0.055, 0.150, 0.150))
    m.box("plastic_blue", (-0.046, 0.095, 0.149), (0.046, 0.138, 0.153))
    m.box("plastic_black", (-0.045, 0.035, -0.160), (0.045, 0.055, 0.150))
    m.box(color, (-0.070, 0.055, -0.165), (0.070, 0.068, 0.035))
    for s in (-1, 1):
        m.box(color, (s * 0.062, 0.068, -0.165), (s * 0.070, 0.125, 0.035))
        m.box(color, (-0.062, 0.068, s * 0.096 - 0.069), (0.062, 0.125, s * 0.096 - 0.061))
        for z in (-0.105, 0.100):
            m.tube("plastic_black", [(s * 0.048, 0.036, z), (s * 0.078, 0.036, z)], 0.036, 16)
            m.tube("plastic_yellow", [(s * 0.076, 0.036, z), (s * 0.080, 0.036, z)], 0.017, 12)
    return m


def pool_takeoff(name, width=2.2):
    m, (start, end, height) = Mesh(name), KICK
    half = (end - start) / 2
    wooden_ramp(m, curve(-half, half, 0.004, height, 0.4, 14), width, "paint_chipped_red", "paint_chipped_red")
    m.beam("steel_worn", (-width / 2, height - 0.010, half + 0.005), (width / 2, height - 0.010, half + 0.005), 0.028)
    return m


# ---------------------------------------------------------------- showing the way

def chevron_board(name, left):
    """Hand-painted arrows on three planks at a corner, seen from +Z. left: which way the driver turns."""
    m, a, b = Mesh(name), *((0, 1) if left else (1, 0))
    for x in (-0.62, 0.62):
        m.box("wood_grey", (x - 0.03, -0.3, -0.055), (x + 0.03, 0.78, -0.016), grain=(0, 1, 0))
        m.beam("wood_grey", (x, 0.55, -0.05), (x, -0.05, -0.38), 0.035)
    for k, (slip, tilt) in enumerate(((0.012, 0.004), (-0.010, -0.005), (0.004, 0.002))):
        y0, y1 = 0.24 + k * 0.168, 0.24 + k * 0.168 + 0.163
        with m.at(slip, 0, 0.002 * k, roll=tilt):
            m.box("wood_dark", (-0.75, y0, -0.016), (0.75, y1, 0.0), grain=(1, 0, 0))
            for q in range(3):
                x0, x1, v0, v1 = -0.75 + 0.5 * q, -0.25 + 0.5 * q, (y0 - 0.24) / 0.5, (y1 - 0.24) / 0.5
                m.face("board_chevron", [(x0, y0, 0.001), (x1, y0, 0.001), (x1, y1, 0.001), (x0, y1, 0.001)], uv=[(v0, a), (v0, b), (v1, b), (v1, a)])
            for x in (-0.62, 0.62):
                m.sphere("steel_worn", (x, (y0 + y1) / 2, 0.002), (0.013, 0.013, 0.006), 8)
    return m


def barricade(name, lit=True):
    m = Mesh(name)
    for x in (-0.68, 0.68):
        for s in (-1, 1):
            m.beam("steel", (x, 0, s * 0.30), (x, 1.02, s * 0.03), 0.04)
    for s in (-1, 1):
        with m.at(yaw=0 if s > 0 else math.pi):
            for y in (0.34, 0.76):
                z = 0.30 - 0.27 * (y + 0.1) / 1.02 + 0.03
                m.box("plastic_white", (-0.78, y, z - 0.02), (0.78, y + 0.21, z))
                m.face("barricade", [(-0.78, y, z + 0.002), (0.78, y, z + 0.002), (0.78, y + 0.21, z + 0.002), (-0.78, y + 0.21, z + 0.002)], uv=[(0, 1), (1, 1), (1, 0.8), (0, 0.8)])
    for x in (-0.55, 0.55):
        m.box("plastic_yellow", (x - 0.06, 1.0, -0.035), (x + 0.06, 1.05, 0.035))
        m.sphere("bulb" if lit else "plastic_orange", (x, 1.12, 0), (0.075, 0.075, 0.035), 14)
    return m


def sandbag(m, half=(0.19, 0.050, 0.105)):
    """A flat pillow draped over what it holds down, its corners pinched, its end tied."""
    rows = []
    for lat in np.linspace(-math.pi / 2, math.pi / 2, 9):
        row = []
        for a in -np.linspace(0, 2 * math.pi, 28, endpoint=False):
            c, s = math.cos(a), math.sin(a)
            x, z = (half[k] * math.copysign(abs(v) ** 0.55, v) * math.cos(lat) ** 0.45 for k, v in ((0, c), (2, s)))
            wrinkle = 1 + 0.05 * math.sin(7 * a + 3 * lat) * math.cos(lat)
            row.append((x * wrinkle, half[1] * math.sin(lat) * (1 - 0.35 * abs(x / half[0]) ** 3) + 0.025 - 0.05 * (x / half[0]) ** 2, z * wrinkle))
        rows.append(row)
    m.grid("sandbag", rows, closed=True)
    m.tube("sandbag", [(half[0] * 0.95, -0.02, 0), (half[0] * 1.08, -0.018, 0.004), (half[0] * 1.25, -0.022, 0.012)], [0.022, 0.009, 0.024], 10)


def board_sign(name, material, width, height):
    """On two legs leaning back, facing +Z."""
    m = Mesh(name)
    with m.at(pitch=-0.12):
        flat_sign(m, material, -width / 2, width / 2, 0.30, 0.30 + height, 0.012)
        for x in (-width * 0.36, width * 0.36):
            m.box("steel", (x - 0.02, 0, -0.03), (x + 0.02, 0.30 + height, 0.004))
    for x in (-width * 0.36, width * 0.36):
        m.beam("steel", (x, 0.3 + height * 0.7, -0.10), (x, 0, -0.48), 0.03)
        m.beam("iron", (x, 0.03, -0.62), (x, 0.03, 0.18), 0.05)
        for z, sag in ((-0.50, 0.0), (0.09, 0.2)):         # held down by sandbags
            with m.at(x, 0.05, z, yaw=sag):
                sandbag(m)
        with m.at(pitch=-0.12):
            for y in (0.34, 0.26 + height):
                m.sphere("steel", (x, y, 0.013), (0.011, 0.011, 0.006), 8)
    return m


def marker_flag(name, color):
    """A scrap of cloth hemmed around a wire, one corner frayed."""
    m, cloth = Mesh(name), "cloth_" + color
    m.tube("steel", [(0, -0.05, 0), (0.002, 0.2, 0.002), (0, 0.42, 0)], 0.0025, 5)
    m.sphere("steel", (0, 0.422, 0), 0.005, 6)
    fold = lambda u, v: 0.020 * math.sin(u * 5.5) * u ** 0.6 + 0.008 * math.sin(u * 13 + v * 3) * u
    U, V = np.linspace(0, 1, 13), np.linspace(1, 0, 6)
    m.grid(cloth, [[(0.17 * u + 0.004 * math.sin(v * 40) * (u > 0.99), 0.41 - 0.11 * v - 0.028 * u * u - 0.010 * u * v, fold(u, v)) for u in U] for v in V])
    m.tube(cloth, [(0, 0.298, 0), (0, 0.412, 0)], 0.0052, 6)
    for v in (0.06, 0.94):
        m.tube(cloth, [(0.17 * u, 0.41 - 0.11 * v - 0.028 * u * u - 0.010 * u * v, fold(u, v)) for u in U], 0.0016, 4)
    for v in (0.2, 0.45, 0.8):
        m.tube(cloth, [(0.168, 0.382 - 0.12 * v, fold(1, v)), (0.180, 0.374 - 0.12 * v, fold(1, v) + 0.004), (0.190, 0.360 - 0.12 * v, fold(1, v))], 0.0008, 3)
    return m


def garden_arch(name, span, seed=1):
    """A climbing arch over the lane."""
    m, rng = Mesh(name), np.random.default_rng(seed)
    half, top = span / 2, 2.25
    for s in (-1, 1):
        for z in (-0.32, 0.32):
            m.box("paint_white", (s * half - 0.04, -0.3, z - 0.04), (s * half + 0.04, top, z + 0.04))
        for y in np.arange(0.25, top, 0.28):
            m.box("paint_white", (s * half - 0.012, y, -0.32), (s * half + 0.012, y + 0.03, 0.32))
    for z in (-0.32, 0.32):
        m.box("paint_white", (-half - 0.3, top, z - 0.035), (half + 0.3, top + 0.14, z + 0.035))
    for x in np.arange(-half - 0.2, half + 0.21, 0.30):
        m.box("paint_white", (x - 0.02, top + 0.14, -0.5), (x + 0.02, top + 0.21, 0.5))
    for turn in (0, math.pi):
        with m.at(yaw=turn):
            flat_sign(m, "sign_garden", -0.72, 0.72, 1.92, 2.22, 0.365, "wood")
    from plants import card, random_direction
    for _ in range(900):                    # roses and leaves
        t = rng.random()
        s, edge = (-1 if rng.random() < 0.5 else 1), rng.random()
        at = vec(s * half, 0.1 + edge * top, rng.uniform(-0.36, 0.36)) if t < 0.6 else vec(rng.uniform(-half, half), top + 0.17, rng.uniform(-0.45, 0.45))
        card(m, "leaves_small", at + random_direction(rng) * 0.09, random_direction(rng) + UP * 0.3, random_direction(rng), rng.uniform(0.12, 0.22), random_direction(rng) + UP * 0.4)
        if rng.random() < 0.10:
            m.sphere("plastic_pink" if rng.random() < 0.7 else "plastic_white", at + random_direction(rng) * 0.13, (0.045, 0.035, 0.045), 8)
    return m


def string_lights(m, a, b, sag=0.35, gap=0.45):
    """Bulbs on a wire from a to b."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    n = max(4, int(np.linalg.norm(b - a) / gap))
    line = [a + (b - a) * t - UP * sag * (1 - (2 * t - 1) ** 2) for t in np.linspace(0, 1, n + 1)]
    m.tube("rubber", line, 0.006, 4, caps=False)
    for p in line[1:-1]:
        m.cylinder("plastic_black", p - UP * 0.045, 0.014, 0.045, 8)
        m.sphere("bulb", p - UP * 0.075, (0.028, 0.036, 0.028), 8)


# ---------------------------------------------------------------- roadworks

def concrete_pipe(m, length, radius, seed):
    """Along Y: the plain end below, the bell that takes the next pipe on top. Its rims are chipped."""
    rng, a = np.random.default_rng(seed), -np.linspace(0, 2 * math.pi, 40, endpoint=False)
    barrel, inside, socket = radius - 0.045, radius - 0.105, radius - 0.040

    def ring(r, y, broken=0.0):
        chip = sum(broken * rng.uniform(0.4, 1) * np.exp(-((np.angle(np.exp(1j * (a - at))) / rng.uniform(0.05, 0.16)) ** 2)) for at in rng.uniform(0, 6.28, 6)) if broken else 0 * a
        return np.stack([(r - chip) * np.cos(a), y - np.sign(y) * chip + (y == 0) * chip, (r - chip) * np.sin(a)], 1)
    rings = [ring(inside, 0), ring(barrel - 0.008, 0), ring(barrel, 0.012, 0.012), ring(barrel, length - 0.30), ring(radius, length - 0.22), ring(radius, length - 0.012, 0.022), ring(radius - 0.010, length),
             ring(socket, length), ring(socket, length - 0.10), ring(inside, length - 0.10), ring(inside, 0)]
    for low, high in zip(rings, rings[1:]):
        m.grid("concrete", [low, high], closed=True)
    for side in (-1, 1):                    # what the rain left inside
        t = math.pi / 2 + side * np.linspace(0, 0.6, 5)
        rows = [[((inside - 0.003) * math.cos(k), y, (inside - 0.003) * math.sin(k)) for k in t[::side]] for y in (0.02, length - 0.12)]
        m.grid("silt", rows, [[(1 - abs(k - math.pi / 2) / 0.6 * 0.7, y) for k in t[::side]] for y in (0, length)])


def concrete_pipes(name, length=2.2, radius=0.36):
    """Three pipes on skids, wedged and strapped together."""
    m, barrel = Mesh(name), radius - 0.045
    centres = [(-radius * 1.02, radius), (radius * 1.02, radius), (0, radius * 2.76)]
    for k, (x, y) in enumerate(centres):
        with m.at(x, y, -length / 2, pitch=math.pi / 2):
            concrete_pipe(m, length, radius, 5 + k)
    for k, (x, y) in enumerate(centres):    # the maker's stencil
        for middle in ((math.pi - 0.15, 0.15) if k == 2 else (math.pi - 0.1,) if k == 0 else (0.1,)):
            t, r = np.linspace(middle + 0.42, middle - 0.42, 9), barrel + 0.002
            way = 1 if math.cos(middle) > 0 else -1
            m.grid("stencil_pipe", [[(x + r * math.cos(b), y + r * math.sin(b), z) for b in t[::way]] for z in (0.42, -0.42)][::1], [[(u, 0.5 + 0.5 * (b - middle) / -0.42) for b in t[::way]] for u in ((0, 1) if way > 0 else (1, 0))])
    for z in (-0.72, 0.38):                 # skids, wedges and steel straps
        m.box("wood_grey", (-radius * 2.35, 0, z - 0.05), (radius * 2.35, radius - barrel, z + 0.05), grain=(1, 0, 0))
        for s in (-1, 1):
            x0, x1 = radius * 1.62, radius * 2.2
            m.face("wood", [(s * x0, 0.045, z + 0.045), (s * x1, 0.045, z + 0.045), (s * x1, 0.20, z + 0.045)][::s])
            m.face("wood", [(s * x0, 0.045, z - 0.045), (s * x1, 0.045, z - 0.045), (s * x1, 0.20, z - 0.045)][::-s])
            m.face("wood", [(s * x0, 0.045, z + 0.045), (s * x1, 0.20, z + 0.045), (s * x1, 0.20, z - 0.045), (s * x0, 0.045, z - 0.045)][::s])
            m.face("wood", [(s * x1, 0.045, z - 0.045), (s * x1, 0.20, z - 0.045), (s * x1, 0.20, z + 0.045), (s * x1, 0.045, z + 0.045)][::s])
        around = []
        for b in np.linspace(0, 2 * math.pi, 61):
            out = np.array([math.cos(b), math.sin(b)])
            x, y = max(centres, key=lambda c: c[0] * out[0] + c[1] * out[1]) + out * (barrel + 0.005)
            around.append(vec(x, y, z + 0.14))
        for shift in (-0.008, 0.0, 0.008):
            m.tube("steel_worn", [p + vec(0, 0, shift) for p in around], 0.0045, 4, caps=False)
        m.box("steel_worn", (-0.03, radius * 2.76 + barrel, z + 0.115), (0.03, radius * 2.76 + barrel + 0.018, z + 0.165))
    return m


def barrel(name):
    """The orange and white drum of American roadworks, scuffed, weighted by a tire's sidewall."""
    m = Mesh(name)
    m.lathe("rubber", [(0.30, 0), (0.335, 0.012), (0.34, 0.035), (0.325, 0.058), (0.29, 0.066), (0.24, 0.062)], 32)
    for k in range(5):
        r, y = 0.255 - 0.012 * k, 0.07 + 0.165 * k
        band = "barrel_white" if k % 2 else "barrel_orange"
        m.lathe(band, [(r - 0.006, y), (r, y + 0.012), (r - 0.004, y + 0.075), (r, y + 0.138), (r - 0.006, y + 0.15)], 32)
        m.lathe("barrel_orange", [(r - 0.006, y + 0.15), (r - 0.018, y + 0.157), (r - 0.018, y + 0.165)], 32)     # the step between two bands
    m.lathe("barrel_orange", [(0.189, 0.895), (0.192, 0.908), (0.175, 0.922), (0.15, 0.915), (0, 0.912)], 32)
    m.tube("barrel_orange", [(-0.085, 0.90, 0), (-0.082, 0.975, 0), (-0.05, 1.0, 0), (0.05, 1.0, 0), (0.082, 0.975, 0), (0.085, 0.90, 0)], 0.014, 10)
    return m


def gravel_heap(name, seed, radius=1.3, height=0.75, material="gravel"):
    m, rng = Mesh(name), np.random.default_rng(seed)
    bumps = rng.normal(0, 0.035, (9, 26))
    m.grid(material, [[(radius * r * (1 + bumps[i, j]) * math.cos(-a), height * (1 - r) ** 1.15 + bumps[i, j] * height * 0.8 * (r < 1) - 0.03 * (r >= 1), radius * r * (1 + bumps[i, j]) * math.sin(-a))
                       for j, a in enumerate(np.linspace(0, 2 * math.pi, 26, endpoint=False))] for i, r in enumerate(np.linspace(1, 0.02, 9))], closed=True)
    return m


def shovel(name):
    m = Mesh(name)
    m.tube("wood", [(0, 0.05, 0), (0, 1.15, 0)], 0.016, 8)
    m.box("plastic_red", (-0.07, 1.14, -0.015), (0.07, 1.17, 0.015))
    m.grid("steel", [[(x, y, 0.03 * (x / 0.11) ** 2) for x in (-0.11, -0.05, 0, 0.05, 0.11)] for y in (-0.22, -0.05, 0.10)])
    m.grid("steel", [[(x, y, 0.03 * (x / 0.11) ** 2 - 0.003) for x in (0.11, 0.05, 0, -0.05, -0.11)] for y in (-0.22, -0.05, 0.10)])
    return m
