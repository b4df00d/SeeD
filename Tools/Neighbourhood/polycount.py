# Where the triangles are: the heaviest meshes for their size, and the spots of the lap with the most around the car.
#
#   python polycount.py [metres]            how far around the car, 25 by default
import json, re, sys
import numpy as np
from layout import garden, street

SCENE = "Source/CricketHollow/CricketHollow.gltf"


def meshes(scene):
    """name, triangles, primitives and size of every mesh."""
    for mesh in scene["meshes"]:
        parts = [scene["accessors"][p["indices"]]["count"] // 3 for p in mesh["primitives"]]
        ends = [scene["accessors"][p["attributes"]["POSITION"]] for p in mesh["primitives"]]
        size = np.linalg.norm(np.max([e["max"] for e in ends], 0) - np.min([e["min"] for e in ends], 0))
        yield mesh["name"], sum(parts), len(parts), float(size)


def main(reach):
    scene = json.load(open(SCENE))
    known = list(meshes(scene))
    placed = [(n["mesh"], *n.get("translation", (0, 0, 0))) for n in scene["nodes"] if "mesh" in n]
    index = np.array([p[0] for p in placed])
    where = np.array([(p[1], -p[3]) for p in placed])       # the file's Z is the layout's, mirrored
    triangles = np.array([m[1] for m in known])
    family = np.array([re.sub(r"(_\d+)+$", "", m[0]) for m in known])

    print("%-24s %9s %6s %6s %8s %10s" % ("mesh", "triangles", "parts", "placed", "size m", "total k"))
    count = np.bincount(index, minlength=len(known))
    for k in np.argsort(-triangles)[:45]:
        print("%-24s %9d %6d %6d %8.2f %10.0f" % (known[k][0], triangles[k], known[k][2], count[k], known[k][3], triangles[k] * count[k] / 1000))

    print("\nwithin %d m of the car" % reach)
    small = np.array([m[3] < 40 for m in known])[index]     # the ground is around everywhere
    for name, path in (("street", street), ("garden", garden)):
        for s in np.arange(0, path.length, 20):
            near = (np.hypot(*(where - path.at(s)[0]).T) < reach) & small
            by = {}
            for k in index[near]:
                by[family[k]] = by.get(family[k], 0) + triangles[k]
            top = sorted(by.items(), key=lambda e: -e[1])[:5]
            print("%s %3d: %5d objects %5.2f M   %s" % (name, s, near.sum(), triangles[index[near]].sum() / 1e6, ", ".join("%s %.0f k" % (f, t / 1000) for f, t in top)))


if __name__ == "__main__":
    main(float(sys.argv[1]) if len(sys.argv) > 1 else 25)
