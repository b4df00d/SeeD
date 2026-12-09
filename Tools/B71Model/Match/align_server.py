"""Alignment tool server:  python align_server.py [--port 8765]   then open http://localhost:8765/

Serves align/index.html + align/app.js and a small JSON API over the files the tool reads and writes:
  views.json            (read)  the manual views and their fitted cameras
  work/geom.npz         (read)  the model (export_geom.py; also carries the HP empties = the hardpoints it was built on)
  ../B7.1_manual_refs/  (read)  manual pictures;  ../B7.1_part_photos/ (read) part photos
  alignment.json        (read/write) the shared alignment data: photo layers, 3D points, axes, checks, proposed
                        hardpoints. Every save goes through a revision check (409 when the file changed meanwhile)
                        and leaves the previous file in work/align_backup/.
Model overlays (work/align_cache/<view>_edges_<stamp>.png) are generated on demand from geom.npz with the scorer's
own rasteriser + feature lines, so they are exactly what score.py compares."""
import sys, os, json, time, shutil, threading, mimetypes, hashlib, numpy as np
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, unquote, parse_qs
from PIL import Image
from b71view import *

ROOT = os.path.normpath(os.path.join(HERE, ".."))
REFS = os.path.join(ROOT, "B7.1_manual_refs")
PHOTOS = os.path.join(ROOT, "B7.1_part_photos")
APP = os.path.join(HERE, "align")
ALIGN = os.path.join(HERE, "alignment.json")
CACHE = os.path.join(WORK, "align_cache")
BACKUP = os.path.join(WORK, "align_backup")
GEOM = os.path.join(WORK, "geom.npz")
LOCK = threading.Lock()
_geom = {"stamp": None, "g": None}

def geom():
    st = os.path.getmtime(GEOM)
    if _geom["stamp"] != st:
        _geom["g"], _geom["stamp"] = Geom(GEOM), st
    return _geom["g"], st

def hardpoints():
    z = np.load(GEOM)
    if "hp_names" not in z:
        return {}
    return {str(n): {"p": [round(float(c), 4) for c in p], "axis_of": str(a)}
            for n, p, a in zip(z["hp_names"], z["hp_pos"], z["hp_axis_of"])}

def empty_alignment():
    return {"rev": 0, "layers": [], "points": [], "axes": [], "checks": [], "proposed_hardpoints": {}, "log": []}

def read_alignment():
    if not os.path.exists(ALIGN):
        return empty_alignment()
    a = json.load(open(ALIGN, encoding="utf-8"))
    for k, d in empty_alignment().items():
        a.setdefault(k, d)
    return a

def model_edges(view, cam=None):
    """Transparent PNG: model feature lines (cyan) and silhouette (blue) at the view's camera (or a proposed one) and picture size."""
    v = load_views()[view]
    if cam:
        v["cam"] = cam
    g, st = geom()
    os.makedirs(CACHE, exist_ok=True)
    stamp = f"{int(st)}_{hashlib.md5(json.dumps(v, sort_keys=True).encode()).hexdigest()[:8]}"
    out = os.path.join(CACHE, f"{view}_edges_{stamp}.png")
    if not os.path.exists(out):
        W, H = Image.open(os.path.join(REFS, v["ref"])).size
        ids, zz, tmap = raster(g, v["cam"], W, H, tri_mask(g, v), tri_map=True)
        fe = feature_edges(g, ids, zz, tmap, v["cam"]["k"])
        sil = ids >= 0
        outline = sil & ~(np.roll(sil, 1, 0) & np.roll(sil, -1, 0) & np.roll(sil, 1, 1) & np.roll(sil, -1, 1))
        rgba = np.zeros((H, W, 4), np.uint8)
        rgba[fe] = (0, 200, 255, 255)
        rgba[outline] = (0, 90, 255, 255)
        Image.fromarray(rgba, "RGBA").save(out)
        for f in os.listdir(CACHE):                              # drop the stale ones of this view (older model exports)
            if f.startswith(view + "_edges_") and not f.startswith(f"{view}_edges_{int(st)}_"):
                try: os.remove(os.path.join(CACHE, f))
                except OSError: pass
    return out

def safe_join(base, name):
    p = os.path.normpath(os.path.join(base, unquote(name)))
    if not p.startswith(os.path.normpath(base) + os.sep):
        raise PermissionError(name)
    return p

class H(BaseHTTPRequestHandler):
    def log_message(self, fmt, *a):
        pass

    def send(self, code, body, ctype="application/json"):
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode()
        elif isinstance(body, str):
            body = body.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def file(self, path):
        if not os.path.isfile(path):
            return self.send(404, {"error": "not found"})
        self.send(200, open(path, "rb").read(), mimetypes.guess_type(path)[0] or "application/octet-stream")

    def do_GET(self):
        u = urlparse(self.path); p = u.path
        try:
            if p in ("/", "/index.html"):
                return self.file(os.path.join(APP, "index.html"))
            if p.startswith("/app/"):
                return self.file(safe_join(APP, p[5:]))
            if p.startswith("/ref/"):
                return self.file(safe_join(REFS, p[5:]))
            if p.startswith("/photo/"):
                return self.file(safe_join(PHOTOS, p[7:]))
            if p.startswith("/shade/"):                          # render_views.py's shaded render of the view
                return self.file(safe_join(WORK, p[7:] + "_model.png"))
            if p.startswith("/edges/"):
                q = parse_qs(u.query)
                return self.file(model_edges(unquote(p[7:]), json.loads(q["cam"][0]) if "cam" in q else None))
            if p == "/api/state":
                views = load_views()
                for n, v in views.items():
                    try: v["size"] = list(Image.open(os.path.join(REFS, v["ref"])).size)
                    except OSError: v["size"] = None
                    sh = os.path.join(WORK, n + "_model.png")
                    v["shade_mtime"] = os.path.getmtime(sh) if os.path.exists(sh) else None
                photos = {}
                for f in sorted(os.listdir(PHOTOS)):
                    if f.lower().endswith((".png", ".jpg", ".jpeg")):
                        photos[f] = list(Image.open(os.path.join(PHOTOS, f)).size)
                return self.send(200, {"views": views, "alignment": read_alignment(), "hardpoints": hardpoints(),
                                       "photos": photos, "geom_mtime": os.path.getmtime(GEOM)})
            if p == "/api/rev":
                a = read_alignment()
                return self.send(200, {"rev": a["rev"], "geom_mtime": os.path.getmtime(GEOM)})
            return self.send(404, {"error": "not found"})
        except PermissionError:
            return self.send(403, {"error": "forbidden"})
        except Exception as e:                                   # report, keep serving
            return self.send(500, {"error": repr(e)})

    def do_POST(self):
        u = urlparse(self.path)
        n = int(self.headers.get("Content-Length", 0))
        body = json.loads(self.rfile.read(n) or b"{}")
        if u.path == "/api/alignment":
            with LOCK:
                cur = read_alignment()
                if body.get("rev") != cur["rev"]:
                    return self.send(409, {"error": "alignment.json changed since you loaded it", "rev": cur["rev"]})
                if os.path.exists(ALIGN):
                    os.makedirs(BACKUP, exist_ok=True)
                    shutil.copy(ALIGN, os.path.join(BACKUP, time.strftime("alignment_%Y%m%d_%H%M%S.json")))
                    bk = sorted(os.listdir(BACKUP))
                    for f in bk[:-200]:
                        os.remove(os.path.join(BACKUP, f))
                body["rev"] = cur["rev"] + 1
                body["saved"] = time.strftime("%Y-%m-%d %H:%M:%S")
                tmp = ALIGN + ".tmp"
                json.dump(body, open(tmp, "w", encoding="utf-8"), indent=1)
                os.replace(tmp, ALIGN)
                return self.send(200, {"rev": body["rev"]})
        return self.send(404, {"error": "not found"})

if __name__ == "__main__":
    port = int(sys.argv[sys.argv.index("--port") + 1]) if "--port" in sys.argv else 8765
    print(f"alignment tool: http://localhost:{port}/", flush=True)
    ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
