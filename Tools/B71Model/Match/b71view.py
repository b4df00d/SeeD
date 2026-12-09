"""Shared core of the manual-match tools (plain numpy + PIL, no scipy).

Camera (orthographic, build frame mm):  px = cx + k * p.rt,  py = cy - k * p.up,  toward the camera = fv = rt x up
  a view's "cam" in views.json is {"R": [rt, up, fv] rows, "k": px/mm, "c": [cx, cy]}.
Part rule (same as B7.1_build.py hide_for): token t matches object name == t or name ending in " " + t."""
import json, os, numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.join(HERE, "work")

# ---------------------------------------------------------------- geometry
class Geom:
    def __init__(self, path=os.path.join(WORK, "geom.npz")):
        z = np.load(path)
        self.names = [str(n) for n in z["names"]]
        vc, tc = z["vcounts"], z["counts"]
        voff = np.concatenate([[0], np.cumsum(vc)[:-1]])
        self.V = z["verts"].astype(np.float64)
        tris, ids = [], []
        o = 0
        for i, n in enumerate(tc):
            tris.append(z["tris"][o:o + n] + voff[i]); ids.append(np.full(n, i, np.int32)); o += n
        self.T = np.concatenate(tris); self.tid = np.concatenate(ids)

    def select(self, hide=()):
        keep = np.array([not any(n == t or n.endswith(" " + t) for t in hide) for n in self.names])
        return keep[self.tid]

def matches(name, toks):
    return any(name == t or name.endswith(" " + t) for t in toks)

# ---------------------------------------------------------------- camera
def rotvec(r):
    th = np.linalg.norm(r)
    if th < 1e-12:
        return np.eye(3)
    k = r / th; K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + np.sin(th) * K + (1 - np.cos(th)) * K @ K

def cam_from_spec(ref, pix, k, view, up):
    """The build's matched-view convention -> cam dict."""
    fv = np.array(view, float); fv /= np.linalg.norm(fv)
    u = np.array(up, float); u -= fv * u.dot(fv); u /= np.linalg.norm(u)
    rt = np.cross(fv, u)
    ref = np.array(ref, float)
    return {"R": [rt.tolist(), u.tolist(), fv.tolist()], "k": k, "c": [pix[0] - k * ref.dot(rt), pix[1] + k * ref.dot(u)]}

def project(cam, P):
    R = np.array(cam["R"]); k = cam["k"]; c = cam["c"]
    q = P @ R.T
    return np.stack([c[0] + k * q[:, 0], c[1] - k * q[:, 1], q[:, 2]], 1)     # x, y, toward-camera depth

# ---------------------------------------------------------------- rasteriser (z-buffered part-ID map)
def raster(geom, cam, W, H, mask=None, tri_map=False):
    """-> id map (int32, -1 = background), depth map. Vectorised by triangle bbox size class."""
    T = geom.T if mask is None else geom.T[mask]
    tid = geom.tid if mask is None else geom.tid[mask]
    tix = np.arange(len(geom.T)) if mask is None else np.nonzero(mask)[0]
    tbuf = np.full(W * H, -1, np.int64)
    S = project(cam, geom.V)
    a, b, c = S[T[:, 0]], S[T[:, 1]], S[T[:, 2]]
    x0 = np.floor(np.minimum(np.minimum(a[:, 0], b[:, 0]), c[:, 0]) - 0.5).astype(np.int64) + 1
    x1 = np.floor(np.maximum(np.maximum(a[:, 0], b[:, 0]), c[:, 0]) - 0.5).astype(np.int64)
    y0 = np.floor(np.minimum(np.minimum(a[:, 1], b[:, 1]), c[:, 1]) - 0.5).astype(np.int64) + 1
    y1 = np.floor(np.maximum(np.maximum(a[:, 1], b[:, 1]), c[:, 1]) - 0.5).astype(np.int64)
    ok = (x1 >= x0) & (y1 >= y0) & (x1 >= 0) & (y1 >= 0) & (x0 < W) & (y0 < H)
    zbuf = np.full(W * H, -np.inf); ibuf = np.full(W * H, -1, np.int32)
    span = np.maximum(x1 - x0, y1 - y0) + 1
    x0c, y0c = np.maximum(x0, 0), np.maximum(y0, 0)
    spanc = np.maximum(np.minimum(x1, W - 1) - x0c, np.minimum(y1, H - 1) - y0c) + 1
    batches = []
    for lo, hi in ((0, 2), (2, 4), (4, 8), (8, 16), (16, 32), (32, 64)):
        sel = np.nonzero(ok & (spanc > lo) & (spanc <= hi))[0]
        step = max(1, 2_000_000 // (hi * hi))
        batches += [(sel[s:s + step], hi, hi) for s in range(0, len(sel), step)]
    for j in np.nonzero(ok & (spanc > 64))[0]:                                    # big ones: one at a time, own box
        batches.append((np.array([j]), int(min(y1[j], H - 1) - y0c[j] + 1), int(min(x1[j], W - 1) - x0c[j] + 1)))
    for i, gh, gw in batches:
        if len(i) == 0:
            continue
        if True:
            oy, ox = np.mgrid[0:gh, 0:gw]; ox = ox.ravel(); oy = oy.ravel()
            X = x0c[i, None] + ox[None]; Y = y0c[i, None] + oy[None]
            px, py = X + 0.5, Y + 0.5
            A, B, C = a[i], b[i], c[i]
            d = (B[:, 0] - A[:, 0]) * (C[:, 1] - A[:, 1]) - (B[:, 1] - A[:, 1]) * (C[:, 0] - A[:, 0])
            d = np.where(np.abs(d) < 1e-12, 1e-12, d)[:, None]
            w0 = ((B[:, 0, None] - px) * (C[:, 1, None] - py) - (B[:, 1, None] - py) * (C[:, 0, None] - px)) / d
            w1 = ((C[:, 0, None] - px) * (A[:, 1, None] - py) - (C[:, 1, None] - py) * (A[:, 0, None] - px)) / d
            w2 = 1 - w0 - w1
            inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0) & (X <= x1[i, None]) & (Y <= y1[i, None]) & (X >= 0) & (Y >= 0) & (X < W) & (Y < H)
            z = w0 * A[:, 2, None] + w1 * B[:, 2, None] + w2 * C[:, 2, None]
            r, q = np.nonzero(inside)
            flat = Y[r, q] * W + X[r, q]; zz = z[r, q]; ii = tid[i][r]; tt = tix[i][r]
            o = np.lexsort((-zz, flat))                       # per pixel, nearest first
            flat, zz, ii, tt = flat[o], zz[o], ii[o], tt[o]
            first = np.ones(len(flat), bool); first[1:] = flat[1:] != flat[:-1]
            flat, zz, ii, tt = flat[first], zz[first], ii[first], tt[first]
            better = zz > zbuf[flat]
            zbuf[flat[better]] = zz[better]; ibuf[flat[better]] = ii[better]; tbuf[flat[better]] = tt[better]
    if tri_map:
        return ibuf.reshape(H, W), zbuf.reshape(H, W), tbuf.reshape(H, W)
    return ibuf.reshape(H, W), zbuf.reshape(H, W)

# ---------------------------------------------------------------- images, silhouettes, masks
def load_gray(path):
    im = Image.open(path)
    if im.mode in ("RGBA", "LA"):
        bg = Image.new("RGBA", im.size, (255, 255, 255, 255)); bg.alpha_composite(im.convert("RGBA")); im = bg
    return np.asarray(im.convert("L"), np.float32) / 255.0

def fill_holes(m):
    """Silhouette = everything not reachable from the border through background."""
    H, W = m.shape
    im = Image.fromarray(np.pad(np.where(m, 0, 255), 1, constant_values=255).astype(np.uint8)).copy()   # copy: a numpy-backed image ignores floodfill
    ImageDraw.floodfill(im, (0, 0), 128)
    return np.asarray(im)[1:-1, 1:-1] != 128

def silhouette(gray, thr=0.94):
    return fill_holes(gray < thr)

def component(m, seed):
    """Connected component of mask m containing pixel seed (x, y)."""
    im = Image.fromarray(np.where(m, 255, 0).astype(np.uint8)).copy()
    ImageDraw.floodfill(im, tuple(int(v) for v in seed), 128, thresh=0)
    return np.asarray(im) == 128

def dilate(m, r):
    out = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx * dx + dy * dy <= r * r and (dx or dy):
                out |= np.roll(np.roll(m, dy, 0), dx, 1)
    return out

def exclusion(view, gray):
    """Pixels to ignore: polygons + whole connected components (exploded parts, callouts) + optional pad."""
    H, W = gray.shape
    ex = np.zeros((H, W), bool)
    ink = gray < 0.94
    for seed in view.get("exclude_components", []):
        ex |= fill_holes(component(dilate(ink, 1), seed))      # with its enclosed holes (the body's window)
    if view.get("exclude_polys"):
        im = Image.new("L", (W, H), 0); d = ImageDraw.Draw(im)
        for poly in view["exclude_polys"]:
            d.polygon([tuple(p) for p in poly], fill=255)
        ex |= np.asarray(im) > 0
    return dilate(ex, view.get("exclude_pad", 3)) if ex.any() else ex

# ---------------------------------------------------------------- distance transform (exact within a cap, separable)
def edt(mask, cap=40):
    """Euclidean distance (px) from every pixel to the nearest True pixel of mask, capped; plus index of that pixel."""
    H, W = mask.shape
    BIG = 10 ** 9
    idx = np.arange(W)[None, :].repeat(H, 0)
    last = np.where(mask, idx, -BIG); last = np.maximum.accumulate(last, axis=1)
    nxt = np.where(mask, idx, BIG); nxt = np.minimum.accumulate(nxt[:, ::-1], axis=1)[:, ::-1]
    dl, dn = idx - last, nxt - idx
    col = np.where(dl <= dn, last, nxt)
    g = np.minimum(np.minimum(dl, dn), cap + 1).astype(np.float64) ** 2          # row distance^2
    best = np.full((H, W), float((cap + 1) ** 2)); bx = np.full((H, W), -1); by = np.full((H, W), -1)
    rows = np.arange(H)[:, None].repeat(W, 1)
    for dy in range(-cap, cap + 1):
        lo, hi = max(0, -dy), min(H, H - dy)
        cand = g[lo + dy:hi + dy] + dy * dy
        upd = cand < best[lo:hi]
        best[lo:hi][upd] = cand[upd]
        bx[lo:hi][upd] = col[lo + dy:hi + dy][upd]; by[lo:hi][upd] = rows[lo + dy:hi + dy][upd]
    return np.sqrt(best), by, bx

# ---------------------------------------------------------------- edges
def edges(g, thr=0.18, low=0.05):
    b = g.astype(np.float64).copy()
    b[1:-1, 1:-1] = (b[1:-1, 1:-1] * 4 + b[:-2, 1:-1] + b[2:, 1:-1] + b[1:-1, :-2] + b[1:-1, 2:]) / 8
    gx = np.zeros_like(b); gy = np.zeros_like(b)
    gx[:, 1:-1] = b[:, 2:] - b[:, :-2]; gy[1:-1, :] = b[2:, :] - b[:-2, :]
    m = np.hypot(gx, gy)
    # thin: keep local maxima across the gradient direction (non-max suppression, 4 directions)
    ang = (np.round(np.arctan2(gy, gx) / (np.pi / 4)) % 4).astype(int)
    keep = np.zeros_like(m, bool)
    for a, (dy, dx) in enumerate(((0, 1), (1, 1), (1, 0), (1, -1))):
        n1 = np.roll(np.roll(m, dy, 0), dx, 1); n2 = np.roll(np.roll(m, -dy, 0), -dx, 1)
        keep |= (ang == a) & (m >= n1) & (m >= n2)
    strong = keep & (m > thr)
    if low is None:
        return strong
    weak = keep & (m > low)                     # hysteresis: faint lines survive where they connect to a strong one
    out = strong
    for _ in range(40):
        grown = weak & dilate(out, 1)
        if grown.sum() == out.sum():
            break
        out = grown | out
    return out

def load_views(path=os.path.join(HERE, "views.json")):
    return json.load(open(path))

def save_views(v, path=os.path.join(HERE, "views.json")):
    json.dump(v, open(path, "w"), indent=1)

# ---------------------------------------------------------------- per-view part visibility
def obj_bounds(geom):
    vc = np.bincount(geom.tid, minlength=len(geom.names))
    lo = np.full((len(geom.names), 3), np.inf); hi = np.full((len(geom.names), 3), -np.inf)
    used = np.zeros(len(geom.V), np.int32) - 1
    used[geom.T.ravel()] = np.repeat(geom.tid, 3)
    for i in range(len(geom.names)):
        p = geom.V[used == i]
        if len(p):
            lo[i], hi[i] = p.min(0), p.max(0)
    return lo, hi

def hidden_objects(geom, view):
    lo, hi = obj_bounds(geom)
    out = set()
    for i, n in enumerate(geom.names):
        if matches(n, view.get("hide", ())):
            out.add(i)
        if "hide_zmin_below" in view and lo[i, 2] < view["hide_zmin_below"]:
            out.add(i)
        if "hide_zmax_above" in view and hi[i, 2] > view["hide_zmax_above"]:
            out.add(i)
    return out

def tri_mask(geom, view):
    h = hidden_objects(geom, view)
    return ~np.isin(geom.tid, list(h))

def surface_points(geom, tmask, spacing=1.0, seed=0):
    """Vertices + area-weighted random samples (about one per spacing^2 mm^2) of the visible triangles, with object id."""
    rng = np.random.default_rng(seed)
    T = geom.T[tmask]; tid = geom.tid[tmask]
    a, b, c = geom.V[T[:, 0]], geom.V[T[:, 1]], geom.V[T[:, 2]]
    area = 0.5 * np.linalg.norm(np.cross(b - a, c - a), axis=1)
    n = rng.poisson(area / spacing ** 2)
    ti = np.repeat(np.arange(len(T)), n)
    u, v = rng.random(len(ti)), rng.random(len(ti))
    f = u + v > 1; u[f], v[f] = 1 - u[f], 1 - v[f]
    P = a[ti] + u[:, None] * (b[ti] - a[ti]) + v[:, None] * (c[ti] - a[ti])
    return np.concatenate([a, b, c, P]), np.concatenate([tid, tid, tid, tid[ti]])

def splat(cam, P, W, H, f=1.0):
    S = project(cam, P)
    x = np.floor(S[:, 0] * f).astype(np.int64); y = np.floor(S[:, 1] * f).astype(np.int64)
    w, h = int(round(W * f)), int(round(H * f))
    ok = (x >= 0) & (y >= 0) & (x < w) & (y < h)
    m = np.zeros(h * w, bool); m[y[ok] * w + x[ok]] = True
    return m.reshape(h, w)

def downsample(m, f):
    if f == 1.0:
        return m
    h, w = m.shape
    return np.asarray(Image.fromarray(m.astype(np.uint8) * 255).resize((int(round(w * f)), int(round(h * f))), Image.BILINEAR)) > 127


def feature_edges(geom, ids, z, tmap, k, crease_deg=30.0, step_mm=0.8):
    """CAD-style line drawing from the raster: part boundaries, depth steps (> step_mm) and creases (> crease_deg)."""
    a, b, c = geom.V[geom.T[:, 0]], geom.V[geom.T[:, 1]], geom.V[geom.T[:, 2]]
    n = np.cross(b - a, c - a); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    N = np.where((tmap >= 0)[..., None], n[np.maximum(tmap, 0)], 0.0)
    cosl = np.cos(np.radians(crease_deg))
    e = np.zeros(ids.shape, bool)
    for sl0, sl1 in (((slice(1, None), slice(None)), (slice(None, -1), slice(None))), ((slice(None), slice(1, None)), (slice(None), slice(None, -1)))):
        i0, i1 = ids[sl0], ids[sl1]
        d = (i0 != i1)
        both = (i0 >= 0) & (i1 >= 0)
        with np.errstate(invalid="ignore"): d |= both & (np.abs(z[sl0] - z[sl1]) > step_mm)
        d |= both & ((N[sl0] * N[sl1]).sum(-1) < cosl)
        # mark the nearer side only (one-pixel lines)
        near0 = np.where(both, z[sl0] >= z[sl1], i0 >= 0)
        e[sl0] |= d & near0; e[sl1] |= d & ~near0
    return e
