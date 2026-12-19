"""One part of the model against one part picture (an exploded view where the part stands almost alone).

  python partfit.py NAME            uses parts.json[NAME]
parts.json entry: {"ref": png (B7.1_manual_refs/parts), "parts": [model part names], "seed": [x, y] (a pixel of the
part in the picture; its ink component is the part), "erase": [[x0, y0, x1, y1], ...] (other ink to drop),
"cam": optional fitted camera, saved back after a fit}.
Fits an orthographic camera (free rotation, scale, offset) on the silhouette, then on the edges, and reports the
picture->model edge distance in mm. Free rotation absorbs some model error: compare scores of one part across
model changes, not across parts. -> work/part_<NAME>.png (picture | model | edges: red picture only, cyan model
only, black both)."""
import json, os, sys, numpy as np
from PIL import Image
import b71view as bv
from fitcam import nelder_mead

HERE = os.path.dirname(os.path.abspath(__file__))
REFS = os.path.join(HERE, "..", "B7.1_manual_refs", "parts")
PARTS = os.path.join(HERE, "parts.json")


def picture(e):
    gray = bv.load_gray(os.path.join(REFS, e["ref"]))
    for x0, y0, x1, y1 in e.get("erase", []):
        gray[y0:y1, x0:x1] = 1.0
    ink = gray < 0.94
    sil = bv.fill_holes(bv.component(bv.dilate(ink, 1), e["seed"]) & ink)
    sil = bv.fill_holes(bv.dilate(sil, 1)) & bv.fill_holes(ink)
    edges = bv.edges(gray) & bv.dilate(sil, 2)
    return gray, sil, edges


def cam_of(r, k, c):
    return {"R": bv.rotvec(np.array(r)).tolist(), "k": float(k), "c": [float(c[0]), float(c[1])]}


def model(geom, mask, cam, W, H):
    ids, z, t = bv.raster(geom, cam, W, H, mask, tri_map=True)
    e = bv.feature_edges(geom, ids, z, t, cam["k"]) | (bv.edges((ids >= 0).astype(np.float32)))
    return ids >= 0, e


def place(geom, mask, r, sil, f):
    """Scale and offset that put the part's projected bbox on the picture's silhouette bbox (picture scaled by f)."""
    R = bv.rotvec(np.array(r)); P = geom.V[np.unique(geom.T[mask])] @ R.T
    ys, xs = np.nonzero(sil)
    pw, ph = np.ptp(P[:, 0]), np.ptp(P[:, 1])
    k = 0.5 * ((np.ptp(xs) + 1) / pw + (np.ptp(ys) + 1) / ph)
    cx = 0.5 * (xs.min() + xs.max() + 1) - k * 0.5 * (P[:, 0].min() + P[:, 0].max())
    cy = 0.5 * (ys.min() + ys.max() + 1) + k * 0.5 * (P[:, 1].min() + P[:, 1].max())
    return k / f, (cx / f, cy / f)


def iou(a, b):
    return (a & b).sum() / max(1, (a | b).sum())


def fit(geom, mask, sil, edges, e):
    H, W = sil.shape
    f = min(1.0, 160.0 / max(W, H))
    small = bv.downsample(sil, f); w, h = small.shape[1], small.shape[0]

    def sil_score(r, k, c):
        cam = cam_of(r, k * f, (c[0] * f, c[1] * f))
        ids, _ = bv.raster(geom, cam, w, h, mask)
        return iou(ids >= 0, small)

    if "view" in e:                                          # a square-on CAD view: rotation known, fit zoom and offset
        fv = np.array(e["view"], float); fv /= np.linalg.norm(fv)
        u = np.array(e["up"], float); u -= fv * u.dot(fv); u /= np.linalg.norm(u)
        Rm = np.array([np.cross(u, fv), u, fv])
        th = np.arccos(np.clip((np.trace(Rm) - 1) / 2, -1, 1))
        r = np.zeros(3) if th < 1e-9 else th / (2 * np.sin(th)) * np.array([Rm[2, 1] - Rm[1, 2], Rm[0, 2] - Rm[2, 0], Rm[1, 0] - Rm[0, 1]])
        k, c = place(geom, mask, r, sil, 1.0)
        D, _, _ = bv.edt(edges, cap=30)
        def fe(x):
            cam = cam_of(r, np.exp(x[0]), x[1:3])
            _, em = model(geom, mask, cam, W, H)
            d = D[em]
            return np.mean(np.minimum(d, 30)) if len(d) else 99
        x, v = nelder_mead(fe, np.array([np.log(k), c[0], c[1]]), np.array([0.03, 3, 3]), iters=150)
        print("locked view, edge chamfer %.2f px" % v)
        return cam_of(r, np.exp(x[0]), x[1:3])
    if "lock" in e:                                          # same exploded picture as another part: its rotation and scale
        L = json.load(open(PARTS))[e["lock"]]["cam"]
        R, k = np.array(L["R"]), L["k"]
        ids0, _ = bv.raster(geom, {"R": L["R"], "k": k, "c": [0.0, 0.0]}, 1, 1, mask)
        P = bv.project({"R": L["R"], "k": k, "c": [0.0, 0.0]}, geom.V[np.unique(geom.T[mask])])
        ys, xs = np.nonzero(sil)
        c0 = np.array([0.5 * (xs.min() + xs.max()) - 0.5 * (P[:, 0].min() + P[:, 0].max()), 0.5 * (ys.min() + ys.max()) - 0.5 * (P[:, 1].min() + P[:, 1].max())])
        D, _, _ = bv.edt(edges, cap=30)
        def fe(c):
            cam = {"R": L["R"], "k": k, "c": [float(c[0]), float(c[1])]}
            _, em = model(geom, mask, cam, W, H)
            d = D[em]
            return np.mean(np.minimum(d, 30)) if len(d) else 99
        best = (None, c0)
        for dx in range(-12, 13, 4):
            for dy in range(-12, 13, 4):
                v = fe(c0 + (dx, dy))
                if best[0] is None or v < best[0]:
                    best = (v, c0 + (dx, dy))
        c, v = nelder_mead(fe, best[1], np.array([1.0, 1.0]), iters=80)
        return {"R": L["R"], "k": k, "c": [float(c[0]), float(c[1])]}
    if "cam" in e and "--fresh" not in sys.argv:
        R = np.array(e["cam"]["R"]); th = np.arccos(np.clip((np.trace(R) - 1) / 2, -1, 1))
        r0 = np.zeros(3) if th < 1e-9 else th / (2 * np.sin(th)) * np.array([R[2, 1] - R[1, 2], R[0, 2] - R[2, 0], R[1, 0] - R[0, 1]])
        best = (0, r0, e["cam"]["k"], e["cam"]["c"])
    else:
        best = (-1, None, None, None)
        n = 300
        for i in range(n):                                   # view directions on a sphere x 12 rolls
            zc = 1 - 2 * (i + 0.5) / n; rr = np.sqrt(1 - zc * zc); ph = i * np.pi * (3 - np.sqrt(5))
            fv = np.array([rr * np.cos(ph), rr * np.sin(ph), zc])
            up0 = np.array([0, 1, 0.]) if abs(fv[1]) < 0.9 else np.array([0, 0, 1.])
            for roll in np.radians(np.arange(0, 360, 30)):
                u = up0 - fv * up0.dot(fv); u /= np.linalg.norm(u); rt = np.cross(u, fv)
                u2 = np.cos(roll) * u + np.sin(roll) * rt; rt2 = np.cross(u2, fv)
                Rm = np.array([rt2, u2, fv])
                if np.linalg.det(Rm) < 0:
                    continue
                th = np.arccos(np.clip((np.trace(Rm) - 1) / 2, -1, 1))
                r = np.zeros(3) if th < 1e-9 else th / (2 * np.sin(th)) * np.array([Rm[2, 1] - Rm[1, 2], Rm[0, 2] - Rm[2, 0], Rm[1, 0] - Rm[0, 1]])
                k, c = place(geom, mask, r, sil, 1.0)
                s = sil_score(r, k, c)
                if s > best[0]:
                    best = (s, r, k, c)
        print("coarse IoU %.3f" % best[0])
    _, r, k, c = best
    x0 = np.concatenate([r, [np.log(k)], c])
    def fs(x):
        return -sil_score(x[:3], np.exp(x[3]), x[4:6])
    x, v = nelder_mead(fs, x0, np.array([0.05, 0.05, 0.05, 0.02, 3, 3]), iters=300)
    print("silhouette IoU %.3f" % -v)
    D, _, _ = bv.edt(edges, cap=30)
    def fe(x):
        cam = cam_of(x[:3], np.exp(x[3]), x[4:6])
        _, em = model(geom, mask, cam, W, H)
        d = D[em]
        return np.mean(np.minimum(d, 30)) if len(d) else 99
    x, v = nelder_mead(fe, x, np.array([0.01, 0.01, 0.01, 0.005, 1, 1]), iters=250)
    return cam_of(x[:3], np.exp(x[3]), x[4:6])


def report(name, e, geom, mask, gray, sil, edges, cam):
    H, W = sil.shape
    msil, em = model(geom, mask, cam, W, H)
    Dm, _, _ = bv.edt(em, cap=40); Dp, _, _ = bv.edt(edges, cap=40)
    d = Dm[edges] / cam["k"]; d2 = Dp[em] / cam["k"]
    s = {"iou": round(float(iou(msil, sil)), 4), "pic_to_model_mean_mm": round(float(d.mean()), 3),
         "pic_to_model_p95_mm": round(float(np.percentile(d, 95)), 3), "model_to_pic_p95_mm": round(float(np.percentile(d2, 95)), 3),
         "within_2px": round(float((Dm[edges] <= 2).mean()), 3), "k_px_per_mm": round(cam["k"], 3)}
    ids, z, t = bv.raster(geom, cam, W, H, mask, tri_map=True)
    shade = np.full((H, W), 255, np.uint8)
    if (t >= 0).any():
        a, b, c = geom.V[geom.T[:, 0]], geom.V[geom.T[:, 1]], geom.V[geom.T[:, 2]]
        n = np.cross(b - a, c - a); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        fv = np.array(cam["R"])[2]
        lum = 60 + 150 * np.abs(n[np.maximum(t, 0)] @ fv)
        shade = np.where(t >= 0, lum, 255).astype(np.uint8)
    ov = np.full((H, W, 3), 255, np.uint8)
    ov[edges & ~bv.dilate(em, 2)] = (220, 0, 0); ov[em & ~bv.dilate(edges, 2)] = (0, 170, 220)
    ov[edges & bv.dilate(em, 2)] = (0, 0, 0)
    pic = (gray * 255).astype(np.uint8)
    out = np.concatenate([np.stack([pic] * 3, -1), np.stack([shade] * 3, -1), ov], 1)
    Image.fromarray(out).save(os.path.join(HERE, "work", "part_%s.png" % name))
    Image.fromarray(ov).save(os.path.join(HERE, "work", "part_%s_edges.png" % name))
    return s


def main():
    name = sys.argv[1]
    P = json.load(open(PARTS)); e = P[name]
    geom = bv.Geom()
    mask = np.isin(geom.tid, [geom.names.index(p) for p in e["parts"]])
    gray, sil, edges = picture(e)
    if "--report" not in sys.argv:
        e["cam"] = fit(geom, mask, sil, edges, e)
    s = report(name, e, geom, mask, gray, sil, edges, e["cam"])
    e["score"] = s
    json.dump(P, open(PARTS, "w"), indent=1)
    print(name, json.dumps(s))


if __name__ == "__main__":
    main()
