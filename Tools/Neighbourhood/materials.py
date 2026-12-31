# Every material of the scene, and the textures they use, all generated: tileable noise, no photo but those of scans.py.
import math, os, struct, zlib
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import chalk, scans

SIZE = 1024


def write_png(path, image):
    image = np.clip(image * 255 + 0.5, 0, 255).astype(np.uint8)
    h, w, channels = image.shape
    raw = np.concatenate([np.zeros((h, 1), np.uint8), image.reshape(h, -1)], 1).tobytes()

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if channels == 4 else 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def noise(seed, low, high, stretch=(1, 1), size=SIZE):
    """Tileable noise in [0, 1]: white noise kept between two frequencies (cycles per tile)."""
    spectrum = np.fft.rfft2(np.random.default_rng(seed).standard_normal((size, size)))
    fy = np.fft.fftfreq(size, 1 / size)[:, None] * stretch[1]
    fx = np.fft.rfftfreq(size, 1 / size)[None, :] * stretch[0]
    f = np.hypot(fx, fy)
    spectrum *= np.exp(-(f / high) ** 2) * (1 - np.exp(-(f / low) ** 2)) / np.maximum(f, 1) ** 0.6
    n = np.fft.irfft2(spectrum, (size, size))
    return np.clip(0.5 + (n - n.mean()) / (n.std() * 5), 0, 1)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return np.asarray(a, float) + (np.asarray(b, float) - np.asarray(a, float)) * t[..., None]


def normal_map(height, strength):
    """Green up. height in [0, 1], strength in texels."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength / 2
    dy = (np.roll(height, 1, 0) - np.roll(height, -1, 0)) * strength / 2
    n = np.stack([-dx, -dy, np.ones_like(dx)], 2)
    return n / np.linalg.norm(n, axis=2, keepdims=True) * 0.5 + 0.5


def coordinates(size=SIZE):
    axis = (np.arange(size) + 0.5) / size
    return np.meshgrid(axis, axis)


def cells(seed, n, x, y):
    """Distances to the two nearest of n x n jittered points, and a random number for the nearest. Tileable."""
    rng = np.random.default_rng(seed)
    centres, tint = rng.random((n, n, 2)) * 0.8 + 0.1, rng.random((n, n))
    x, y = x * n, y * n
    first, second, value = np.full(x.shape, 9.0), np.full(x.shape, 9.0), np.zeros(x.shape)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            cx, cy = np.floor(x) + dx, np.floor(y) + dy
            i, j = (cy % n).astype(int), (cx % n).astype(int)
            d = np.hypot(cx + centres[i, j, 0] - x, cy + centres[i, j, 1] - y)
            nearer = d < first
            second = np.where(nearer, first, np.minimum(second, d))
            first, value = np.where(nearer, d, first), np.where(nearer, tint[i, j], value)
    return first, second, value


def asphalt():
    """Crushed stones of three sizes, worn flat, in bitumen gone grey. The cracks are geometry, see cracks.py."""
    size = 2048
    u, v = coordinates(size)
    grain, patch, pores = noise(1, 200, 900, size=size), noise(2, 1, 6, size=size), noise(3, 40, 160, size=size)
    color, height = mix((0.225, 0.222, 0.22), (0.30, 0.295, 0.285), patch) * (0.72 + 0.56 * grain[..., None]), 0.25 * grain
    kinds = np.array([(0.40, 0.39, 0.37), (0.33, 0.33, 0.335), (0.48, 0.455, 0.42), (0.27, 0.265, 0.26), (0.43, 0.38, 0.33), (0.36, 0.355, 0.34)])
    for k, (n, present) in enumerate(((430, 0.55), (290, 0.50), (180, 0.28))):
        first, second, pick = cells(4 + k, n, u, v)
        stone = (pick < present) * smooth(0.10, 0.28, second - first) * (first < 0.55)
        tone = kinds[(pick * 991 % len(kinds)).astype(int)] * (0.82 + 0.36 * (pick * 53 % 1))[..., None] * (0.85 + 0.3 * grain[..., None])
        color, height = mix(color, tone, stone * 0.85), np.maximum(height, stone * (0.55 + 0.15 * k))
    pit = smooth(0.66, 0.76, pores)
    return color * (1 - 0.45 * pit[..., None]), normal_map(height - 0.6 * pit, 1.1)


def concrete():
    grain, stain = noise(5, 40, 350), noise(6, 1, 8)
    dirt, bubbles = smooth(0.45, 0.85, noise(7, 1, 9)), smooth(0.74, 0.80, noise(8, 130, 330))
    color = mix((0.50, 0.485, 0.45), (0.66, 0.645, 0.61), stain) * (0.86 + 0.28 * grain[..., None]) * (1 - 0.30 * bubbles[..., None])
    return mix(color, (0.40, 0.375, 0.33), dirt * 0.45), normal_map(grain * 0.4 - 0.6 * bubbles, 2)


def sidewalk():     # one slab per tile, a tooled joint at its edge
    color, _ = concrete()
    u, _ = coordinates()
    joint = 1 - smooth(0.004, 0.010, np.minimum(u, 1 - u))
    broom = noise(9, 30, 300, (0.08, 1))
    return color * (1 - 0.55 * joint[..., None]) * (0.93 + 0.14 * broom[..., None]), normal_map(broom * 0.35 - joint * 1.5, 4)


def bricks(columns, rows, base, dark, mortar):
    u, v = coordinates()
    row = np.floor(v * rows)
    x = u * columns + 0.5 * (row % 2)
    cell = np.floor(x) % columns
    pick = np.random.default_rng(10).random((rows, columns))[row.astype(int), cell.astype(int)]
    fx, fy = x % 1, v * rows % 1
    edge = np.minimum(np.minimum(fx, 1 - fx) / columns, np.minimum(fy, 1 - fy) / rows)
    grain = noise(11, 30, 300)
    face = smooth(0.0035, 0.007, edge + (grain - 0.5) * 0.004)
    color = mix(mortar, mix(base, dark, pick), face) * (0.8 + 0.4 * grain[..., None])
    return color, normal_map(face + grain * 0.25, 7)


def shingles():
    u, v = coordinates()
    rows, columns = 14, 8
    row = np.floor(v * rows)
    x = u * columns + np.random.default_rng(12).random(rows)[row.astype(int)]
    cell = (np.floor(x) % columns).astype(int)
    pick = np.random.default_rng(13).random((rows, columns))[row.astype(int), cell]
    fx, fy = x % 1, v * rows % 1            # fy grows down the roof: the butt edge is at 1
    slot = 1 - smooth(0.012, 0.03, np.minimum(fx, 1 - fx))
    grain = noise(14, 80, 450)
    shade = (0.62 + 0.55 * pick) * (0.75 + 0.5 * grain) * (1 - 0.65 * slot) * (1 - 0.6 * smooth(0.90, 1.0, fy)) * (0.75 + 0.25 * smooth(0, 0.2, fy))
    return np.repeat(shade[..., None], 3, 2) * 0.62, normal_map(fy * 0.9 - slot * 0.5 + grain * 0.3, 7)


def grass_ground():
    fine, patch = noise(15, 40, 400), noise(16, 1, 7)
    color = mix((0.25, 0.335, 0.125), (0.34, 0.39, 0.185), patch) * (0.65 + 0.7 * fine[..., None])
    earth, straw = smooth(0.60, 0.72, noise(100, 12, 90)), np.maximum(smooth(0.66, 0.74, noise(101, 20, 380, (1, 0.12))), smooth(0.66, 0.74, noise(102, 20, 380, (0.12, 1))))
    color = mix(mix(color, (0.17, 0.125, 0.085), earth * 0.5), (0.45, 0.42, 0.25), straw * 0.4)
    return color, normal_map(fine * 0.7 + straw * 0.4 - earth * 0.3, 5)


def soil():
    lumps, chips = noise(17, 8, 120), noise(18, 40, 300, (1, 0.35))
    color = mix((0.19, 0.13, 0.09), (0.36, 0.25, 0.165), lumps) * (0.5 + chips[..., None])
    return color, normal_map(lumps + chips * 0.6, 12)


def gravel():
    """Stones of four sizes over sand. The colour holds no shading: the relief is the normal map's."""
    u, v = coordinates()
    u, v = u + 0.012 * (noise(60, 8, 60) - 0.5), v + 0.012 * (noise(61, 8, 60) - 0.5)       # uneven outlines
    grain = noise(62, 60, 480)
    color, height = mix((0.30, 0.25, 0.19), (0.44, 0.37, 0.28), grain), grain * 0.12
    kinds = np.array([(0.42, 0.39, 0.35), (0.52, 0.45, 0.36), (0.34, 0.31, 0.29), (0.60, 0.55, 0.47), (0.45, 0.34, 0.26), (0.50, 0.49, 0.47)])
    for k, (n, present, size) in enumerate(((90, 0.9, 0.52), (58, 0.7, 0.50), (36, 0.45, 0.46), (22, 0.22, 0.42))):
        first, _, pick = cells(63 + k, n, u, v)
        radius = size * (0.65 + 0.35 * (pick * 37 % 1))
        stone = (pick < present) & (first < radius)
        tone = kinds[(pick * 991 % len(kinds)).astype(int)] * (0.85 + 0.3 * (pick * 53 % 1))[..., None] * (0.88 + 0.24 * grain[..., None])
        color = np.where(stone[..., None], tone, color)
        height = np.where(stone, height * 0.3 + (0.5 + 12 / n) * np.sqrt(np.clip(1 - (first / radius) ** 2, 0, 1)) ** 0.7, height)
    return color, normal_map(height, 5)


def mulch():
    """Bark chips thrown on top of each other."""
    rng, (u, v) = np.random.default_rng(70), coordinates()
    color, height = np.ones((SIZE, SIZE, 3)) * (0.10, 0.062, 0.040), np.zeros((SIZE, SIZE))
    grain = noise(71, 60, 480)
    for k in range(1500):
        c, a, long, wide = rng.random(2), rng.uniform(0, math.pi), rng.uniform(0.018, 0.045), rng.uniform(0.006, 0.013)
        r = int(long * SIZE) + 2
        i, j = np.ix_((np.arange(-r, r) + int(c[1] * SIZE)) % SIZE, (np.arange(-r, r) + int(c[0] * SIZE)) % SIZE)
        y, x = np.mgrid[-r:r, -r:r] / SIZE
        p, q = x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
        chip = (np.abs(p) < long * (1 - 0.3 * (q / wide) ** 2)) & (np.abs(q) < wide)
        tone = np.array((0.42, 0.27, 0.17)) * rng.uniform(0.45, 1.25) + rng.uniform(0, 0.05)
        color[i, j] = np.where(chip[..., None], tone * (0.75 + 0.5 * grain[i, j, None]), color[i, j])
        height[i, j] = np.where(chip, 0.3 + 0.7 * k / 1500 - 0.25 * np.abs(q / wide) ** 3, height[i, j])
    return color, normal_map(height, 6)


def wood(seed, light, dark):                # the grain runs along U
    grain, streak = noise(seed, 4, 260, (1, 0.05)), noise(seed + 1, 2, 30, (1, 0.08))
    color = mix(dark, light, np.clip(0.55 * grain + 0.45 * streak, 0, 1) ** 0.9)
    return color, normal_map(grain, 5)


def plywood():
    """Peeled around the log: long arches along U, a few football patches where the knots were, greyed by the weather."""
    u, v = coordinates()
    field, fibre, wet = noise(72, 1, 7, (1, 0.22)), noise(73, 8, 420, (1, 0.03)), noise(74, 1, 7, (1, 0.6))
    late = (0.5 + 0.5 * np.sin(2 * math.pi * (3 * v + 9 * field))) ** 5
    color = mix((0.64, 0.51, 0.36), (0.47, 0.34, 0.22), np.clip(0.55 * late + 0.55 * (fibre - 0.35), 0, 1))
    color = mix(color, (0.43, 0.405, 0.365), 0.55 * smooth(0.42, 0.80, wet))
    for x, y in ((0.22, 0.31), (0.71, 0.12), (0.55, 0.78)):
        d = np.abs((u - x) / 0.038) + ((v - y) / 0.014) ** 2
        color = np.where((d < 1)[..., None], np.array((0.56, 0.43, 0.29)) * (0.85 + 0.3 * fibre[..., None]), color) * (1 - 0.45 * (np.abs(d - 1) < 0.07))[..., None]
    return color, normal_map(fibre * 0.6 + late * 0.12, 2)


def tread_plate():
    """Raised lozenges, one way then the other, shiny on top, grime between."""
    u, v = coordinates()
    n = 16
    i, j = np.floor(u * n), np.floor(v * n)
    x, y = u * n - i - 0.5, v * n - j - 0.5
    way = np.where((i + j) % 2 == 0, 1, -1)
    a, b = (x + way * y) * 0.7071, (x - way * y) * 0.7071
    bump = 1 - smooth(0.75, 1.0, np.abs(a) / 0.46 + (b / 0.13) ** 2)
    grime, rust = noise(130, 3, 60), noise(131, 2, 50)
    color = mix((0.27, 0.265, 0.26), (0.62, 0.62, 0.61), np.clip(0.25 + 0.7 * bump + 0.5 * (grime - 0.5), 0, 1))
    return mix(color, (0.30, 0.155, 0.075), 0.75 * smooth(0.62, 0.78, rust) * (1 - 0.6 * bump)), normal_map(bump + 0.1 * grime, 3)


def scuffed(seed, plastic):
    """Plastic that was dragged on the road: grey scrapes in bundles, dust, a film of soot."""
    scrapes, where, dust = noise(seed, 10, 400, (0.05, 1)), noise(seed + 1, 1, 9), noise(seed + 2, 2, 60)
    scraped = smooth(0.68, 0.76, scrapes) * smooth(0.56, 0.74, where)
    color = np.array(plastic) * (0.88 + 0.18 * dust)[..., None]
    return mix(color, (0.17, 0.165, 0.16), 0.6 * scraped), normal_map(0.3 * scrapes * scraped, 3)


def chipped(seed, paint, under):
    """Old paint: scratches along U, chips down to what it covers."""
    chips, scratches, fade = noise(seed, 5, 120), noise(seed + 1, 6, 300, (1, 0.03)), noise(seed + 2, 1, 12)
    bare = smooth(0.70, 0.73, chips + 0.35 * (scratches - 0.5) + 0.25 * (fade - 0.5))
    color = np.array(paint) * (0.80 + 0.35 * fade)[..., None]
    return mix(color, np.array(under) * (0.7 + 0.6 * scratches)[..., None], bare), normal_map(0.5 - 0.4 * bare + 0.08 * scratches, 2)


def silt():
    """Sand gathered along the edge at U = 1."""
    size = 512
    u, _ = coordinates(size)
    grain = noise(75, 60, 400, size=size)
    alpha = grain + 0.9 * (noise(76, 2, 14, (1, 0.5), size) - 0.5) > 0.86 - 0.62 * u ** 1.6
    return np.concatenate([mix((0.17, 0.13, 0.09), (0.40, 0.33, 0.24), noise(77, 30, 300, size=size)), alpha[..., None].astype(float)], 2)


def grime():
    """Fine dried mud, thick at U = 1."""
    size = 512
    u, _ = coordinates(size)
    alpha = noise(170, 90, 500, size=size) + 0.35 * (noise(171, 3, 20, size=size) - 0.5) > 0.98 - 0.62 * u ** 1.3
    return np.concatenate([mix((0.34, 0.28, 0.21), (0.52, 0.45, 0.36), noise(172, 30, 300, size=size)), alpha[..., None].astype(float)], 2)


def wheel_track():
    """Where tires polished the road, paler."""
    size = 512
    u, _ = coordinates(size)
    alpha = noise(80, 60, 400, size=size) + 0.6 * (noise(81, 1, 8, (1, 0.4), size) - 0.5) > 0.52 + 0.55 * np.abs(2 * u - 1) ** 2
    return np.concatenate([mix((0.36, 0.355, 0.345), (0.47, 0.46, 0.44), noise(82, 80, 400, size=size)), alpha[..., None].astype(float)], 2)


def oil_film():
    """Drops, close together in the middle of the lane."""
    size = 512
    u, _ = coordinates(size)
    alpha = noise(78, 40, 300, size=size) + 0.5 * (noise(79, 2, 12, size=size) - 0.5) > 0.655 + 0.75 * np.abs(2 * u - 1) ** 1.5
    return np.concatenate([np.ones((size, size, 3)) * (0.17, 0.165, 0.16), alpha[..., None].astype(float)], 2)


def bark():
    """Long plates between deep furrows, lichen on some."""
    u, v = coordinates()
    u, v = u + 0.030 * (noise(103, 2, 22) - 0.5), v + 0.05 * (noise(104, 2, 20) - 0.5)
    first, second, pick = cells(105, 6, u * 3 % 1, v)
    finer, finer2, _ = cells(106, 12, u * 3 % 1, v)
    grain, fibre = noise(25, 40, 300), noise(107, 20, 300, (0.10, 1))
    plate, split = smooth(0.02, 0.34, second - first), smooth(0.0, 0.10, finer2 - finer)
    height = plate * (0.75 + 0.25 * split) + 0.18 * fibre
    color = mix((0.085, 0.060, 0.045), mix((0.33, 0.27, 0.215), (0.46, 0.40, 0.335), pick), plate * (0.6 + 0.4 * split)) * (0.70 + 0.3 * fibre + 0.3 * grain)[..., None]
    lichen = smooth(0.60, 0.68, noise(108, 5, 60)) * smooth(0.5, 0.9, plate)
    return mix(color, (0.50, 0.54, 0.42), lichen * 0.65), normal_map(height, 13)


def bark_smooth():
    """Grey, in shallow strips that flake off."""
    grain, fibre, strip = noise(109, 40, 300), noise(110, 8, 200, (0.10, 1)), np.abs(noise(111, 3, 40, (0.14, 1)) - 0.5) * 2
    crack = 1 - smooth(0.0, 0.10, strip)
    color = mix((0.36, 0.325, 0.285), (0.52, 0.485, 0.44), fibre) * (0.8 + 0.4 * grain[..., None]) * (1 - 0.72 * crack[..., None])
    lichen = smooth(0.58, 0.64, noise(112, 4, 50))
    return mix(color, (0.55, 0.60, 0.48), lichen * 0.6), normal_map(0.5 * fibre - crack, 9)


def moss():
    """Thick low down, gone higher up. V goes down, U across the side it grows on."""
    size = 512
    u, v = coordinates(size)
    fine = noise(113, 50, 250, size=size)
    alpha = noise(114, 3, 26, size=size) + 0.15 * (fine - 0.5) > 0.52 + 0.42 * (1 - v) ** 0.8 + 0.5 * np.abs(2 * u - 1) ** 3
    return np.concatenate([mix((0.13, 0.19, 0.045), (0.36, 0.43, 0.12), fine), alpha[..., None].astype(float)], 2)


def spot(seed, low, high, dense, dark, light):
    """A disc of something that thins out at its edge."""
    size = 512
    u, v = coordinates(size)
    reach, fine = np.hypot(u - 0.5, v - 0.5) * 2, noise(seed, 40, 250, size=size)
    alpha = 0.6 * noise(seed + 1, low, high, size=size) + 0.4 * fine > dense + (1 - dense) * reach ** 2.2
    return np.concatenate([mix(dark, light, fine), alpha[..., None].astype(float)], 2)


def rut():
    """Pressed by the tires, with their lugs."""
    size = 512
    u, v = coordinates(size)
    lugs = (np.sin(2 * math.pi * (26 * v + 1.2 * np.abs(2 * u - 1))) > -0.35)
    alpha = lugs & (noise(118, 3, 40, size=size) > 0.40 + 0.3 * np.abs(2 * u - 1) ** 4)
    return np.concatenate([mix((0.16, 0.125, 0.095), (0.27, 0.22, 0.17), noise(119, 40, 250, size=size)), alpha[..., None].astype(float)], 2)


def stucco():
    bumps = noise(26, 30, 160)
    return np.ones((SIZE, SIZE, 3)) * (0.86 + 0.14 * bumps[..., None]), normal_map(bumps, 3)


def curtains():                             # a window seen from outside: drapes, a dark room between them
    u, v = coordinates(512)
    side = np.minimum(u, 1 - u)
    fold = 0.5 + 0.5 * np.sin(side * 150 + np.sin(v * 5) * 0.8)
    drape = smooth(0.012, 0, side - 0.24 - 0.05 * np.sin(v * 3))
    room = mix((0.045, 0.045, 0.05), (0.015, 0.014, 0.013), v)
    return mix(room, np.array([0.62, 0.58, 0.50]) * (0.45 + 0.55 * fold[..., None]), drape)


def blinds():
    _, v = coordinates(512)
    slat = v * 26 % 1
    down = smooth(0.74, 0.72, v)
    return mix(np.full((512, 512, 3), 0.02), np.array([0.72, 0.70, 0.64]) * (0.35 + 0.65 * smooth(0, 0.7, slat))[..., None], down)


def leaves(seed, light, dark, count, length, width):
    """A spray of leaves on a transparent background."""
    size = 512
    rng = np.random.default_rng(seed)
    image, alpha = np.ones((size, size, 3)) * dark, np.zeros((size, size))
    u, v = coordinates(size)
    for k in range(count):
        t = rng.random()
        angle = rng.uniform(-2.4, 2.4) * (1 - 0.4 * t) - np.pi / 2
        stem = np.array([0.5 + 0.10 * np.sin(5 * t), 0.95 - 0.62 * t])
        long = length * rng.uniform(0.75, 1.15)
        c = stem + np.array([np.cos(angle), np.sin(angle)]) * long * rng.uniform(0.5, 1.2)
        if min(c.min(), 1 - c.max()) < long * 0.52:
            continue
        x, y = u - c[0], v - c[1]
        a, b = (x * np.cos(angle) + y * np.sin(angle)) / long * 2, (-x * np.sin(angle) + y * np.cos(angle)) / (long * width) * 2
        inside = np.abs(b) < (1 - a * a) * (1 + 0.25 * a * -1)
        inside &= np.abs(a) < 1
        shade = rng.uniform(0.7, 1.15) * (0.75 + 0.25 * np.abs(np.clip(b, -1, 1))) * (1 - 0.35 * (np.abs(b) < 0.06))
        image[inside] = (np.array(dark) + (np.subtract(light, dark)) * rng.random())* shade[inside][:, None]
        alpha[inside] = 1
    twig = (np.abs(u - 0.5 - 0.10 * np.sin(5 * (0.95 - v) / 0.62)) < 0.006) & (v > 0.33)
    image[twig & (alpha == 0)] = (0.14, 0.10, 0.06)
    alpha[twig] = 1
    return np.concatenate([image, alpha[..., None]], 2)


def needles():
    size = 512
    u, v = coordinates(size)
    rng = np.random.default_rng(31)
    image, alpha = np.ones((size, size, 3)) * (0.03, 0.07, 0.03), np.zeros((size, size))
    for side in (-1, 1):
        for t in np.linspace(0.04, 0.93, 80):
            long = 0.36 * (1 - 0.75 * t) * rng.uniform(0.8, 1.1) + 0.03
            x = (u - 0.5) * side
            hit = (x > 0) & (x < long) & (np.abs(v - (0.97 - t) + x * 0.55) < 0.0055 * (1.25 - x / long))
            image[hit] = np.array((0.05, 0.13, 0.055)) * rng.uniform(0.7, 1.5)
            alpha[hit] = 1
    stem = (np.abs(u - 0.5) < 0.007) & (v > 0.04)
    image[stem], alpha[stem] = (0.16, 0.11, 0.07), 1
    return np.concatenate([image, alpha[..., None]], 2)


def chalk_grain(wear, size=512):
    """Where the road's grain took the chalk."""
    return noise(32, 60, 380, size=size) + 0.5 * (noise(33, 2, 9, size=size) - 0.5) > wear


def road_paint():
    return np.concatenate([np.ones((512, 512, 3)) * 0.93, chalk_grain(0.36)[..., None].astype(float)], 2)


def drawing(layers, seed, size=512):
    """By a child: each shape scribbled in, over the edge here and there, then gone round twice with a shaky hand."""
    u, v = coordinates(size)
    rng = np.random.default_rng(seed)
    image, alpha = np.ones((size, size, 3)) * 0.93, np.zeros((size, size), bool)

    def shaky(shape, amount):
        a, b = (amount * (noise(int(rng.integers(1 << 30)), 1, 6, size=size) - 0.5) for _ in range(2))
        return shape(u + a, v + b)

    def lay(where, color):
        image[where] = color
        alpha[where] = True
    for shape, line, fill in layers:
        if fill:
            angle, wave = rng.uniform(0.5, 1.1), noise(int(rng.integers(1 << 30)), 1, 5, size=size)
            across = (u * math.cos(angle) + v * math.sin(angle)) / 0.042 + 2.2 * wave
            lay(shaky(shape, 0.055) & (np.abs(across % 1 - 0.5) < 0.40), fill)
        for _ in range(2):
            inside = shaky(shape, 0.035)
            grown = np.any([np.roll(inside, step, (0, 1)) for step in ((4, 0), (-4, 0), (0, 4), (0, -4), (3, 3), (-3, 3), (3, -3), (-3, -3))], 0)
            shrunk = np.all([np.roll(inside, step, (0, 1)) for step in ((3, 0), (-3, 0), (0, 3), (0, -3))], 0)
            lay(grown & ~shrunk, line)
    border = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v)) > 0.008
    return np.concatenate([image, (alpha & border & chalk_grain(0.33, size))[..., None].astype(float)], 2)


def chalk_line(color, seed):
    """A line along V drawn on hands and knees: two passes that part and meet again."""
    size = 1024
    u, _ = coordinates(size)
    alpha = np.zeros((size, size), bool)
    for k in range(2):
        path, press = noise(seed + k, 1, 7, size=size)[:, :1], noise(seed + 10 + k, 2, 30, size=size)[:, :1]
        alpha |= np.abs(u - 0.5 - 0.75 * (path - 0.5)) < 0.13 + 0.14 * press
    alpha &= chalk_grain(0.35, size)
    return np.concatenate([np.ones((size, size, 3)) * color, alpha[..., None].astype(float)], 2)[:, ::8]


def chevron(u, v):                          # pointing to the top
    return np.abs(v - 0.25 - np.abs(u - 0.5) * 0.9) < 0.14


def rubber_marks():
    """What tires leave on the line: streaks along V."""
    size = 512
    u, _ = coordinates(size)
    streaks = noise(34, 6, 90, (0.03, 1), size) + 0.35 * (noise(35, 30, 200, size=size) - 0.5)
    alpha = streaks > 0.52 + 0.45 * np.abs(2 * u - 1) ** 2
    return np.concatenate([np.ones((size, size, 3)) * 0.13, alpha[..., None].astype(float)], 2)


def boards(color, ink, shape):
    """Hand-painted plywood."""
    u, v = coordinates(512)
    image = mix(color, ink, shape(u, v).astype(float)) * (0.82 + 0.3 * noise(36, 3, 200, (0.1, 1), 512)[..., None])
    return image


def maple_leaf(seed, light, dark):
    """One leaf lying flat, its stem at the bottom."""
    size = 256
    u, v = coordinates(size)
    x, y = (u - 0.5) * 2.15, (0.56 - v) * 2.15
    r, a = np.hypot(x, y), np.arctan2(x, y)
    lobe = np.zeros_like(r)
    for angle, long, wide in ((0, 1.0, 0.36), (0.95, 0.92, 0.34), (-0.95, 0.92, 0.34), (1.95, 0.60, 0.34), (-1.95, 0.60, 0.34)):
        d = np.abs(a - angle)
        lobe = np.maximum(lobe, long * np.clip(1 - (d / (wide * 1.7)) ** 1.15, 0, 1) + 0.055 * np.cos(d * 26) * (d < wide * 1.5))
    alpha = (r < np.maximum(lobe, 0.34)) | ((np.abs(x) < 0.022) & (y < 0) & (y > -0.88))
    vein = np.min([np.abs(a - k) * r for k in (0, 0.95, -0.95, 1.95, -1.95)], 0) < 0.018
    color = mix(dark, light, np.clip(0.15 + 0.9 * noise(seed, 1, 12, size=size) - 0.3 * r, 0, 1)) * np.where(vein, 1.25, 1.0)[..., None]
    return np.concatenate([color, alpha[..., None].astype(float)], 2)


def pine_spray():
    """A flat bough: twigs on both sides of a stem, every needle drawn."""
    size = 1024
    rng = np.random.default_rng(31)
    image, alpha = np.ones((size, size, 3)) * (0.035, 0.075, 0.03), np.zeros((size, size))

    def stroke(a, b, width, color):
        a, b = np.asarray(a) * size, np.asarray(b) * size
        lo, hi = np.floor(np.minimum(a, b) - width - 1).astype(int), np.ceil(np.maximum(a, b) + width + 1).astype(int)
        x0, y0, x1, y1 = max(lo[0], 0), max(lo[1], 0), min(hi[0], size), min(hi[1], size)
        if x0 >= x1 or y0 >= y1:
            return
        y, x = np.mgrid[y0:y1, x0:x1]
        d = b - a
        t = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1]) / (d @ d), 0, 1)
        hit = np.hypot(x - a[0] - d[0] * t, y - a[1] - d[1] * t) < width * (1 - 0.6 * t)
        image[y0:y1, x0:x1][hit] = color
        alpha[y0:y1, x0:x1][hit] = 1

    def twig(start, angle, long):
        d, n = np.array([np.sin(angle), -np.cos(angle)]), np.array([np.cos(angle), np.sin(angle)])
        fresh = rng.uniform(0.0, 1.0)
        for t in np.arange(0.02, 1.0, 0.0075 / long):
            for side in (-1, 1):
                p = start + d * long * t
                lean = rng.uniform(0.45, 0.95)
                needle = (n * side * np.sin(lean) + d * np.cos(lean)) * rng.uniform(0.055, 0.085) * (1 - 0.35 * t)
                shade = (0.55 + 0.6 * t) * rng.uniform(0.75, 1.25)
                stroke(p, p + needle, 2.6, np.array((0.13 + 0.08 * fresh, 0.25 + 0.07 * fresh, 0.10)) * shade)
        stroke(start, start + d * long, 3.2, (0.20, 0.13, 0.075))

    stem = lambda t: np.array([0.5 + 0.03 * np.sin(4 * t), 0.985 - 0.86 * t])
    for t in np.linspace(0.04, 0.93, 17):
        for side in (-1, 1):
            twig(stem(t + 0.02 * side), side * rng.uniform(0.75, 1.0), (0.40 * (1 - t) ** 0.7 + 0.06) * rng.uniform(0.85, 1.1))
    twig(stem(0.86), 0.0, 0.10)
    for a, b in zip(np.linspace(0, 0.94, 12), np.linspace(0, 0.94, 12)[1:]):
        stroke(stem(a), stem(b), 5.5 * (1 - 0.6 * a), (0.17, 0.11, 0.07))
    return np.concatenate([image, alpha[..., None]], 2)


def stripes(a, b, count, lean=0.0):
    u, v = coordinates(256)
    return mix(a, b, (np.floor((u + v * lean / count * 2) * count) % 2))


LETTERS = {"$": "00100 01111 10100 01110 00101 11110 00100",      # 5 x 7, drawn for the street signs and the banner
    "A": "01110 10001 10001 11111 10001 10001 10001", "B": "11110 10001 10001 11110 10001 10001 11110",
    "C": "01110 10001 10000 10000 10000 10001 01110", "D": "11110 10001 10001 10001 10001 10001 11110",
    "E": "11111 10000 10000 11110 10000 10000 11111", "G": "01110 10001 10000 10111 10001 10001 01110",
    "H": "10001 10001 10001 11111 10001 10001 10001", "I": "01110 00100 00100 00100 00100 00100 01110",
    "K": "10001 10010 10100 11000 10100 10010 10001", "L": "10000 10000 10000 10000 10000 10000 11111",
    "M": "10001 11011 10101 10101 10001 10001 10001", "N": "10001 11001 10101 10011 10001 10001 10001",
    "O": "01110 10001 10001 10001 10001 10001 01110", "P": "11110 10001 10001 11110 10000 10000 10000",
    "R": "11110 10001 10001 11110 10100 10010 10001", "S": "01111 10000 10000 01110 00001 00001 11110",
    "T": "11111 00100 00100 00100 00100 00100 00100", "W": "10001 10001 10001 10101 10101 11011 10001",
    "X": "10001 10001 01010 00100 01010 10001 10001", "Y": "10001 10001 01010 00100 00100 00100 00100", "F": "11111 10000 10000 11110 10000 10000 10000", "J": "00111 00010 00010 00010 00010 10010 01100",
    "U": "10001 10001 10001 10001 10001 10001 01110", "V": "10001 10001 10001 10001 10001 01010 00100", "!": "00100 00100 00100 00100 00100 00000 00100", "5": "11111 10000 11110 00001 00001 10001 01110",
    "0": "01110 10001 10011 10101 11001 10001 01110", "1": "00100 01100 00100 00100 00100 00100 01110",
    "4": "00010 00110 01010 10010 11111 00010 00010", "7": "11111 00001 00010 00100 01000 01000 01000", " ": "00000 " * 7}


def pen(dots, cell):
    """A round pen drawn through neighbouring dots, cell pixels apart."""
    h, w = dots.shape
    y, x = np.mgrid[0:h * cell, 0:w * cell] / cell + 0.5 / cell - 0.5
    away = np.full(x.shape, 9.0)
    for i, j in np.argwhere(dots > 0):
        near = np.s_[max(i - 1, 0) * cell:(i + 3) * cell, max(j - 2, 0) * cell:(j + 3) * cell]
        for a, b in ((0, 0), (0, 1), (1, 0), (1, 1), (1, -1)):
            if not (i + a < h and 0 <= j + b < w and dots[i + a, j + b]) or a * b and (dots[i, j + b] or dots[i + a, j]):
                continue
            u, v = y[near] - i, x[near] - j
            t = np.clip((u * a + v * b) / max(a * a + b * b, 1), 0, 1)
            away[near] = np.minimum(away[near], np.hypot(u - a * t, v - b * t))
    return np.clip((0.52 - away) * cell + 0.5, 0, 1)


def sign(lines, ink, paper, cell=16, margin=2):
    width = max(len(l) for l in lines) * 6 - 1 + 2 * margin
    bits = np.zeros((len(lines) * 9 - 2 + 2 * margin, width))
    for row, line in enumerate(lines):
        left = (width - len(line) * 6 + 1) // 2
        for i, letter in enumerate(line):
            for y, bitsline in enumerate(LETTERS[letter].split()):
                for x, bit in enumerate(bitsline):
                    bits[margin + row * 9 + y, left + i * 6 + x] = bit == "1"
    return mix(paper, ink, pen(bits, cell))


def grass_blade():
    """A column per plants.SHADES, dark at the foot, paler at the tip."""
    shades = np.array([(0.15, 0.24, 0.045), (0.085, 0.19, 0.040), (0.24, 0.26, 0.08), (0.40, 0.34, 0.17)])
    tip = np.linspace(1.25, 0.55, 64)[:, None, None]
    return np.clip(np.repeat(shades, 32, 0)[None] * tip, 0, 1) ** (1 / 2.2)


def stencil(lines, ink, seed):
    """Sprayed letters, worn, on nothing."""
    bits = sign(lines, (1.0, 1.0, 1.0), (0.0, 0.0, 0.0), cell=8)[..., 0]
    h, w = bits.shape
    worn = noise(seed, 40, 200, size=1024)[:h, :w]
    return np.concatenate([np.ones((h, w, 3)) * ink, ((bits > 0.5) & (worn > 0.36))[..., None].astype(float)], 2)


def write_textures(folder):
    os.makedirs(folder, exist_ok=True)
    scans.copy_textures(folder)
    pairs = {"asphalt": asphalt(), "concrete": concrete(), "sidewalk": sidewalk(), "shingles": shingles(), "grass": grass_ground(),
             "soil": soil(), "gravel": gravel(), "mulch": mulch(), "bark": bark(), "bark_smooth": bark_smooth(), "stucco": stucco(),
             "brick_red": bricks(8, 24, (0.42, 0.17, 0.11), (0.26, 0.10, 0.075), (0.50, 0.47, 0.42)),
             "pavers": bricks(5, 10, (0.45, 0.30, 0.23), (0.33, 0.25, 0.21), (0.20, 0.18, 0.15)),
             "plywood": plywood(), "scuffed_yellow": scuffed(163, (0.90, 0.60, 0.05)), "scuffed_red": scuffed(166, (0.62, 0.06, 0.04)), "tread_plate": tread_plate(), "chipped_orange": chipped(140, (0.62, 0.21, 0.04), (0.22, 0.12, 0.07)),
             "scuffed_orange": scuffed(150, (0.95, 0.42, 0.06)), "scuffed_white": scuffed(153, (0.80, 0.79, 0.76)), "chipped_red": chipped(143, (0.48, 0.07, 0.05), (0.55, 0.43, 0.30)), "chipped_blue": chipped(146, (0.07, 0.20, 0.42), (0.55, 0.43, 0.30)), "wood": wood(20, (0.62, 0.43, 0.25), (0.36, 0.22, 0.11)),
             "wood_grey": wood(22, (0.50, 0.46, 0.40), (0.23, 0.20, 0.17))}
    for name, (color, normal) in pairs.items():
        write_png(os.path.join(folder, name + ".png"), color)
        write_png(os.path.join(folder, name + "_n.png"), normal)
    workers = ThreadPoolExecutor(8)
    for name, image in {
            "curtains": curtains(), "blinds": blinds(), "needles": needles(),
            "leaves_green": leaves(27, (0.30, 0.46, 0.11), (0.13, 0.25, 0.05), 95, 0.17, 0.52),
            "leaves_red": leaves(28, (0.60, 0.13, 0.08), (0.34, 0.06, 0.05), 95, 0.17, 0.62),
            "leaves_yellow": leaves(29, (0.66, 0.63, 0.15), (0.38, 0.44, 0.09), 110, 0.13, 0.45),
            "leaves_small": leaves(30, (0.24, 0.40, 0.12), (0.10, 0.20, 0.06), 190, 0.10, 0.55),
            "pine_spray": pine_spray(), "grass_blade": grass_blade(), "rubber_marks": rubber_marks(), "silt": silt(), "grime": grime(), "oil_film": oil_film(), "moss": moss(), "rut": rut(), "earth": spot(115, 6, 60, 0.36, (0.23, 0.175, 0.125), (0.42, 0.33, 0.24)), "damp": spot(120, 3, 40, 0.30, (0.14, 0.138, 0.135), (0.20, 0.197, 0.19)), "drip": spot(125, 20, 120, 0.42, (0.16, 0.15, 0.14), (0.27, 0.255, 0.235)), "wheel_track": wheel_track(), "road_paint": road_paint(),
            **dict(zip(chalk.DRAWINGS, workers.map(drawing, chalk.DRAWINGS.values(), range(100, 200)))), **dict(zip(chalk.LINES, workers.map(chalk_line, chalk.LINES.values(), range(200, 300, 20)))),
            "leaf_red": maple_leaf(40, (0.72, 0.16, 0.05), (0.36, 0.04, 0.03)), "leaf_orange": maple_leaf(41, (0.88, 0.42, 0.06), (0.55, 0.17, 0.03)),
            "leaf_yellow": maple_leaf(42, (0.92, 0.72, 0.14), (0.62, 0.38, 0.06)), "leaf_brown": maple_leaf(43, (0.46, 0.27, 0.12), (0.22, 0.11, 0.05)),
            "board_chevron": boards((0.90, 0.33, 0.04), (0.04, 0.04, 0.045), chevron),
            "barricade": stripes((0.88, 0.27, 0.03), (0.90, 0.88, 0.84), 8, 1.0), "tape": stripes((0.75, 0.05, 0.04), (0.92, 0.91, 0.88), 2),
            "sign_detour": sign(["DETOUR"], (0.03, 0.03, 0.03), (0.92, 0.40, 0.04)), "sign_closed": sign(["ROAD", "CLOSED"], (0.03, 0.03, 0.03), (0.93, 0.92, 0.88)),
            "stripes_red": stripes((0.70, 0.08, 0.06), (0.90, 0.88, 0.82), 8), "stripes_blue": stripes((0.08, 0.28, 0.55), (0.90, 0.88, 0.82), 8),
            "sign_street": sign(["CRICKET HOLLOW LN"], (0.9, 0.9, 0.9), (0.02, 0.22, 0.10)),
            "sign_stop": sign(["STOP"], (0.92, 0.92, 0.92), (0.62, 0.03, 0.03)),
            "sign_lemonade": sign(["LEMONADE", "50 C"], (0.10, 0.25, 0.60), (0.95, 0.85, 0.25)),
            "sign_bin": sign(["1407"], (0.10, 0.10, 0.11), (0.80, 0.80, 0.77)), "sign_box": sign(["FRAGILE", "THIS SIDE UP"], (0.20, 0.06, 0.04), (0.56, 0.40, 0.25)),
            "stencil_pipe": stencil(["HOLLOW PIPE CO", "CL 4   1747"], (0.10, 0.11, 0.13), 160), "sign_lost": sign(["LOST", "CAT", " ", "CALL 4107"], (0.10, 0.09, 0.09), (0.86, 0.84, 0.76), margin=4), "sign_volts": sign(["DANGER", "HIGH", "VOLTAGE"], (0.05, 0.05, 0.05), (0.92, 0.70, 0.05), margin=3),
            "sign_number": sign(["1740"], (0.90, 0.74, 0.30), (0.03, 0.03, 0.03)), "sign_tag": sign(["47", "105"], (0.12, 0.12, 0.12), (0.62, 0.63, 0.62)), "sign_park": sign(["CRICKET HOLLOW", "PARK"], (0.90, 0.86, 0.70), (0.06, 0.17, 0.09), margin=4), "sign_short_cut": sign(["SHORT CUT"], (0.70, 0.07, 0.05), (0.80, 0.68, 0.48)),
            "sign_sale": sign(["YARD SALE"], (0.05, 0.14, 0.45), (0.90, 0.86, 0.72)), "sign_price": sign(["ALL 1 $"], (0.10, 0.10, 0.10), (0.92, 0.84, 0.30)), "sign_rex": sign(["REX"], (0.93, 0.92, 0.88), (0.42, 0.07, 0.05)),
            "sign_plate": sign(["HLW 505"], (0.04, 0.09, 0.30), (0.90, 0.89, 0.84), margin=5),
            "sign_race": sign(["CRICKET HOLLOW", "RC GRAND PRIX"], (0.80, 0.10, 0.08), (0.93, 0.92, 0.88)),
            "sign_garden": sign(["GARDEN LINE"], (0.93, 0.92, 0.88), (0.16, 0.34, 0.14))}.items():
        write_png(os.path.join(folder, name + ".png"), image)


def foliage(name, through, **more):
    return dict(map=name, rough=0.65, specular=0.3, cutout=True, through=through, **more)


def decal(name, **more):
    """Paper-thin on the ground: drawn, but no ray hits it (gltf.py)."""
    return dict(map=name, cutout=True, decal=True, **more)


def surface(name, tile, rough, color=(1, 1, 1)):
    return dict(map=name, bump=name, tile=tile, rough=rough, color=color)


GROUND_HAZE = 1                             # the HazeLayer (build.py) over the lawns, the gravel and what covers them
HAZY = ("grass", "grass_blade", "blade", "blade_lush", "blade_dry", "straw", "earth", "rut", "soil", "dirt", "mud", "mulch", "gravel", "pebbles", "sand", "sand_wet")


MATERIALS = {
    "asphalt": surface("asphalt", 2.0, 0.9, (1.36, 1.36, 1.36)), "concrete": surface("concrete", 2.5, 0.85), "sidewalk": surface("sidewalk", 1.5, 0.85),
    "grass": surface("grass", 2.0, 0.95, (1.25, 1.2, 1.0)), "soil": surface("soil", 1.2, 1.0), "gravel": surface("gravel", 0.55, 0.95),
    "brick": surface("brick_red", 1.8, 0.88), "pavers": surface("pavers", 1.1, 0.85), "bark": surface("bark", 0.9, 0.95), "bark_smooth": surface("bark_smooth", 0.9, 0.9), "moss": dict(map="moss", rough=1.0, specular=0.2, cutout=True), "earth": decal("earth", rough=1.0, specular=0.2),
    "rut": decal("rut", rough=1.0, specular=0.2), "damp": decal("damp", rough=0.35), "crack_dirt": surface("soil", 0.8, 1.0, (1.10, 1.18, 1.22)), "straw": dict(color=(0.40, 0.34, 0.17), rough=0.85, two_sided=True),
    "pebbles": dict(map="gravel", tile=4.0, rough=0.9, color=(1.75, 1.78, 1.82)), "stone_pale": surface("concrete", 0.6, 0.8, (1.0, 0.95, 0.86)), "brick_edge": surface("stucco", 0.5, 0.9, (0.40, 0.17, 0.115)), "brick_edge_dark": surface("stucco", 0.5, 0.9, (0.27, 0.13, 0.10)),
    "sand": surface("stucco", 0.35, 0.95, (0.86, 0.66, 0.40)), "sand_wet": surface("stucco", 0.35, 0.9, (0.70, 0.50, 0.29)),
    "terracotta": dict(color=(0.52, 0.24, 0.13), rough=0.8),
    "stone": surface("concrete", 0.8, 0.8, (0.75, 0.72, 0.68)), "stone_warm": surface("concrete", 0.7, 0.85, (0.78, 0.66, 0.52)), "stone_dark": surface("concrete", 0.9, 0.85, (0.50, 0.49, 0.47)),
    "mulch": surface("mulch", 0.9, 1.0), "hay": dict(color=(0.36, 0.26, 0.10), rough=1.0), "hay_stalk": dict(color=(0.66, 0.52, 0.24), rough=0.8), "twine": dict(color=(0.62, 0.22, 0.10), rough=0.7),
    "sofa_green": surface("stucco", 0.22, 0.95, (0.16, 0.24, 0.13)), "sofa_mustard": surface("stucco", 0.22, 0.95, (0.60, 0.36, 0.07)), "sofa_red": surface("stucco", 0.22, 0.9, (0.40, 0.05, 0.04)),
    "rug_red": surface("stucco", 0.15, 1.0, (0.34, 0.05, 0.05)), "mattress": surface("stucco", 0.3, 0.95, (0.78, 0.76, 0.70)),
    "pool_skin": dict(color=(0.035, 0.09, 0.36), rough=0.32), "pool_ring": dict(color=(0.05, 0.16, 0.55), rough=0.25),
    "wood": surface("wood", 1.4, 0.65), "wood_grey": surface("wood_grey", 1.6, 0.85), "wood_dark": surface("wood", 1.4, 0.7, (0.5, 0.42, 0.38)),
    "cardboard": surface("stucco", 1.0, 0.9, (0.55, 0.38, 0.22)), "cardboard_inside": surface("stucco", 1.0, 0.95, (0.44, 0.31, 0.19)), "tape_brown": dict(color=(0.36, 0.20, 0.08), rough=0.25),
    "barrel_orange": surface("scuffed_orange", 1.0, 0.5), "barrel_white": surface("scuffed_white", 1.0, 0.4), "sign_bin": dict(map="sign_bin", rough=0.5), "sign_box": dict(map="sign_box", rough=0.9),
    "curtains": dict(map="curtains", rough=0.04), "blinds": dict(map="blinds", rough=0.04),
    "leaves_green": foliage("leaves_green", (0.42, 0.62, 0.08)), "leaves_red": foliage("leaves_red", (0.85, 0.16, 0.05)),
    "leaves_yellow": foliage("leaves_yellow", (0.80, 0.70, 0.10)), "leaves_small": foliage("leaves_small", (0.35, 0.55, 0.10)),
    "needles": dict(map="needles", rough=0.7, specular=0.3, cutout=True), "pine_spray": dict(map="pine_spray", rough=0.6, specular=0.35, cutout=True),
    "leaf_red": foliage("leaf_red", (0.85, 0.16, 0.05)), "leaf_orange": foliage("leaf_orange", (0.9, 0.45, 0.05)), "leaf_yellow": foliage("leaf_yellow", (0.9, 0.7, 0.1)), "leaf_brown": foliage("leaf_brown", (0.4, 0.2, 0.06)),
    "plywood": surface("plywood", 1.5, 0.75), "ply_light": surface("wood", 1.4, 0.8, (1.0, 1.0, 0.95)), "ply_dark": surface("wood", 1.4, 0.85, (0.55, 0.46, 0.38)), "screw": dict(color=(0.30, 0.29, 0.27), metal=1.0, rough=0.5),
    "tread_plate": dict(surface("tread_plate", 0.8, 0.45), metal=1.0), "steel_worn": dict(surface("concrete", 0.9, 0.42, (0.80, 0.80, 0.80)), metal=1.0),
    "paint_chipped_orange": surface("chipped_orange", 1.0, 0.55), "paint_chipped_red": surface("chipped_red", 1.0, 0.6), "paint_chipped_blue": surface("chipped_blue", 1.0, 0.6),
    "enamel_green": surface("scuffed_white", 0.7, 0.4, (0.09, 0.40, 0.17)), "paint_worn": surface("scuffed_white", 0.8, 0.65, (1.0, 0.99, 0.95)), "canvas_dark": surface("stucco", 0.16, 0.95, (0.10, 0.11, 0.125)),
    "mat_blue": surface("stucco", 0.4, 0.8, (0.05, 0.17, 0.40)), "tape_grey": dict(color=(0.30, 0.31, 0.32), rough=0.45),
    "silt": decal("silt", rough=1.0), "oil_film": decal("oil_film", rough=0.95, specular=0.1), "wheel_track": decal("wheel_track", rough=0.75),
    "feather": dict(color=(0.022, 0.021, 0.026), rough=0.45), "feather_brown": dict(color=(0.16, 0.11, 0.075), rough=0.7), "robin": dict(color=(0.50, 0.16, 0.05), rough=0.75), "fur": dict(color=(0.23, 0.13, 0.07), rough=0.9), "fur_pale": dict(color=(0.55, 0.47, 0.38), rough=0.9),
    "oil": dict(color=(0.018, 0.016, 0.015), rough=0.28),
    "water_puddle": dict(color=(0.022, 0.022, 0.024), rough=0.02),
    "mark_blue": decal("road_paint", rough=0.8, color=(0.05, 0.25, 0.75)), "mark_orange": decal("road_paint", rough=0.8, color=(0.95, 0.28, 0.03)),
    "acorn": dict(color=(0.30, 0.17, 0.06), rough=0.35), "mushroom": dict(color=(0.50, 0.33, 0.20), rough=0.6), "clover_flower": dict(color=(0.75, 0.50, 0.62), rough=0.8),
    "seed_head": dict(color=(0.75, 0.75, 0.72), rough=0.95), "hose": dict(color=(0.04, 0.20, 0.07), rough=0.4), "brass": dict(color=(0.70, 0.52, 0.22), metal=1.0, rough=0.35),
    "blade_lush": dict(color=(0.085, 0.19, 0.040), rough=0.7, specular=0.3, two_sided=True, through=(0.28, 0.55, 0.08)),
    "road_yellow": decal("road_paint", rough=0.8, color=(0.88, 0.47, 0.04)),
    "kerb_red": surface("concrete", 2.5, 0.6, (0.95, 0.13, 0.09)), "kerb_white": surface("concrete", 2.5, 0.6, (1.35, 1.35, 1.32)),
    "rubber_marks": decal("rubber_marks", rough=0.6), "tar": dict(color=(0.034, 0.034, 0.037), rough=0.7, specular=0.4), "asphalt_new": surface("asphalt", 2.0, 0.85, (0.58, 0.58, 0.61)), "asphalt_old": surface("asphalt", 2.0, 0.92, (1.66, 1.63, 1.57)), "asphalt_dark": surface("asphalt", 2.0, 0.88, (1.02, 1.02, 1.04)),
    "drip": decal("drip", rough=0.7), "grit": surface("stucco", 0.18, 1.0, (0.47, 0.40, 0.31)), "crack": surface("soil", 0.5, 1.0, (0.42, 0.44, 0.48)), "pothole": surface("gravel", 0.7, 1.0, (0.62, 0.62, 0.64)), "concrete_old": surface("concrete", 2.5, 0.9, (0.80, 0.78, 0.74)),
    "sidewalk_old": surface("sidewalk", 1.5, 0.9, (0.82, 0.80, 0.76)), "sidewalk_pale": surface("sidewalk", 1.5, 0.85, (1.10, 1.09, 1.07)),
    "board_chevron": dict(map="board_chevron", rough=0.6), "barricade": dict(map="barricade", rough=0.45), "tape": dict(map="tape", rough=0.5, two_sided=True),
    "sign_detour": dict(map="sign_detour", rough=0.5), "sign_closed": dict(map="sign_closed", rough=0.5),
    "curtain_lit": dict(color=(0.27, 0.24, 0.17), rough=0.04, glow=2.2, glow_color=(0.99, 0.41, 0.063)), "curtain_lit_fold": dict(color=(0.10, 0.09, 0.07), rough=0.04, glow=2.2, glow_color=(0.54, 0.18, 0.030)),
    "blind_lit": dict(color=(0.46, 0.43, 0.35), rough=0.04, glow=2.2, glow_color=(1.0, 0.70, 0.115)), "blind_lit_gap": dict(color=(0.15, 0.14, 0.12), rough=0.04, glow=2.2, glow_color=(0.74, 0.29, 0.049)),
    "room_lit": dict(color=(0.007, 0.006, 0.005), rough=0.04, glow=2.2, glow_color=(0.175, 0.058, 0.011)), "room_lit_low": dict(color=(0.003, 0.003, 0.002), rough=0.04, glow=2.2, glow_color=(0.031, 0.012, 0.003)),
    "bulb": dict(color=(0.9, 0.8, 0.6), rough=0.3, glow=4.0, glow_color=(1.0, 0.52, 0.16)),
    "dirt": surface("soil", 1.6, 0.95, (1.75, 1.80, 1.80)),
    "enamel_yellow": surface("scuffed_yellow", 0.7, 0.4), "enamel_red": surface("scuffed_red", 0.7, 0.4), "cabinet": dict(color=(0.045, 0.125, 0.075), rough=0.42), "sandbag": surface("stucco", 0.22, 0.95, (0.56, 0.46, 0.32)), "skin": dict(color=(0.72, 0.44, 0.30), rough=0.55),
    "sign_lost": dict(map="sign_lost", rough=0.9), "sign_volts": dict(map="sign_volts", rough=0.4), "sign_number": dict(map="sign_number", rough=0.4), "sign_tag": dict(map="sign_tag", rough=0.4, metal=1.0),
    **{name: dict(map=name, rough=0.6) for name in ("sign_park", "sign_short_cut", "sign_sale", "sign_price")},
    "mud": surface("soil", 0.9, 0.45, (0.80, 0.86, 0.90)), "lily": dict(color=(0.065, 0.17, 0.045), rough=0.35, two_sided=True), "pond_water": dict(color=(0.018, 0.026, 0.018), rough=0.03), "duck_grey": dict(color=(0.42, 0.40, 0.37), rough=0.75), "duck_green": dict(color=(0.01, 0.13, 0.06), rough=0.25),
    "cypress": foliage("pine_spray", (0.30, 0.46, 0.12)),
    "linen": dict(color=(0.80, 0.78, 0.72), rough=0.95, two_sided=True, through=(0.85, 0.76, 0.62)), "linen_yellow": dict(color=(0.82, 0.66, 0.28), rough=0.95, two_sided=True, through=(0.90, 0.66, 0.22)),
    "bone": dict(color=(0.72, 0.65, 0.50), rough=0.7), "stencil_pipe": dict(map="stencil_pipe", rough=0.9, cutout=True), "sign_rex": dict(map="sign_rex", rough=0.6),
    "lamp_amber": dict(color=(0.75, 0.24, 0.01), rough=0.12), "grime": dict(map="grime", rough=1.0, specular=0.1, cutout=True),
    "grass_blade": dict(map="grass_blade", rough=0.7, specular=0.3, two_sided=True, through=(0.40, 0.60, 0.08)),
    "blade": dict(color=(0.15, 0.24, 0.045), rough=0.7, specular=0.3, two_sided=True, through=(0.40, 0.60, 0.08)), "blade_dry": dict(color=(0.24, 0.26, 0.08), rough=0.8, specular=0.3, two_sided=True, through=(0.6, 0.6, 0.2)),
    "stem": dict(color=(0.10, 0.20, 0.05), rough=0.6, two_sided=True),
    "fabric_red": dict(map="stripes_red", rough=0.9, two_sided=True), "fabric_blue": dict(map="stripes_blue", rough=0.9, two_sided=True),
    "sign_street": dict(map="sign_street", rough=0.4), "sign_stop": dict(map="sign_stop", rough=0.4),
    "sign_lemonade": dict(map="sign_lemonade", rough=0.7), "sign_race": dict(map="sign_race", rough=0.9), "sign_plate": dict(map="sign_plate", rough=0.35), "sign_garden": dict(map="sign_garden", rough=0.7),
    "water": dict(color=(0.02, 0.055, 0.05), rough=0.03), "pool_water": dict(color=(0.16, 0.50, 0.60), rough=0.03),
    "glass": dict(color=(0.02, 0.025, 0.03), rough=0.03), "rubber": dict(color=(0.025, 0.025, 0.027), rough=0.75),
    "chrome": dict(color=(0.75, 0.75, 0.76), metal=1.0, rough=0.18), "steel": dict(color=(0.52, 0.53, 0.54), metal=1.0, rough=0.42),
    "iron": dict(color=(0.05, 0.05, 0.055), metal=0.6, rough=0.5), "copper": dict(color=(0.65, 0.34, 0.20), metal=1.0, rough=0.4),
    "lamp": dict(color=(0.90, 0.88, 0.80), rough=0.25, glow=2.6, glow_color=(1.0, 0.56, 0.20)), "lamp_red": dict(color=(0.45, 0.01, 0.01), rough=0.12),
}
for shingle, tint in {"grey": (0.62, 0.64, 0.68), "brown": (0.72, 0.52, 0.38), "slate": (0.36, 0.38, 0.43), "tan": (0.95, 0.80, 0.62)}.items():
    MATERIALS["roof_" + shingle] = surface("shingles", 2.0, 0.92, tint)
for name in HAZY:
    MATERIALS[name]["haze"] = GROUND_HAZE
for name in [*chalk.DRAWINGS, *chalk.LINES]:
    MATERIALS[name] = decal(name, rough=0.95)
for paint, color in {
        "white": (0.82, 0.81, 0.78), "cream": (0.78, 0.70, 0.52), "sage": (0.42, 0.50, 0.38), "sky": (0.42, 0.55, 0.65), "butter": (0.82, 0.66, 0.30),
        "grey": (0.45, 0.47, 0.48), "clay": (0.60, 0.33, 0.23), "navy": (0.06, 0.10, 0.19), "tan": (0.60, 0.50, 0.38), "charcoal": (0.09, 0.095, 0.10),
        "forest": (0.05, 0.14, 0.08), "teal": (0.06, 0.32, 0.33)}.items():
    MATERIALS["paint_" + paint] = surface("stucco", 0.8, 0.6, color)
for plastic, color in {
        "red": (0.65, 0.04, 0.03), "orange": (0.85, 0.24, 0.03), "yellow": (0.85, 0.60, 0.05), "green": (0.07, 0.35, 0.10), "blue": (0.04, 0.17, 0.52),
        "white": (0.82, 0.82, 0.80), "black": (0.03, 0.03, 0.03), "pink": (0.80, 0.30, 0.42), "violet": (0.30, 0.14, 0.48), "grey": (0.30, 0.31, 0.32)}.items():
    MATERIALS["plastic_" + plastic] = dict(color=color, rough=0.38)
for balloon, color in {"red": (0.75, 0.03, 0.03), "yellow": (0.90, 0.62, 0.04), "blue": (0.03, 0.22, 0.70), "green": (0.10, 0.50, 0.12), "pink": (0.90, 0.22, 0.42), "orange": (0.92, 0.28, 0.03)}.items():
    MATERIALS["balloon_" + balloon] = dict(color=color, rough=0.25, coat=0.04, through=color)
for cloth, color in {"red": (0.66, 0.05, 0.04), "yellow": (0.86, 0.58, 0.05), "blue": (0.04, 0.17, 0.58), "orange": (0.88, 0.27, 0.03)}.items():
    MATERIALS["cloth_" + cloth] = dict(color=color, rough=0.9, two_sided=True, through=color)
for body, color in {"red": (0.42, 0.02, 0.02), "blue": (0.03, 0.10, 0.26), "silver": (0.50, 0.51, 0.52), "green": (0.05, 0.17, 0.11), "cream": (0.75, 0.68, 0.52)}.items():
    MATERIALS["car_" + body] = dict(color=color, metal=0.35, rough=0.38, coat=0.05)
MATERIALS.update({
    "car_glass": dict(color=(0.80, 0.86, 0.83), rough=0.02, transmission=1.0), "lamp_glass": dict(color=(0.95, 0.95, 0.93), rough=0.05, transmission=1.0),
    "car_wood": dict(map="wood", tile=1.1, color=(0.50, 0.33, 0.24), rough=0.5, coat=0.12), "wood_trim": dict(map="wood", tile=0.9, color=(1.0, 0.92, 0.80), rough=0.5, coat=0.12),
    "wheel_paint": dict(color=(0.80, 0.78, 0.72), rough=0.35), "whitewall": dict(color=(0.78, 0.77, 0.73), rough=0.7),
    "mirror": dict(color=(0.85, 0.85, 0.86), metal=1.0, rough=0.02), "grille": dict(color=(0.012, 0.012, 0.013), rough=0.6),
    "underbody": dict(color=(0.018, 0.017, 0.016), rough=0.9), "headliner": dict(color=(0.48, 0.45, 0.39), rough=0.9), "carpet": dict(color=(0.06, 0.055, 0.05), rough=1.0),
    "dash": dict(color=(0.05, 0.045, 0.04), rough=0.55), "seat_tan": dict(color=(0.42, 0.27, 0.15), rough=0.5), "seat_blue": dict(color=(0.08, 0.15, 0.26), rough=0.5),
    "trim": dict(color=(0.42, 0.42, 0.43), metal=1.0, rough=0.35), "suitcase": dict(color=(0.30, 0.13, 0.06), rough=0.45)})
MATERIALS.update(scans.materials())
