"""Per-part 3D offset solver: python partshift.py [VIEW ...] [--parts "A,B"] [--min 150]
For each part, the 3D translation (mm, build frame) that best lays its model edges onto the manual's edges in all the
given views at once (each view sees the offset through its own camera: shift = k*(t.rt, -t.up)). Two views at
different angles pin all three axes. Cost = mean truncated (6 px) distance to the manual edges; Nelder-Mead from 0.
Output: work/partshift.md, sorted by improvement. A part that wants a consistent offset is misplaced (or its
hardpoint is); a part that gains little is misshapen rather than misplaced."""
import sys, numpy as np
from b71view import *
from fitcam import nelder_mead

def main():
    av = sys.argv[1:]; args = []; i = 0
    while i < len(av):
        if av[i] in ("--parts", "--min"):
            i += 2; continue
        args.append(av[i]); i += 1
    only_parts = sys.argv[sys.argv.index("--parts") + 1].split(",") if "--parts" in sys.argv else None
    mn = int(sys.argv[sys.argv.index("--min") + 1]) if "--min" in sys.argv else 150
    views = load_views(); geom = Geom()
    names = args or [n for n, v in views.items() if v.get("cam")]
    data = []
    for n in names:
        v = views[n]
        man = load_gray(os.path.join(HERE, "..", "B7.1_manual_refs", v["ref"]))
        mod = load_gray(os.path.join(WORK, n + "_model.png"))
        H, W = man.shape
        valid = ~exclusion(v, man)
        em, eM = edges(man) & valid, edges(mod) & valid
        dman, _, _ = edt(em, 12)
        ids, _ = raster(geom, v["cam"], W, H, tri_mask(geom, v))
        dO, oy, ox = edt(ids >= 0, 3)
        eid = np.where(dO <= 3, ids[np.clip(oy, 0, H - 1), np.clip(ox, 0, W - 1)], -1)
        ye, xe = np.nonzero(eM)
        R = np.array(v["cam"]["R"]); k = v["cam"]["k"]
        data.append((n, dman, ye, xe, eid[ye, xe], R, k, W, H))
        print("view", n, len(ye), "model edge px")
    res = []
    for i, pn in enumerate(geom.names):
        if only_parts and pn not in only_parts:
            continue
        sets = []
        for n, dman, ye, xe, pid, R, k, W, H in data:
            sel = pid == i
            if sel.sum() >= mn:
                sets.append((dman, ye[sel].astype(float), xe[sel].astype(float), R, k, W, H))
        if not sets:
            continue
        def cost(t):
            c = 0.0
            for dman, y, x, R, k, W, H in sets:
                xs = np.clip(np.round(x + k * R[0].dot(t)).astype(int), 0, W - 1)
                ys = np.clip(np.round(y - k * R[1].dot(t)).astype(int), 0, H - 1)
                c += np.minimum(dman[ys, xs], 6).mean() / k            # mm
            return c / len(sets)
        c0 = cost(np.zeros(3))
        best = None
        for t0 in ([0, 0, 0], [2, 0, 0], [-2, 0, 0], [0, 2, 0], [0, -2, 0], [0, 0, 2], [0, 0, -2]):
            t, c = nelder_mead(cost, np.array(t0, float), [1.0, 1.0, 1.0], iters=150, tol=1e-5)
            if best is None or c < best[1]:
                best = (t, c)
        t, c = best
        rank = len(sets) >= 2 and all(abs(np.linalg.det(np.array([s[3][0], s[3][1], sets[0][3][2]]))) > 0 for s in sets)
        res.append((pn, len(sets), c0, c, t))
    res.sort(key=lambda r: -(r[2] - r[3]))
    L = ["# Per-part 3D offsets that best fit the manual", "", "views: " + ", ".join(names), "",
         "cost = mean edge distance (mm, truncated at 6 px) before -> after moving the part by (dx, dy, dz); x right, y up, z forward.",
         "Parts seen in only one view have their offset along that view's line of sight unconstrained (shown, but meaningless).", "",
         "| part | views | before mm | after mm | dx | dy | dz |", "|---|---|---|---|---|---|---|"]
    for pn, nv, c0, c, t in res:
        L.append(f"| {pn} | {nv} | {c0:.2f} | {c:.2f} | {t[0]:+.1f} | {t[1]:+.1f} | {t[2]:+.1f} |")
    open(os.path.join(WORK, "partshift.md"), "w").write("\n".join(L))
    print("\n".join(L[7:7 + 30]))

if __name__ == "__main__":
    main()
