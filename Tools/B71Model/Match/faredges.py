"""python faredges.py VIEW [mm]  -- where the manual edges that set the p95 are: manual edge pixels farther than
`mm` (default: the view's p95) from any model edge, binned in 10 mm cells of the view plane, with the parts nearest
to them. Writes work/<view>_far.png (far manual edges in red over the manual)."""
import sys, json
from b71view import *
name = sys.argv[1]
v = load_views()[name]; geom = Geom()
man = load_gray(os.path.join(HERE, "..", "B7.1_manual_refs", v["ref"])); mod = load_gray(os.path.join(WORK, name + "_model.png"))
H, W = man.shape; k = v["cam"]["k"]; c = v["cam"]["c"]
valid = ~exclusion(v, man)
ids, zz, tm = raster(geom, v["cam"], W, H, tri_mask(geom, v), tri_map=True)
em = edges(man) & valid; eM = (edges(mod) | feature_edges(geom, ids, zz, tm, k)) & valid
dM, _, _ = edt(eM, 40)
d = dM[em] / k
thr = float(sys.argv[2]) if len(sys.argv) > 2 else float(np.percentile(d, 95))
ys, xs = np.nonzero(em); far = dM[ys, xs] / k > thr
dO, oy, ox = edt(ids >= 0, 30)
cells = {}
for y, x in zip(ys[far], xs[far]):
    X, Y = (x - c[0]) / k, (c[1] - y) / k
    key = (int(np.floor(X / 10) * 10), int(np.floor(Y / 10) * 10))
    j = ids[oy[y, x], ox[y, x]] if oy[y, x] >= 0 else -1
    e = cells.setdefault(key, [0, {}]); e[0] += 1
    nm = geom.names[j] if j >= 0 else "(none)"; e[1][nm] = e[1].get(nm, 0) + 1
print(f"{name}: {far.sum()} manual edge px farther than {thr:.2f} mm (of {len(d)})")
for key, (n, parts) in sorted(cells.items(), key=lambda t: -t[1][0])[:12]:
    top = sorted(parts.items(), key=lambda t: -t[1])[:3]
    print(f"  cell x {key[0]:+4d}..{key[0] + 10:+4d}  y {key[1]:+4d}..{key[1] + 10:+4d}: {n:5d} px   near " + ", ".join(f"{p} {m}" for p, m in top))
rgb = np.stack([0.6 + 0.4 * man] * 3, 2); rgb[dilate(np.isin(np.arange(H * W).reshape(H, W), (ys[far] * W + xs[far])), 1)] = (1, 0, 0)
Image.fromarray((rgb * 255).astype(np.uint8)).save(os.path.join(WORK, name + "_far.png"))
