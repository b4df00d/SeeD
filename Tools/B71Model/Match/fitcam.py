"""Fit the orthographic camera of a manual view to the model silhouette.
   python fitcam.py VIEW [--keep | --init OTHER] [--edges]
     --keep: refine the camera already in views.json; --init OTHER: start from OTHER's rotation (same CAD view, other zoom)
     --iso X,Y,Z: lock the rotation to an exact CAD view looking from direction (X,Y,Z) with +Y up (e.g. -1,1,1 =
              isometric from front-left above); only zoom and offset are fitted (the rotation cannot absorb model error)
     --edges: after the silhouette fit, refine on edges: symmetric truncated chamfer between the manual's edges and the
              model's part-ID boundaries (part outlines + depth steps), half resolution."""
import sys, time, numpy as np
from b71view import *

def iou(a, b, valid):
    a, b = a & valid, b & valid
    return (a & b).sum() / max(1, (a | b).sum())

def nelder_mead(f, x0, step, iters=400, tol=1e-6):
    n = len(x0); X = [np.array(x0, float)]
    for i in range(n):
        x = np.array(x0, float); x[i] += step[i]; X.append(x)
    F = [f(x) for x in X]
    for it in range(iters):
        o = np.argsort(F); X = [X[i] for i in o]; F = [F[i] for i in o]
        if abs(F[-1] - F[0]) < tol and it > 30:
            break
        c = np.mean(X[:-1], 0)
        xr = c + (c - X[-1]); fr = f(xr)
        if fr < F[0]:
            xe = c + 2 * (c - X[-1]); fe = f(xe)
            X[-1], F[-1] = (xe, fe) if fe < fr else (xr, fr)
        elif fr < F[-2]:
            X[-1], F[-1] = xr, fr
        else:
            xc = c + 0.5 * (X[-1] - c); fc = f(xc)
            if fc < F[-1]:
                X[-1], F[-1] = xc, fc
            else:
                X = [X[0]] + [X[0] + 0.5 * (x - X[0]) for x in X[1:]]; F = [F[0]] + [f(x) for x in X[1:]]
    i = int(np.argmin(F)); return X[i], F[i]

def cam_of(R, k, c):
    return {"R": [list(map(float, r)) for r in R], "k": float(k), "c": [float(c[0]), float(c[1])]}

def R_azel(az, el, roll):
    fv = np.array([np.cos(el) * np.sin(az), np.sin(el), np.cos(el) * np.cos(az)])
    up = np.array([0.0, 1.0, 0.0]); up -= fv * up.dot(fv); up /= np.linalg.norm(up)
    rt = np.cross(fv, up)
    R = np.array([rt, up, fv])
    return rotvec(fv * roll) @ R.T @ np.eye(3) if False else np.array([rt * np.cos(roll) + up * np.sin(roll), up * np.cos(roll) - rt * np.sin(roll), fv])

def main():
    name = sys.argv[1]; keep = "--keep" in sys.argv
    views = load_views(); view = views[name]
    geom = Geom()
    gray = load_gray(os.path.join(HERE, "..", "B7.1_manual_refs", view["ref"]))
    H, W = gray.shape
    ex = exclusion(view, gray)
    man = silhouette(gray) & ~ex
    tm = tri_mask(geom, view)
    P, _ = surface_points(geom, tm, 1.0)
    print(f"{name}: {W}x{H}, {len(P)} points, {ex.sum()} excluded px")

    def sil(cam, f):
        return fill_holes(downsample_dilate(splat(cam, P, W, H, f)))
    def downsample_dilate(m):
        return dilate(m, 1)
    def score(cam, f):
        man_f = downsample(man, f); val_f = ~downsample(ex, f)
        return iou(sil(cam, f), man_f, val_f)

    ys, xs = np.nonzero(man)
    mb = np.array([xs.min(), xs.max(), ys.min(), ys.max()], float)
    def place(R):
        """k and c from the bbox of the projected points vs the manual silhouette bbox."""
        q = P @ R.T
        wp, hp = np.ptp(q[:, 0]), np.ptp(q[:, 1])
        k = np.sqrt((mb[1] - mb[0]) * (mb[3] - mb[2]) / (wp * hp))
        cx = (mb[0] + mb[1]) / 2 - k * (q[:, 0].min() + q[:, 0].max()) / 2
        cy = (mb[2] + mb[3]) / 2 + k * (q[:, 1].min() + q[:, 1].max()) / 2
        return k, (cx, cy)

    t0 = time.time()
    LOCK = "--iso" in sys.argv or ("--keep" in sys.argv and view.get("rot_locked"))
    if keep and view.get("cam"):
        starts = [(0.0, view["cam"])]
    elif "--iso" in sys.argv:
        fv = np.array([float(t) for t in sys.argv[sys.argv.index("--iso") + 1].split(",")]); fv /= np.linalg.norm(fv)
        up = np.array([0, 1.0, 0]) - fv * fv[1]; up /= np.linalg.norm(up)
        R = np.array([np.cross(fv, up), up, fv]); k, c = place(R)
        starts = [(0.0, cam_of(R, k, c))]
    elif "--init" in sys.argv:
        R = np.array(views[sys.argv[sys.argv.index("--init") + 1]]["cam"]["R"]); k, c = place(R)
        starts = [(0.0, cam_of(R, k, c))]
    else:
        cands = []
        for az in np.radians(np.arange(0, 360, 10)):
            for el in np.radians(np.arange(10, 81, 5)):
                R = R_azel(az, el, 0.0); k, c = place(R)
                cam = cam_of(R, k, c)
                cands.append((score(cam, 0.25), cam))
        cands.sort(key=lambda t: -t[0])
        print("coarse best", [round(c[0], 3) for c in cands[:5]], f"{time.time() - t0:.1f}s")
        starts = cands[:4]
    best = None
    for s0, cam0 in starts:
        R0 = np.array(cam0["R"])
        def unpack(x):
            return cam_of(rotvec(x[:3]) @ R0, cam0["k"] * np.exp(x[3]), (cam0["c"][0] + x[4], cam0["c"][1] + x[5]))
        x = np.zeros(6)
        if "--edges-only" in sys.argv:      # cropped close-ups: the silhouette is mostly the picture border, skip it
            best = (score(cam0, 0.5), cam0); break
        for f, st in ((0.25, [0.05, 0.05, 0.05, 0.03, 8, 8]), (0.5, [0.01, 0.01, 0.01, 0.01, 2, 2])):
            if LOCK:
                y, fx = nelder_mead(lambda y: -score(unpack(np.r_[0, 0, 0, y]), f), x[3:], st[3:], iters=200); x = np.r_[0, 0, 0, y]
            else:
                x, fx = nelder_mead(lambda x: -score(unpack(x), f), x, st, iters=300)
        print(f"  start {s0:.3f} -> {-fx:.4f}")
        if best is None or -fx > best[0]:
            best = (-fx, unpack(x))
    cam = best[1]
    if "--edges" in sys.argv:
        f = 0.5
        g2 = np.asarray(Image.fromarray((gray * 255).astype(np.uint8)).resize((int(round(W * f)), int(round(H * f))), Image.BILINEAR), np.float32) / 255
        v2 = ~downsample(ex, f)
        if view.get("fit_roi"):             # register on a sub-assembly only (px box x0 y0 x1 y1, full res)
            r_ = np.zeros_like(v2); x0_, y0_, x1_, y1_ = (int(round(t * f)) for t in view["fit_roi"]); r_[y0_:y1_, x0_:x1_] = True
            v2 &= r_
        em = edges(g2) & v2
        dman, _, _ = edt(em, 12)
        h2, w2 = g2.shape
        def boundary(ids, z):
            e = np.zeros_like(ids, bool)
            for a, b in ((ids[1:], ids[:-1]), (ids[:, 1:], ids[:, :-1])):
                pass
            d1 = (ids[1:] != ids[:-1]); e[1:] |= d1; e[:-1] |= d1
            d2 = (ids[:, 1:] != ids[:, :-1]); e[:, 1:] |= d2; e[:, :-1] |= d2
            return e & v2
        R0 = np.array(cam["R"]); k0 = cam["k"]; c0 = cam["c"]
        def unpack(x):
            return cam_of(rotvec(x[:3]) @ R0, k0 * np.exp(x[3]), (c0[0] + x[4], c0[1] + x[5]))
        def cost(x):
            cm = unpack(x); cm2 = cam_of(np.array(cm["R"]), cm["k"] * f, (cm["c"][0] * f, cm["c"][1] * f))
            ids2, z2 = raster(geom, cm2, w2, h2, tm)
            eM = boundary(ids2, z2)
            dM, _, _ = edt(eM, 12)
            return 0.5 * np.minimum(dman[eM], 12).mean() + 0.5 * np.minimum(dM[em], 12).mean()
        c_before = cost(np.zeros(6))
        if LOCK:
            y, fx = nelder_mead(lambda y: cost(np.r_[0, 0, 0, y]), np.zeros(3), [0.004, 1.0, 1.0], iters=60, tol=1e-4); x = np.r_[0, 0, 0, y]
        else:
            x, fx = nelder_mead(cost, np.zeros(6), [0.004, 0.004, 0.004, 0.004, 1.0, 1.0], iters=120, tol=1e-4)
        cam = unpack(x)
        print(f"edge refine: chamfer {c_before / f:.2f} -> {fx / f:.2f} px (full res)  rot {np.degrees(np.linalg.norm(x[:3])):.2f} deg, "
              f"scale {np.exp(x[3]):.4f}, shift {x[4]:.1f},{x[5]:.1f} px")
        view.setdefault("fit", {})["edge chamfer px"] = round(float(fx / f), 2)
    ids, _ = raster(geom, cam, W, H, tm)
    full = iou(fill_holes(ids >= 0), man, ~ex)
    R = np.array(cam["R"])
    print(f"fit {name}: IoU {best[0]:.4f} (half res), {full:.4f} full raster; k {cam['k']:.3f} px/mm; "
          f"toward camera {np.round(R[2], 3).tolist()}, image up {np.round(R[1], 3).tolist()}  {time.time() - t0:.0f}s")
    view["cam"] = cam
    if LOCK:
        view["rot_locked"] = True
    view.setdefault("fit", {})["silhouette IoU"] = round(float(full), 4)
    views[name] = view; save_views(views)

if __name__ == "__main__":
    main()
