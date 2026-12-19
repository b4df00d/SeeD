"""A plate-like part's picture, flattened onto the plate (after partfit.py fitted its camera).
  python rectify.py NAME U0 U1 V0 V1 [--mm-per-px 0.05]
The plate's frame: normal = the part's thinnest direction (toward the camera), U = build +X projected on the plate
(the car's right), V = N x U. Origin = the part's bbox centre in U, its lowest V. Samples the picture on the
camera-facing face -> work/rect_<NAME>.png (picture), work/rect_<NAME>_model.png (model shading the same way),
work/rect_<NAME>_cmp.png (picture edges red; model edges cyan on the camera-facing face, purple on the far face / side walls; black / dark purple where they meet) with a 5 mm grid, labelled in plate mm."""
import json, os, sys, numpy as np
from PIL import Image, ImageDraw
import b71view as bv
from partfit import picture, model, PARTS, HERE


def frame(geom, mask, fv):
    P = geom.V[np.unique(geom.T[mask])]
    c = P.mean(0); w, v = np.linalg.eigh(np.cov((P - c).T))
    n = v[:, 0] * (1 if v[:, 0].dot(fv) > 0 else -1)
    u = np.array([1.0, 0, 0]) - n * n[0]; u /= np.linalg.norm(u)
    vv = np.cross(n, u)
    vv = vv if vv[1] >= 0 else -vv                 # V up the part
    d = (P - c) @ np.array([u, vv, n]).T
    o = c + u * 0.5 * (d[:, 0].min() + d[:, 0].max()) + vv * d[:, 1].min() + n * d[:, 2].max()
    return o, u, vv, n


def main():
    name = sys.argv[1]; U0, U1, V0, V1 = map(float, sys.argv[2:6])
    s = float(sys.argv[sys.argv.index("--mm-per-px") + 1]) if "--mm-per-px" in sys.argv else 0.05
    e = json.load(open(PARTS))[name]; cam = e["cam"]
    geom = bv.Geom(); mask = np.isin(geom.tid, [geom.names.index(p) for p in e["parts"]])
    fmask = np.isin(geom.tid, [geom.names.index(p) for p in e.get("frame_parts", e["parts"])])   # plane from another part
    gray, sil, edges = picture(e)
    H, W = sil.shape
    msil, em = model(geom, mask, cam, W, H)
    fv = np.array(cam["R"])[2]
    o, u, v, n = frame(geom, fmask, fv)
    o = o + n * e.get("frame_dn", 0.0)
    us = np.arange(U0, U1, s); vs = np.arange(V1, V0, -s)
    UU, VV = np.meshgrid(us, vs)
    P = o + UU[..., None] * u + VV[..., None] * v
    q = bv.project(cam, P.reshape(-1, 3))
    xi = np.clip(np.round(q[:, 0] - 0.5).astype(int), 0, W - 1); yi = np.clip(np.round(q[:, 1] - 0.5).astype(int), 0, H - 1)
    inside = (q[:, 0] >= 0) & (q[:, 0] < W) & (q[:, 1] >= 0) & (q[:, 1] < H)
    def samp(img, fill):
        out = np.where(inside, img[yi, xi], fill).reshape(UU.shape)
        return out
    pic = samp(gray, 1.0)
    # model edges split by face: on the camera-facing face (cyan) or not (far face / side walls, purple), so a picture
    # edge is read against the face that draws it -- in an oblique view half of a plate's outline is its far face,
    # shifted by thickness x tan(tilt)
    ids, z, _ = bv.raster(geom, cam, W, H, mask, tri_map=True)
    Rm = np.array(cam["R"]); yy, xx = np.mgrid[0:H, 0:W]
    Q = np.stack([(xx + 0.5 - cam["c"][0]) / cam["k"], (cam["c"][1] - (yy + 0.5)) / cam["k"], np.where(np.isfinite(z), z, 0)], -1) @ Rm
    near = (ids >= 0) & ((Q - o) @ n > -0.8)
    pe = samp(bv.dilate(edges, 1), False); me = samp(bv.dilate(em & near, 1), False); mf = samp(bv.dilate(em & ~near, 1), False)
    h, w = UU.shape
    def grid(img):
        d = ImageDraw.Draw(img)
        for g in np.arange(np.ceil(U0 / 5) * 5, U1, 5):
            x = (g - U0) / s; d.line([(x, 0), (x, h)], fill=(0, 160, 0) if g else (0, 90, 0), width=1)
            d.text((x + 2, 2), "%g" % g, fill=(0, 120, 0))
        for g in np.arange(np.ceil(V0 / 5) * 5, V1, 5):
            y = (V1 - g) / s; d.line([(0, y), (w, y)], fill=(0, 160, 0) if g else (0, 90, 0), width=1)
            d.text((2, y + 2), "%g" % g, fill=(0, 120, 0))
        return img
    grid(Image.fromarray((pic * 255).astype(np.uint8)).convert("RGB")).save(os.path.join(HERE, "work", "rect_%s.png" % name))
    ov = np.full((h, w, 3), 255, np.uint8); ov[mf] = (190, 120, 230); ov[me] = (0, 170, 220); ov[pe] = (220, 0, 0)
    ov[pe & me] = (0, 0, 0); ov[pe & mf & ~me] = (110, 0, 140)
    grid(Image.fromarray(ov)).save(os.path.join(HERE, "work", "rect_%s_cmp.png" % name))
    print("frame origin", np.round(o, 3).tolist(), "U", np.round(u, 4).tolist(), "V", np.round(v, 4).tolist(), "N", np.round(n, 4).tolist(),
          "view tilt from N %.1f deg" % np.degrees(np.arccos(abs(fv.dot(n)))))


if __name__ == "__main__":
    main()
