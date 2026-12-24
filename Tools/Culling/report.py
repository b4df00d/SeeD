# Prints culling.csv (CullingBench.h) next to culling_baseline.csv: "before > now".
#
#   python Tools\Culling\report.py [--save-baseline]
#
# waste    clusters drawn without owning a pixel, in % of the clusters drawn
# hidden   clusters culled, in % of those that could be (frustum - visible): 100 is a perfect test
# missing  pixels whose cluster was culled though visible (mean per frame / worst frame): the run fails
import csv, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
CURRENT, BASELINE = (os.path.join(HERE, n) for n in ("culling.csv", "culling_baseline.csv"))


def read(path):
    if not os.path.exists(path):
        return {}
    with open(path) as f:
        return {(r["scene"], r["motion"]): {k: float(v) for k, v in r.items() if k not in ("scene", "motion")} for r in csv.DictReader(f)}


def percent(part, whole):
    return 100.0 * part / whole if whole else 0.0


def figures(r):
    return [
        "%d" % r["instancesDrawn"],
        "%d" % r["clustersDrawn"],
        "%.0f%%" % percent(r["clustersDrawn"] - r["clustersVisible"], r["clustersDrawn"]),
        "%.0f%%" % percent(r["clustersFrustum"] - r["clustersDrawn"], r["clustersFrustum"] - r["clustersVisible"]),
        "%d/%d" % (r["missingPixels"], r["missingPixelsMax"]),
        "%.2f" % (r["hzbMs"] + r["cullingMs"]),
        "%.2f" % r["gBuffersMs"],
    ]


def main():
    current, baseline = read(CURRENT), read(BASELINE)
    if not current:
        sys.exit("no result in " + CURRENT)
    header = ["scene", "motion", "inst visible", "inst drawn", "clus visible", "clus drawn", "waste", "hidden", "missing px", "cull ms", "gbuf ms"]
    rows = []
    for key, r in current.items():
        now = figures(r)
        before = figures(baseline[key]) if key in baseline else now
        cells = [n if b == n else b + " > " + n for b, n in zip(before, now)]
        rows.append(list(key) + ["%d" % r["instancesVisible"], cells[0], "%d" % r["clustersVisible"]] + cells[1:])
    widths = [max(len(row[i]) for row in rows + [header]) for i in range(len(header))]
    for row in [header] + rows:
        print("  ".join(c.ljust(w) if i < 2 else c.rjust(w) for i, (c, w) in enumerate(zip(row, widths))))
    if "--save-baseline" in sys.argv:
        shutil.copyfile(CURRENT, BASELINE)
    return any(r["missingPixelsMax"] > 0 for r in current.values())


sys.exit(main())
