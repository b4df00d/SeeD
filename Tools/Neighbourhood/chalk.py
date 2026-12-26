# What the children drew on the road: shapes in the unit square, seen upright, V down. materials.py colours them in.
import math
import numpy as np

WHITE, PINK, BLUE, YELLOW, GREEN, ORANGE, VIOLET = ((0.93, 0.92, 0.88), (0.95, 0.36, 0.58), (0.26, 0.58, 0.95), (0.98, 0.82, 0.16), (0.36, 0.80, 0.36), (0.98, 0.46, 0.12), (0.62, 0.42, 0.92))


def strokes(width, *lines):
    """Lines drawn with a stick of chalk."""
    def shape(u, v):
        nearest = np.full(u.shape, 9.0)
        for line in lines:
            for (ax, ay), (bx, by) in zip(line, line[1:]):
                dx, dy = bx - ax, by - ay
                t = np.clip(((u - ax) * dx + (v - ay) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
                nearest = np.minimum(nearest, np.hypot(u - ax - t * dx, v - ay - t * dy))
        return nearest < width / 2
    return shape


def area(*corners):
    """What a closed line goes round."""
    def shape(u, v):
        inside = np.zeros(u.shape, bool)
        for (ax, ay), (bx, by) in zip(corners, corners[1:] + corners[:1]):
            if ay != by:
                inside ^= ((ay > v) != (by > v)) & (u < ax + (v - ay) * (bx - ax) / (by - ay))
        return inside
    return shape


def disc(x, y, radius):
    return lambda u, v: np.hypot(u - x, v - y) < radius


def arc(x, y, radius, start, end, n=14):
    """Degrees, clockwise from the right."""
    return [(x + radius * math.cos(math.radians(a)), y + radius * math.sin(math.radians(a))) for a in np.linspace(start, end, n)]


LETTERS = {
    "S": [[(0.86, 0.20), (0.55, 0.05), (0.18, 0.18), (0.24, 0.42), (0.72, 0.56), (0.84, 0.80), (0.50, 0.96), (0.12, 0.84)]], "L": [[(0.22, 0.04), (0.18, 0.95), (0.86, 0.90)]],
    "O": [[(0.5 + 0.38 * x, 0.5 + 0.44 * y) for x, y in arc(0, 0, 1, -80, 290)]], "W": [[(0.03, 0.05), (0.27, 0.95), (0.50, 0.38), (0.74, 0.95), (0.97, 0.05)]],
    "J": [[(0.30, 0.06), (0.95, 0.08)], [(0.66, 0.06), (0.68, 0.72), (0.46, 0.95), (0.14, 0.78)]], "U": [[(0.12, 0.05), (0.14, 0.72), (0.42, 0.95), (0.76, 0.84), (0.86, 0.05)]],
    "M": [[(0.04, 0.95), (0.16, 0.06), (0.50, 0.62), (0.84, 0.06), (0.96, 0.95)]], "P": [[(0.22, 0.95), (0.20, 0.06), (0.70, 0.08), (0.86, 0.29), (0.66, 0.52), (0.22, 0.54)]],}


def word(letters, colors, seed):
    """Every letter its own size, lean and colour."""
    rng, cell, layers = np.random.default_rng(seed), 0.94 / len(letters), []
    for k, letter in enumerate(letters):
        high, lean, drop = rng.uniform(0.74, 0.92), rng.uniform(-0.05, 0.05), rng.uniform(0.04, 0.08)
        place = lambda x, y: (0.03 + cell * (k + 0.14 + 0.72 * x) + lean * (0.5 - y), drop + high * y)
        color = colors[k % len(colors)]
        layers.append((strokes(0.036, *[[place(*p) for p in line] for line in LETTERS[letter]]), color, color))
    return layers


ARROW = area((0.50, 0.06), (0.88, 0.46), (0.63, 0.45), (0.61, 0.94), (0.39, 0.92), (0.38, 0.45), (0.12, 0.47))
CHEVRON = area((0.50, 0.10), (0.94, 0.58), (0.92, 0.90), (0.50, 0.44), (0.08, 0.90), (0.06, 0.58))


def checker(odd):
    return lambda u, v: ((np.floor(u * 8) + np.floor(v * 4)) % 2 == odd) & (np.abs(v - 0.5) < 0.47)


def hopscotch():
    layers, y = [], 0.03
    for k, boxes in enumerate((1, 1, 2, 1, 2, 1)):
        for side in ((0,) if boxes == 1 else (-1, 1)):
            x = 0.5 + side * 0.20
            layers.append((strokes(0.016, [(x - 0.19, y), (x + 0.19, y + 0.005), (x + 0.18, y + 0.145), (x - 0.19, y + 0.14), (x - 0.19, y)]), (PINK, YELLOW, BLUE, GREEN)[k % 4], None))
        y += 0.155
    return layers


def sun():
    rays = [[(0.5 + r * math.cos(a), 0.5 + r * math.sin(a)) for r in (0.28, 0.44)] for a in np.linspace(0, 2 * math.pi, 12)[:-1]]
    face = strokes(0.022, arc(0.5, 0.5, 0.12, 25, 155), [(0.42, 0.42), (0.42, 0.46)], [(0.58, 0.41), (0.58, 0.46)])
    return [(disc(0.5, 0.5, 0.22), ORANGE, YELLOW), (strokes(0.03, *rays), ORANGE, ORANGE), (face, PINK, PINK)]


def flower():
    petals = [(disc(0.5 + 0.17 * math.cos(a), 0.30 + 0.17 * math.sin(a), 0.10), PINK, (WHITE, PINK)[k % 2]) for k, a in enumerate(np.linspace(0, 2 * math.pi, 7)[:-1])]
    stem = strokes(0.03, [(0.5, 0.48), (0.47, 0.70), (0.51, 0.95)], [(0.48, 0.78), (0.32, 0.66)], [(0.49, 0.84), (0.68, 0.70)])
    return [(stem, GREEN, GREEN)] + petals + [(disc(0.5, 0.30, 0.09), ORANGE, YELLOW)]


def racing_car():
    body = area((0.06, 0.66), (0.08, 0.50), (0.30, 0.46), (0.40, 0.30), (0.64, 0.30), (0.72, 0.46), (0.94, 0.52), (0.94, 0.66))
    smoke = strokes(0.022, arc(0.03 + 0.05, 0.36, 0.05, 0, 330), arc(0.15, 0.24, 0.07, 0, 330))
    return [(body, WHITE, PINK), (area((0.44, 0.35), (0.60, 0.35), (0.65, 0.46), (0.38, 0.46)), WHITE, BLUE), (disc(0.27, 0.68, 0.10), WHITE, VIOLET), (disc(0.73, 0.68, 0.10), WHITE, VIOLET), (smoke, WHITE, None)]


def rainbow():
    return [(strokes(0.055, arc(0.5, 0.80, 0.44 - 0.07 * k, 180, 360, 20)), color, color) for k, color in enumerate((PINK, ORANGE, YELLOW, GREEN, BLUE))]


def winner():
    child = strokes(0.028, arc(0.45, 0.20, 0.10, 0, 370), [(0.45, 0.31), (0.46, 0.66)], [(0.46, 0.66), (0.30, 0.94)], [(0.46, 0.66), (0.62, 0.94)], [(0.45, 0.42), (0.22, 0.28)], [(0.45, 0.42), (0.72, 0.24)])
    cup = area((0.68, 0.05), (0.92, 0.05), (0.86, 0.17), (0.82, 0.24), (0.77, 0.24), (0.73, 0.17))
    smile = strokes(0.018, arc(0.45, 0.20, 0.05, 20, 160), [(0.41, 0.16), (0.41, 0.18)], [(0.49, 0.16), (0.49, 0.18)])
    return [(child, BLUE, BLUE), (smile, PINK, None), (cup, ORANGE, YELLOW)]


# name: [(shape, colour of the outline, colour of the scribble)], the first at the bottom
DRAWINGS = {
    "chalk_arrow_0": [(ARROW, WHITE, PINK)], "chalk_arrow_1": [(ARROW, WHITE, BLUE)], "chalk_arrow_2": [(ARROW, ORANGE, YELLOW)], "chalk_arrow_3": [(ARROW, WHITE, GREEN)],
    "chalk_chevron": [(CHEVRON, WHITE, ORANGE)],
    "chalk_slow": word("SLOW", (WHITE, PINK, WHITE, BLUE), 3), "chalk_jump": word("JUMP", (YELLOW, PINK, YELLOW, GREEN), 5),
    "chalk_checker": [(checker(1), WHITE, WHITE), (checker(0), PINK, None)],
    "chalk_hopscotch": hopscotch(), "chalk_sun": sun(), "chalk_flower": flower(), "chalk_car": racing_car(), "chalk_rainbow": rainbow(), "chalk_winner": winner()}
LINES = {"chalk_line_white": WHITE, "chalk_line_pink": PINK, "chalk_line_blue": BLUE, "chalk_line_yellow": YELLOW}
