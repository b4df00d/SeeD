# The plan of the lap as a picture: metres along the street, slopes, jumps.   python map.py out.png
import sys
import numpy as np
from layout import COURSE, CURB, GATES, LANES, ROAD, SALE, START, STREET_JUMPS, GARDEN_JUMPS, WALK, WORKS, course_checkpoints, garden, height, hill, line_offset, on_the_lawn, pads, report, street
import yards
from materials import LETTERS, write_png

SCALE, COARSE = 9, 3                        # pixels per metre, pixels per sample of the ground
X0, X1, Z0, Z1 = -72, 78, -72, 66
DIGITS = {**LETTERS, "1": "00100 01100 00100 00100 00100 00100 01110", "2": "01110 10001 00001 00110 01000 10000 11111", "3": "11110 00001 00001 01110 00001 00001 11110",
          "4": "00010 00110 01010 10010 11111 00010 00010", "6": "01110 10000 10000 11110 10001 10001 01110", "7": "11111 00001 00010 00100 01000 01000 01000",
          "8": "01110 10001 10001 01110 10001 10001 01110", "9": "01110 10001 10001 01111 00001 00001 01110"}


def draw(path):
    step = COARSE / SCALE
    x, z = np.meshgrid(np.arange(X0, X1, step), np.arange(Z0, Z1, step))
    d = street.nearest(x, z)[0]
    dz, dx = np.gradient(height(x, z, d), step)
    image = np.array([0.35, 0.5, 0.25]) * (0.75 + 2.0 * (dx - dz))[..., None] * np.where((hill(x, z) * 2) % 1 < 0.05, 0.8, 1)[..., None]
    for limit, color in ((WALK, 0.75), (CURB, 0.6), (ROAD, 0.25)):
        image[d < limit] = color
    for way, half in LANES:
        off, along = way.nearest(x, z)
        way_there = (off < half(along)) & (d > ROAD)
        grass = way_there & on_the_lawn(along) & (way is garden)
        image[way_there & ~grass] = (0.6, 0.45, 0.3)
        image[grass] = 0.6 * image[grass] + 0.4 * np.array([0.75, 0.9, 0.45])
    for px, pz, yaw, x0, x1, z0, z1, _ in pads:
        u, v = (x - px) * np.cos(yaw) - (z - pz) * np.sin(yaw), (x - px) * np.sin(yaw) + (z - pz) * np.cos(yaw)
        image[(u > x0) & (u < x1) & (v > z0) & (v < z1)] *= (1.0, 0.8, 0.8)

    image = np.kron(image, np.ones((COARSE, COARSE, 1)))

    def dot(p, radius, color):
        i, j, r = int((p[0] - X0) * SCALE), int((p[1] - Z0) * SCALE), max(1, int(radius * SCALE))
        v, u = np.mgrid[-r:r + 1, -r:r + 1]
        inside = np.hypot(u, v) <= r
        image[j + v[inside], i + u[inside]] = color

    def label(p, text):
        for k, letter in enumerate(text):
            for r, bits in enumerate(DIGITS[letter].split()):
                for c, bit in enumerate(bits):
                    if bit == "1":
                        j, i = int((p[1] - Z0) * SCALE) + 2 * r, int((p[0] - X0) * SCALE) + 2 * (c + 6 * k)
                        image[j:j + 2, i:i + 2] = 1
    for p in COURSE[:, :2]:
        dot(p, 0.15, (1, 0.8, 0.1))
    for s in range(0, int(street.length), 10):
        dot(street.at(s)[0], 0.3, (1, 1, 1))
        label(street.at(s, -WALK - 2)[0], str(s))
    for s in range(0, int(garden.length), 10):
        label(garden.at(s, 3)[0], str(s))
    for s, *_ in STREET_JUMPS:
        dot(street.at(s, line_offset(s))[0], 0.9, (0.9, 0.2, 0.9))
    for s, *_ in GARDEN_JUMPS:
        dot(garden.at(s)[0], 0.9, (0.9, 0.2, 0.9))
    for s in GATES:
        dot(street.at(s, -np.sign(line_offset(s)) * 1.7)[0], 0.8, (1, 0.5, 0))
    for s in (*SALE, *WORKS):               # where the road is closed
        for o in (-2, 0, 2):
            dot(street.at(s, o)[0], 0.5, (1, 0.2, 0.1))
    for x, z, _ in yards.TREES:
        dot((x, z), 0.6, (0.1, 0.8, 0.2))
    for _, way, s, _ in course_checkpoints():
        dot(way.at(s)[0], 0.3, (0.2, 0.9, 1))
    dot(street.at(START)[0], 0.9, (1, 0.1, 0.1))
    write_png(path, image)


if __name__ == "__main__":
    yards.plan()
    report()
    draw(sys.argv[1])
