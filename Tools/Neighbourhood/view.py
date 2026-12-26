# Writes the VIEWS to capture in capture.seedproj, for run.ps1.
#
#   python view.py [view ...]           all of them without a name
import os, re, sys
from layout import detour, garden, street, surface, trail

HERE = os.path.dirname(os.path.abspath(__file__))
WARMUP = 90                                 # frames before each capture

# name: (camera, target, vertical field of view). A place is (path, metres along it, offset, height above the ground) or (x, z, height).
VIEWS = {
    "short_cut": ((street, 141, 0.2, 0.4), (trail, 5, 0, 0.3), 65), "bridge": ((trail, 10, 0.1, 0.3), (trail, 17, 0, 0.3), 65), "pond": ((36.5, -5.5, 0.5), (30, -0.5, 0.1), 65), "park": ((14, 8.5, 3.4), (27, -1.5, 0), 65), "yard_sale": ((street, 136, -4.4, 0.5), (street, 133.5, -11, 0.5), 65),
    "overview": ((86, 74, 52), (-4, -2, 0), 42), "grid": ((street, 40.5, -1.4, 0.9), (street, 54, 0.6, 0.7), 55), "car": ((street, 88, 0.2, 0.28), (street, 108, 0.6, 0.5), 62),
    "slalom": ((street, 56, 0.4, 0.7), (street, 70, 0, 0.2), 58), "bend": ((street, 104, -1.5, 1.2), (street, 124, 0, 0.4), 58), "climb": ((street, 138, 0.5, 0.6), (street, 156, -0.4, 0.8), 58),
    "hairpin": ((street, 172, 1.0, 1.6), (street, 190, 0, 0.3), 60), "pallets": ((street, 212, 0.4, 0.9), (street, 224, 1.0, 0.4), 55), "top": ((street, 252, -1.0, 1.3), (street, 276, 0, 0.2), 58),
    "works": ((street, 277, 1.2, 1.5), (street, 294, -4.0, 0.4), 60), "pool": ((detour, 9.5, 0.3, 0.7), (detour, 24, 0, 0.3), 58), "pool_side": ((street, 299, -4.4, 1.0), (street, 303, -9.4, 0.4), 60),
    "back": ((street, 322, 0.5, 0.5), (street, 342, 0, 0.6), 58), "to_garden": ((street, 372, 0.8, 0.9), (garden, 6, 0, 0.6), 60), "garden": ((garden, 7, 0, 0.6), (garden, 21, 0.3, 0.3), 62),
    "garden_mid": ((garden, 26, 0.5, 0.9), (garden, 40, 0, 0.3), 62), "garden_out": ((garden, 47, 0.3, 0.7), (garden, 64, 0, 0.7), 60), "patio": ((-29.5, -12.0, 1.4), (-20, -19.5, 0.9), 58),
    "house": ((street, 334, -3.8, 1.7), (-20, -29, 2.0), 58), "pines": ((street, 196, 2.5, 1.7), (street, 190, 15, 3.0), 62), "leaves": ((street, 12, 0, 0.25), (street, 20, 0.5, 0.15), 60)}

# the whole lap as a car sees it, every 16 m; only when asked for by name
LAP = {**{"lap_%03d" % s: ((street, s, 0, 0.75), (street, s + 12, 0, 0.35), 64) for s in range(0, 368, 16)}, **{"lawn_%02d" % s: ((garden, s, 0, 0.75), (garden, s + 10, 0, 0.3), 64) for s in range(2, 58, 9)}}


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
