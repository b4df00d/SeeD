"""Trace a part photo (top view, dark part on white) into an outline + window polygons, in photo pixels.
   python trace_part.py PHOTO.png OUT.json [--thr 232] [--eps 0.8] [--min-hole 150] [--fill x0,y0,x1,y1 ...]
--fill / --clear: boxes (px) forced to part / to background before tracing (--clear: e.g. a ball stud standing over a window).
Calibration (which pixels are the pins) is added to the json by hand or by the caller; B7.1_build.py maps the
pixels onto the arm's hardpoints."""
import sys, json, numpy as np
from PIL import Image, ImageDraw

def flood_background(bg):
    """bg pixels connected to the border."""
    H, W = bg.shape
    im = Image.fromarray(np.pad(np.where(bg, 255, 0), 1, constant_values=255).astype(np.uint8)).copy()
    ImageDraw.floodfill(im, (0, 0), 128)
    return np.asarray(im)[1:-1, 1:-1] == 128

def components(m):
    lab = np.zeros(m.shape, np.int32); n = 0
    H, W = m.shape
    for y0, x0 in zip(*np.nonzero(m)):
        if lab[y0, x0]:
            continue
        n += 1; st = [(y0, x0)]; lab[y0, x0] = n
        while st:
            y, x = st.pop()
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                v, u = y + dy, x + dx
                if 0 <= v < H and 0 <= u < W and m[v, u] and not lab[v, u]:
                    lab[v, u] = n; st.append((v, u))
    return lab, n

def trace(m):
    """Moore-neighbour boundary of the single blob in m -> [(x, y)] pixel centres, closed, clockwise in image."""
    H, W = m.shape
    mp = np.pad(m, 1)
    ys, xs = np.nonzero(mp)
    i = np.lexsort((xs, ys))[0]; start = (ys[i], xs[i])
    nb = [(-1, 0), (-1, 1), (0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1)]
    pts = [start]; cur = start; d = 6
    for _ in range(4 * m.size):
        for k in range(8):
            dd = (d + k) % 8
            q = (cur[0] + nb[dd][0], cur[1] + nb[dd][1])
            if mp[q]:
                cur = q; d = (dd + 5) % 8; break
        if cur == start:
            break
        pts.append(cur)
    return [(float(x - 1), float(y - 1)) for y, x in pts]

def rdp(p, eps):
    if len(p) < 3:
        return p
    a, b = np.array(p[0]), np.array(p[-1]); ab = b - a; L = np.hypot(*ab)
    cr = lambda u, v: u[0] * v[1] - u[1] * v[0]
    d = [abs(cr(ab, np.array(q) - a)) / L if L > 1e-9 else np.hypot(*(np.array(q) - a)) for q in p[1:-1]]
    i = int(np.argmax(d)) + 1
    if d[i - 1] > eps:
        return rdp(p[:i + 1], eps)[:-1] + rdp(p[i:], eps)
    return [p[0], p[-1]]

def simplify_closed(p, eps):
    k = len(p) // 2
    return rdp(p[:k + 1], eps)[:-1] + rdp(p[k:] + [p[0]], eps)[:-1]

def main():
    src, out = sys.argv[1], sys.argv[2]
    opt = lambda k, d: float(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    thr, eps, min_hole = opt("--thr", 232), opt("--eps", 0.8), opt("--min-hole", 150)
    im = np.asarray(Image.open(src).convert("RGB")).astype(float).mean(-1)
    part = im < thr
    if "--fill" in sys.argv:
        for b in sys.argv[sys.argv.index("--fill") + 1:]:
            if b.startswith("--"):
                break
            x0, y0, x1, y1 = map(int, b.split(","))
            part[y0:y1, x0:x1] = True
    if "--clear" in sys.argv:              # boxes (px) forced to background: a separate part over a window (ball stud)
        for b in sys.argv[sys.argv.index("--clear") + 1:]:
            if b.startswith("--"):
                break
            x0, y0, x1, y1 = map(int, b.split(","))
            part[y0:y1, x0:x1] = False
    outside = flood_background(~part)
    solid = ~outside
    lab, n = components(~part & solid)
    holes = []
    for k in range(1, n + 1):
        hm = lab == k
        if hm.sum() >= min_hole:
            holes.append(simplify_closed(trace(hm), eps))
    lab2, n2 = components(solid)
    big = max(range(1, n2 + 1), key=lambda k: (lab2 == k).sum())
    outline = simplify_closed(trace(lab2 == big), eps)
    res = {"photo": src, "size": [int(im.shape[1]), int(im.shape[0])], "thr": thr, "eps_px": eps,
           "outline": [[round(x, 1), round(y, 1)] for x, y in outline],
           "holes": [[[round(x, 1), round(y, 1)] for x, y in h] for h in holes]}
    json.dump(res, open(out, "w"), indent=0)
    print(f"outline {len(outline)} pts, {len(holes)} holes {[len(h) for h in holes]}")

if __name__ == "__main__":
    main()
