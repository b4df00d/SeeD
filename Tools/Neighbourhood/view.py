# Writes the VIEWS to capture in capture.seedproj, for run.ps1.
#
#   python view.py [view ...]           all of them without a name
import os, re, sys
from layout import FORK, JOIN, KICKER, LEAVES, SANDBOX, SALE, STAIRS, TRAMPOLINE, WALL, WAY_OUT, detour, garden, street, surface, trail, walkway, way_home

HERE = os.path.dirname(os.path.abspath(__file__))
WARMUP = 90                                 # frames before each capture

# name: (camera, target, vertical field of view). A place is (path, metres along it, offset, height above the ground) or (x, z, height).
VIEWS = {
    "short_cut": ((street, 141, 0.2, 0.4), (trail, 5, 0, 0.3), 65), "bridge": ((trail, 10, 0.1, 0.3), (trail, 17, 0, 0.3), 65), "pond": ((36.5, -5.5, 0.5), (30, -0.5, 0.1), 65), "park": ((14, 8.5, 3.4), (27, -1.5, 0), 65), "yard_sale": ((street, SALE[0] - 13, 0.8, 0.9), (street, SALE[0] + 2, -1.6, 0.4), 62), "furniture": ((street, SALE[0] - 4.5, 0.2, 0.6), (street, SALE[0] + 2, 0, 0.5), 62),
    "drive_in": ((detour, 3.5, 0.2, 0.5), (detour, 13, 0, 0.3), 65), "drive": ((detour, 13, 0.3, 0.6), (detour, 23, 0, 0.3), 65), "sale": ((street, SALE[0] + 9, -1.0, 2.2), (street, SALE[0] - 1, -6.5, 0.2), 65), "drive_out": ((detour, 27, 0.2, 0.6), (detour, 36, 0, 0.2), 65),
    "overview": ((86, 74, 52), (-4, -2, 0), 42), "grid": ((street, 40.5, -1.4, 0.9), (street, 54, 0.6, 0.7), 55), "car": ((street, 88, 0.2, 0.28), (street, 108, 0.6, 0.5), 62),
    "slalom": ((street, 56, 0.4, 0.7), (street, 70, 0, 0.2), 58), "bend": ((street, 104, -1.5, 1.2), (street, 124, 0, 0.4), 58), "climb": ((street, 138, 0.5, 0.6), (street, 156, -0.4, 0.8), 58),
    "hairpin": ((street, 172, 1.0, 1.6), (street, 190, 0, 0.3), 60), "pallets": ((street, 215, -0.6, 0.8), (street, 227, 0.0, 0.3), 58), "plywood": ((street, 21, 0.9, 0.8), (street, 31, 1.2, 0.2), 58), "top": ((street, 252, -1.0, 1.3), (street, 276, 0, 0.2), 58),
    "works": ((street, LEAVES - 9, 1.2, 1.5), (street, LEAVES + 8, -0.6, 0.4), 60), "trailer": ((street, LEAVES - 3, 0.5, 0.7), (garden, 13, 0, 0.6), 60), "gate": ((garden, 9.5, 0.2, 1.1), (garden, 22, 0, 0.5), 62),
    "pool": ((garden, WALL - 9, 0.3, 0.6), (garden, WALL + 3, 0, -0.2), 60), "pool_side": ((garden, WALL + 3.0, -7.0, 1.0), (garden, WALL + 2.5, 0, 0.0), 60), "pool_below": ((garden, WALL + 15, -2.0, 0.6), (garden, WALL + 2, 0, 0.5), 58),
    "chicane": ((street, 52, 1.0, 0.7), (street, 64, 0.0, 0.3), 60), "bales": ((street, 153, -0.8, 0.8), (street, 165, 0.0, 0.2), 60), "maple": ((garden, WALL + 28, 0.4, 0.8), (garden, WALL + 44, -2.0, 0.4), 62), "paddling": ((garden, SANDBOX + 9, 0.3, 0.8), (garden, SANDBOX + 25, 1.0, 0.3), 62),
    "pool_out": ((garden, WALL + 6, 0.5, 0.8), (garden, WALL + 18, 0, 0.3), 62), "garden_top": ((garden, WALL + 20, 0.4, 0.7), (garden, WALL + 32, 0, 0.3), 62), "bends": ((garden, KICKER - 22, 0.3, 0.7), (garden, KICKER - 9, 0, 0.3), 62),
    "kicker": ((garden, KICKER - 9, 0.4, 0.7), (garden, KICKER + 4, 0, 0.3), 62), "garden": ((garden, SANDBOX - 11, 0, 0.6), (garden, SANDBOX + 3, 0.3, 0.3), 62), "garden_mid": ((garden, SANDBOX + 8, 0.5, 0.9), (garden, SANDBOX + 22, 0, 0.3), 62),
    "garden_out": ((garden, garden.length - 20, 0.3, 0.7), (garden, garden.length - 3, 0, 0.7), 60), "patio": ((-25.5, -23.5, 1.4), (-16, -31.5, 0.9), 58), "rockery": ((48.5, -19.5, 1.6), (45.0, -29, 0.3), 62), "gardens": ((2, -14, 14), (-10, -26, 0), 60),
    # what a driver sees, from behind the car
    "see_pool": ((garden, WALL - 11, 0, 1.25), (garden, WALL - 1, 0, 0.3), 65), "see_pool_near": ((garden, WALL - 7, 0, 1.25), (garden, WALL + 2, 0, 0.0), 65), "see_box": ((garden, SANDBOX - 11, 0, 1.25), (garden, SANDBOX, 0, 0.2), 65), "see_box_near": ((garden, SANDBOX - 7, 0, 1.25), (garden, SANDBOX, 0, 0.1), 65),
    "see_sale": ((detour, 1.0, 0.0, 1.25), (detour, 9.0, 0.0, 0.3), 65), "see_sale_in": ((detour, 6.0, 0.0, 1.25), (detour, 15.0, 0.0, 0.3), 65), "see_sale_out": ((detour, 20.0, 0.0, 1.25), (detour, 29.0, 0.0, 0.3), 65),
    "stairs": ((garden, STAIRS - 5, 0, 1.25), (garden, STAIRS + 3, 0, 0.0), 65), "stairs_below": ((garden, STAIRS + 11, 1.0, 0.9), (garden, STAIRS + 2, 0, 0.2), 60), "see_trampoline": ((garden, TRAMPOLINE - 11, 0, 1.25), (garden, TRAMPOLINE, 0, 0.3), 65), "trampoline": ((garden, TRAMPOLINE - 4, 5.5, 1.3), (garden, TRAMPOLINE, 0, 0.2), 62),
    "under_trampoline": ((garden, TRAMPOLINE - 7.5, 1.9, 0.30), (garden, TRAMPOLINE, 1.8, 0.25), 65), "laundry": ((garden, WAY_OUT - 4, 0, 1.25), (garden, WAY_OUT + 6, 0, 0.6), 65), "banks": ((-14, -21, 5.0), (-3, -31, 0), 65), "walkway": ((street, 214, 0, 1.4), (walkway, 9, 0, 0.1), 65),
    "join": ((garden, JOIN - 7, 0, 1.25), (garden, JOIN + 3, 0, 0), 65), "way_home": ((way_home, 5, 0, 1.4), (way_home, 16, 0, 0), 65), "loop": ((garden, FORK + 6, 0, 1.25), (garden, FORK + 18, 0, 0), 65), "loop_end": ((garden, FORK + 17, 0, 1.25), (garden, FORK + 26, 0, 0), 65), "see_exit": ((garden, SANDBOX + 1, 0, 1.25), (garden, SANDBOX + 11, 0, 0), 65), "last_leg": ((garden, TRAMPOLINE + 4, 0, 1.25), (garden, TRAMPOLINE + 16, 0, 0), 65), "gardens_south": ((-6.5, 3, 6.0), (-24, 4.5, 0), 70), "sand": ((garden, SANDBOX - 4.5, 0.8, 0.7), (garden, SANDBOX - 0.5, 0, 0.1), 60),
    "bricks_street": ((detour, 21.5, -3.6, 1.6), (detour, 22.5, 0.6, 0.0), 65), "bricks": ((detour, 18.5, 3.2, 1.6), (detour, 22.5, 1.4, 0.0), 65), "seesaw": ((-10.5, 6.0, 1.5), (-20, 3.5, 0.4), 65), "park_sign": ((street, 151.5, 0.5, 0.9), (street, 154.5, -7.5, 0.5), 65),
    "works_near": ((street, LEAVES + 22, 0.5, 1.6), (street, LEAVES + 31, 0.6, 0.2), 65), "sale_closed": ((street, 113, -1.0, 1.3), (street, 120, -5.5, 0.4), 60), "park_front": ((street, 156, 3.0, 1.4), (street, 157, -7.5, 0.5), 62),
    "house": ((street, 334, -3.8, 1.7), (-20, -29, 2.0), 58), "pines": ((street, 196, 2.5, 1.7), (street, 190, 15, 3.0), 62), "leaves": ((street, 12, 0, 0.25), (street, 20, 0.5, 0.15), 60)}

# the whole lap as a car sees it, every 16 m; only when asked for by name
LAP = {**{"lap_%03d" % s: ((street, s, 0, 0.75), (street, s + 12, 0, 0.35), 64) for s in range(0, 288, 16)}, **{"lawn_%02d" % s: ((garden, s, 0, 0.75), (garden, s + 10, 0, 0.3), 64) for s in range(2, 166, 10)}}


def place(at):
    if len(at) == 4:
        path, s, offset, up = at
        x, z = path.at(s, offset)[0]
    else:
        x, z, up = at
    return x, float(surface(x, z)) + up, z


def main(names):
    lines = []
    for name in names or VIEWS:
        eye, target, fov = {**VIEWS, **LAP}[name]
        numbers = [v for p in (eye, target) for x, y, z in [place(p)] for v in (x, y, -z)]      # SeeD is left-handed
        lines.append("capture %s Source\\CricketHollow\\CricketHollow.gltf out\\%s.exr 0 %d 0 %s %g\n" % (name, name, WARMUP, " ".join("%.3f" % v for v in numbers), fov))
    path = os.path.join(HERE, "capture.seedproj")
    with open(path) as f:
        text = f.read()
    with open(path, "w") as f:
        f.write(re.sub(r"(?s)\[calibration\]\n.*", "", text) + "[calibration]\n" + "".join(lines))
    print("\n".join(names or VIEWS))


if __name__ == "__main__":
    main(sys.argv[1:])
