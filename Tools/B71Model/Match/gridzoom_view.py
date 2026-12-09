"""python gridzoom_view.py VIEW IMG OUT x0 x1 y0 y1 zoom -- crop of any image at a matched view, with a mm grid in the
view's image plane (horizontal = p.rt, vertical = p.up, same origin as the model frame), for reading positions."""
import sys
from PIL import ImageDraw, ImageFont
from b71view import *
name, img, out = sys.argv[1:4]
x0, x1, y0, y1, Z = map(float, sys.argv[4:9])
v = load_views()[name]; k = v["cam"]["k"]; c = v["cam"]["c"]
fx = lambda x: c[0] + k * x; fy = lambda y: c[1] - k * y
im = Image.open(img if os.path.exists(img) else os.path.join(HERE, "..", "B7.1_manual_refs", img)).convert("RGB")
L, R = sorted((fx(x0), fx(x1))); T, B = sorted((fy(y0), fy(y1)))
cr = im.crop((int(L), int(T), int(R) + 1, int(B) + 1)); cr = cr.resize((int(cr.width * Z), int(cr.height * Z)), Image.LANCZOS)
d = ImageDraw.Draw(cr); f = ImageFont.load_default()
X = lambda x: (fx(x) - int(L)) * Z; Y = lambda y: (fy(y) - int(T)) * Z
for xi in range(int(min(x0, x1)), int(max(x0, x1)) + 1):
    d.line([(X(xi), 0), (X(xi), cr.height)], fill=(220, 0, 0) if xi % 5 == 0 else (170, 215, 255))
    if xi % 5 == 0: d.text((X(xi) + 2, 2), str(xi), fill=(0, 0, 200), font=f)
for yi in range(int(min(y0, y1)), int(max(y0, y1)) + 1):
    d.line([(0, Y(yi)), (cr.width, Y(yi))], fill=(220, 0, 0) if yi % 5 == 0 else (170, 215, 255))
    if yi % 5 == 0: d.text((2, Y(yi) + 2), "y" + str(yi), fill=(0, 0, 200), font=f)
cr.save(out); print(out, cr.size)
