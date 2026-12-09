"""Scoreboard: python score.py [VIEW ...]  -> work/scoreboard.md, work/<view>_cmp.png, work/scores.json

Per view (manual picture vs the Blender render at the fitted camera, exploded/absent regions excluded):
  silhouette IoU (holes filled);
  edge F-score at three thicknesses (full res tol 1.5 px, 1/2 res tol 1.5 px, 1/4 res tol 1.5 px = about 1.5, 3, 6 px):
      P = model edges near a manual edge, R = manual edges near a model edge;
  edge distance manual->model (mm): mean and p95 (capped at 40 px);
  target test: p95 <= TOL_FRAC of the subject size (diagonal of the manual silhouette's bbox, mm). TOL_FRAC = 0.1%
  (user, 2026-12-07: was 1%, which passed once the scorer improved; the target must keep failing while anything is left).
Per part (attributed through the z-buffered part-ID raster): its outline/edge pixels' mean distance to the manual
  edges (mm) and the share within 2 px; manual edges with no model edge within 6 px are charged to the nearest part
  as "missing ink"."""
import sys, json, numpy as np
from b71view import *

TOL = 1.5
TOL_FRAC = 0.001
SCORER = 2          # bump when the metric changes: scores from different versions are not comparable
def fscore(em, eM, valid, tol=TOL):
    em, eM = em & valid, eM & valid
    dM, _, _ = edt(eM, 20); dm, _, _ = edt(em, 20)
    P = (dm[eM] <= tol).mean() if eM.any() else 0.0
    R = (dM[em] <= tol).mean() if em.any() else 0.0
    return (2 * P * R / max(1e-9, P + R)), P, R

def half(g):
    h, w = g.shape[0] // 2 * 2, g.shape[1] // 2 * 2
    return g[:h:2, :w:2] * 0.25 + g[1:h:2, :w:2] * 0.25 + g[:h:2, 1:w:2] * 0.25 + g[1:h:2, 1:w:2] * 0.25

def colorize(base, layers):
    rgb = np.stack([base] * 3, 2)
    for m, col in layers:
        rgb[m] = col
    return rgb

def main():
    views = load_views(); geom = Geom()
    only = sys.argv[1:]
    scores = {}
    for name, v in views.items():
        if (only and name not in only) or not v.get("cam"):
            continue
        man = load_gray(os.path.join(HERE, "..", "B7.1_manual_refs", v["ref"]))
        mod = load_gray(os.path.join(WORK, name + "_model.png"))
        H, W = man.shape; k = v["cam"]["k"]
        ex = exclusion(v, man); valid = ~ex
        sm, sM = silhouette(man) & valid, silhouette(mod) & valid
        iou = (sm & sM).sum() / max(1, (sm | sM).sum())
        ys, xs = np.nonzero(sm); size_mm = np.hypot(np.ptp(xs), np.ptp(ys)) / k
        # model edges = shaded-render edges + the geometry's own feature lines (the manual is a CAD line drawing:
        # flat Workbench shading misses walls seen square-on, e.g. every vertical face in a top view)
        ids, zz, tmap = raster(geom, v["cam"], W, H, tri_mask(geom, v), tri_map=True)
        fe = feature_edges(geom, ids, zz, tmap, k)
        # multi-thickness edges (feature lines max-pooled down with the levels)
        levels = []; gm, gM, vl, fl = man, mod, valid, fe
        for lv in range(3):
            em, eM = edges(gm), edges(gM) | fl
            levels.append(fscore(em, eM, vl))
            if lv == 0:
                em0, eM0 = em & valid, eM & valid
            gm, gM = half(gm), half(gM); vl = half(vl.astype(np.float32)) > 0.99
            fl = half(fl.astype(np.float32)) > 0.3
        dM, by, bx = edt(eM0, 40)
        d_man = dM[em0] / k
        mean_mm, p95_mm = float(d_man.mean()), float(np.percentile(d_man, 95))
        # per part
        dO, oy, ox = edt(ids >= 0, 4)
        eid = np.where(dO <= 4, ids[np.clip(oy, 0, H - 1), np.clip(ox, 0, W - 1)], -1)      # part under/next to each pixel
        dm, _, _ = edt(em0, 40)
        parts = {}
        ye, xe = np.nonzero(eM0)
        for i in np.unique(eid[ye, xe]):
            if i < 0:
                continue
            sel = eid[ye, xe] == i
            d = dm[ye[sel], xe[sel]]
            parts[geom.names[i]] = {"edge px": int(sel.sum()), "mean mm": round(float(d.mean() / k), 2),
                                    "within 2px": round(float((d <= 2).mean()), 3), "missing ink px": 0}
        ym, xm = np.nonzero(em0)
        far = dM[ym, xm] > 6
        for yy, xx in zip(ym[far], xm[far]):
            j = eid[by[yy, xx], bx[yy, xx]] if by[yy, xx] >= 0 else -1
            if j < 0:
                dd, py_, px_ = dO[yy, xx], oy[yy, xx], ox[yy, xx]
                j = ids[py_, px_] if dd <= 4 else -1
            key = geom.names[j] if j >= 0 else "(no part nearby)"
            parts.setdefault(key, {"edge px": 0, "mean mm": None, "within 2px": None, "missing ink px": 0})["missing ink px"] += 1
        tol_mm = TOL_FRAC * size_mm
        scores[name] = {"page": v.get("page"), "step": v.get("step"), "px/mm": round(k, 3), "subject mm": round(float(size_mm), 1),
                        "silhouette IoU": round(float(iou), 4),
                        "edge F (fine/med/coarse)": [round(float(f[0]), 3) for f in levels],
                        "edge P/R fine": [round(float(levels[0][1]), 3), round(float(levels[0][2]), 3)],
                        "manual->model mm mean/p95": [round(mean_mm, 2), round(p95_mm, 2)],
                        "tol mm": round(float(tol_mm), 3), "pass": bool(p95_mm <= tol_mm), "p95 / tol": round(p95_mm / tol_mm, 1), "scorer": SCORER,
                        "parts": parts}
        # composite: manual | model | edge overlay (red manual only, cyan model only, black matched) | part error heat
        mt = em0 & (dM <= 2); Mt = eM0 & (dm <= 2)
        ov = colorize(np.where(valid, 1.0, 0.85), [(em0 & ~mt, (1, 0.15, 0.15)), (eM0 & ~Mt, (0, 0.75, 1)), (mt | Mt, (0, 0, 0))])
        heat = np.stack([0.75 + 0.25 * man] * 3, 2)
        t = np.clip(dm[ye, xe] / (6.0), 0, 1)
        heat[ye, xe] = np.stack([t, 1 - t, np.zeros_like(t)], 1)
        sep = np.ones((H, 6, 3))
        cmp_ = np.concatenate([np.stack([man] * 3, 2), sep, np.stack([mod] * 3, 2), sep, ov, sep, heat], 1)
        Image.fromarray((np.clip(cmp_, 0, 1) * 255).astype(np.uint8)).save(os.path.join(WORK, name + "_cmp.png"))
        Image.fromarray((np.clip(ov, 0, 1) * 255).astype(np.uint8)).save(os.path.join(WORK, name + "_edges.png"))
        # thick version for reading by eye (lines dilated to ~2 px, matched drawn last)
        a_, b_, c_ = dilate(em0 & ~mt, 1), dilate(eM0 & ~Mt, 1), dilate(mt | Mt, 1)
        ovt = colorize(np.where(valid, 1.0, 0.85), [(a_, (1, 0.15, 0.15)), (b_, (0, 0.75, 1)), (c_, (0, 0, 0))])
        Image.fromarray((np.clip(ovt, 0, 1) * 255).astype(np.uint8)).save(os.path.join(WORK, name + "_edges_thick.png"))
        print(name, {a: b for a, b in scores[name].items() if a != "parts"})
    old = json.load(open(os.path.join(WORK, "scores.json"))) if os.path.exists(os.path.join(WORK, "scores.json")) else {}
    old.update(scores); json.dump(old, open(os.path.join(WORK, "scores.json"), "w"), indent=1)
    write_board(old)

def write_board(S):
    L = ["# B7.1 model vs manual: scoreboard", "",
         "Edges: F-score at fine / medium / coarse thickness (about 1.5 / 3 / 6 px). Distances are manual edge -> nearest model edge.",
         f"Target: p95 edge distance within {TOL_FRAC * 100:g}% of the subject size (scorer v{SCORER}; compare only within one version).", "",
         "| view | page / step | IoU | edge F f/m/c | P/R fine | mean / p95 mm | tol mm | p95 / tol | pass |", "|---|---|---|---|---|---|---|---|---|"]
    for n, s in S.items():
        f = s["edge F (fine/med/coarse)"]; d = s["manual->model mm mean/p95"]
        L.append(f"| {n} | p.{s['page']} {s['step']} | {s['silhouette IoU']:.3f} | {f[0]:.2f} / {f[1]:.2f} / {f[2]:.2f} | "
                 f"{s['edge P/R fine'][0]:.2f} / {s['edge P/R fine'][1]:.2f} | {d[0]:.2f} / {d[1]:.2f} | {s['tol mm']:.2f} | {s['p95 / tol']:.1f}x | {'yes' if s['pass'] else 'no'} |")
    L += ["", "## Worst parts per view", "", "mean mm = the part's model edges to the nearest manual edge; missing ink = manual edges >6 px from any model edge, charged to the nearest part.", ""]
    for n, s in S.items():
        P = [(p, q) for p, q in s["parts"].items() if q["edge px"] >= 40 or q["missing ink px"] >= 40]
        P.sort(key=lambda t: -((t[1]["mean mm"] or 0) * t[1]["edge px"] + t[1]["missing ink px"] / s["px/mm"]))
        L += [f"### {n}", "", "| part | edge px | mean mm | within 2 px | missing ink px |", "|---|---|---|---|---|"]
        for p, q in P[:10]:
            L.append(f"| {p} | {q['edge px']} | {q['mean mm'] if q['mean mm'] is not None else '-'} | {q['within 2px'] if q['within 2px'] is not None else '-'} | {q['missing ink px']} |")
        L.append("")
    open(os.path.join(WORK, "scoreboard.md"), "w").write("\n".join(L))

if __name__ == "__main__":
    main()
