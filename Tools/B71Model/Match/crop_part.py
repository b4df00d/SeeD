"""python crop_part.py VIEW PART OUT [pad] [zoom]: the manual and the edge overlay around one part, stacked."""
import sys, json, numpy as np, b71view as bv
from PIL import Image
view, part, out = sys.argv[1:4]
pad = int(sys.argv[4]) if len(sys.argv) > 4 else 30; zoom = float(sys.argv[5]) if len(sys.argv) > 5 else 2
g = bv.Geom(); v = bv.load_views()[view]
P = g.V[np.unique(g.T[np.isin(g.tid, [i for i, n in enumerate(g.names) if bv.matches(n, [part])])])]
q = bv.project(v["cam"], P); box = (int(q[:, 0].min() - pad), int(q[:, 1].min() - pad), int(q[:, 0].max() + pad), int(q[:, 1].max() + pad))
m = Image.open(bv.os.path.join(bv.HERE, "..", "B7.1_manual_refs", v["ref"])).convert("RGB").crop(box)
e = Image.open(bv.os.path.join(bv.WORK, view + "_edges_thick.png")).convert("RGB").crop(box)
o = Image.new("RGB", (m.width, m.height * 2 + 4), "white"); o.paste(m, (0, 0)); o.paste(e, (0, m.height + 4))
o.resize((int(o.width * zoom), int(o.height * zoom))).save(out); print(box)
