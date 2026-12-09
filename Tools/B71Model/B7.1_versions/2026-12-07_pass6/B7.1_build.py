# B7.1 geometry model builder (Team Associated RC10B7.1 Team Kit, carpet manual 1/22/2026).
#
#   blender -b --factory-startup --python B7.1_build.py -- <base.rcsetup> <overlay.rcsetup> <out.blend> [render dir]
#
# Suspension and steering are built ON the RCBuggyGeometry hardpoints (base file, then the overlay's keys win),
# so the model and the SeeD sim agree by construction. Everything the hardpoints don't pin down (chassis
# outline, bulkhead, towers, top plate, rack, servo, gearbox) is fitted around them using the manual:
# 22.5 deg kick-up, 34 mm front inner / 26 mm front outer / 49.5 mm rear inner hinge pins, 78 mm arms,
# 3.5 mm turnbuckles with ~22.4 mm ball cups, 13 mm big-bore shocks (bodies 23 / 27.5 mm), 69 mm CVA bones.
#
# Frame: built in the SeeD model frame (mm, +X right, +Y up, +Z forward, origin = ground of the design pose),
# written out in the "Load visual" convention (RCBuggy.h): Blender +X = car's left, front toward -Y, +Z up, metres.
# One object per moving part, named like RCBuggyPartName ("Front Left Lower Arm"...), rigid parts under "Chassis".

import bpy, bmesh, math, sys, os
from mathutils import Vector, Matrix

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
BASE, OVER, OUT_BLEND = argv[0], argv[1], argv[2]
RENDER_DIR = argv[3] if len(argv) > 3 else None

# ------------------------------------------------------------------------------------------------ setup files
def parse(path):
    d, sec = {}, None
    for line in open(path, encoding="utf-8"):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("["):
            sec = line.strip("[]")
            continue
        if "=" in line:
            k, v = line.split("=", 1)
            try:
                d[(sec, k.strip())] = [float(x) for x in v.split()]
            except ValueError:
                pass
    return d

G = {}
for src in (parse(BASE), parse(OVER)):
    for (sec, k), v in src.items():
        if sec == "RCBuggyGeometry":
            G[k] = v
SETUP = parse(BASE)

def P(k):  return Vector(G[k]) * 1000.0           # point, mm
def D(k):  return Vector(G[k]).normalized()        # direction

CB = G["chassisBottom"][0] * 1000.0
PLATE = 2.5
TOP = CB + PLATE
X1, Y1, Z1 = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))

report = {}

# Front shock bottom was never measured: carry the base file's point along with the arm, base arm -> final arm.
def arm_frame(li, lo, ax):
    x = ax.normalized()
    y = lo - li
    y = (y - x * y.dot(x)).normalized()
    return li, (x, y, x.cross(y))

base = {k[1]: v for k, v in parse(BASE).items() if k[0] == "RCBuggyGeometry"}
o0, e0 = arm_frame(Vector(base["frontLowerInner"]) * 1000, Vector(base["frontLowerOuter"]) * 1000, Vector(base["frontLowerAxis"]))
o1, e1 = arm_frame(P("frontLowerInner"), P("frontLowerOuter"), D("frontLowerAxis"))
sb = Vector(base["frontShockBottom"]) * 1000 - o0
loc = [sb.dot(e) for e in e0]
G["frontShockBottom"] = list((o1 + e1[0] * loc[0] + e1[1] * loc[1] + e1[2] * loc[2]) / 1000.0)

# ------------------------------------------------------------------------------------------------ manual layer
# Measurements taken on the manual's own CAD renders (90046 carpet manual 1/22/2026), see B7.1_model_report.md:
#   [TV] p.19 Bag 10 Step 2, whole car seen from above: 2.50 px/mm from the camber links (front ball spacing
#        450 px = 2 x 90.8 mm, rear link 178.5 px = 71.24 mm); checked: wheelbase 690 px = 276.0 mm (measured 276.7).
#   [FV] p.24 setup sheet, front suspension view (= p.18 Bag 9 Step 7 bottom right), orthographic but looking along
#        the front sub-assembly's 22.5 deg hinge axis, NOT the car's: image "up" is the car's up tilted back by the
#        kick-up, so a height read in it mixes y and z (solved below with the point's z). 10.0 px/mm from the front axle flange
#        (120 px; 12.0 mm in [TV]); checked: camber ball 25.7 mm above the outer pin (measured 25.7), ball x 90.9
#        (measured 90.8), shock hole x 30.2 ([TV] shock cap x 30.4).
#   [RV] p.24 setup sheet, rear suspension view: 8.8 px/mm from the 78 mm arm pin-to-pin (outer pin -> arm-mount
#        pill, 687 px) and the 12 mm wheel hex across flats (104 px); checked: hub ball 29.8 mm above / 4.3 mm
#        inboard of the outer pin (measured 29.6 / 6.2).
#   Chassis points (tower holes) are taken relative to chassis features, arm points relative to the outer pin,
#   since the CAD pose's arm angle differs from the design pose (front ~3 mm, rear ~4 mm more bump at the hub).
MANUAL = {}   # key -> (old value mm, new value mm, source note)
def manual(key, v, note):
    old = Vector(G[key]) * 1000.0
    if key in MANUAL:                                  # a second correction: keep the original value, chain the notes
        old, note = MANUAL[key][0], MANUAL[key][2] + "; then " + note
    G[key] = list(Vector(v) / 1000.0)
    MANUAL[key] = (old, Vector(v), note)

DEG = math.pi / 180.0
fO = P("frontLowerOuter")
fW = P("frontWheelCenter")
# B7.1 caster/steering block from [FV], placed on the measured outer hinge pin (the setup file's hub was the B5 one)
FV_AXLE_UP, FV_KP_OUT = 12.4, 12.2
CASTER = 25.0          # 22.5 kick-up + 2.5 caster insert (manual p.9 Bag 3 Step 2, p.24)
TRAIL = 3.0            # "3 Trail" steering block 92576 (manual p.8 Bag 3 Step 1, p.24 "KPI 0 3 Trail")
FV_VIEW = D("frontLowerAxis").normalized()                       # [FV] looks along the front hinge axis
FV_UP = (Vector((0, 1, 0)) - FV_VIEW * FV_VIEW.y).normalized()    # its image "up"
def fv_y(img_up, z):
    """y of a point whose [FV] image height above the outer pin is img_up, given its z."""
    return fO.y + (img_up - (z - fO.z) * FV_UP.z) / FV_UP.y
wy = fv_y(FV_AXLE_UP, fW.z)
manual("frontWheelCenter", (fW.x, wy, fW.z), "[FV] axle 12.4 mm above the outer hinge pin in the hinge-axis view (setup file: B5 hub)")
kdir = Vector((0, math.cos(CASTER * DEG), -math.sin(CASTER * DEG)))
kp = Vector((fO.x + FV_KP_OUT, wy, fW.z + TRAIL))
def on_kp(img_up):
    return kp + kdir * ((img_up - (kp - fO).dot(FV_UP)) / kdir.dot(FV_UP))
manual("frontKingpinBottom", on_kp(-1.0), "[FV] kingpin 12.2 mm outboard of the outer pin; 25 deg caster, KPI 0, axle 3 mm behind it")
manual("frontKingpinTop", on_kp(24.0), "[FV] as kingpin bottom; caster block spans -3.1..+26.9 mm about the outer pin (hinge-axis view)")
_sb = Vector((65.7, fv_y(-6.3, P("frontShockBottom").z), P("frontShockBottom").z))
_sb += FV_VIEW * (2.5 - (_sb - P("frontWheelCenter")).dot(FV_VIEW))     # [SV] p.15: the arm's shock slot is centred 2.5 mm ahead of the axle along the kick
manual("frontShockBottom", tuple(_sb), "[FV] arm hole C ('use outer hole', p.18; p.24 overlay dot): 26.2 mm inboard, 6.3 mm below the outer pin (hinge-axis view); [SV] p.15 shock slot 2.5 mm ahead of the axle along the hinge axis")
manual("frontShockTop", (30.2, fv_y(53.6, 142.0), 142.0), "[FV] tower hole 2 of 3: x 30.2; 50.4 mm above the outer pin + 3.2 mm CAD-pose correction (hinge-axis view); [TV] z of the shock cap")
# the measured file's front heights were read the same way (zoomed photos of the front sub-assembly, along its
# hinge axis): re-solve them with their (assumed) z. The inner pin height was assumed, not measured: kept.
for key in ("frontUpperInner", "frontUpperOuter", "frontTieOuter"):
    q = P(key)
    manual(key, (q.x, fv_y(q.y - fO.y, q.z), q.z), "[measured file] height above the outer pin read along the hinge axis (sub-assembly frame)")
# [SV] p.15 Bag 8 Step 2 looks down the sub-assembly's "up" (square to the kick-up), so it gives x and the position
# ALONG the hinge axis; [FV] gives the height across it. Each ball keeps its [FV]/measured height and slides along the
# hinge axis to where [SV] draws it (mm ahead of the axle; screw-head / ball centres, left-right averaged, 8x zooms).
# The steering links are still loose at that step (drawn exploded above the car): only fitted parts were read.
SV_ALONG = {"frontUpperOuter": (None, 14.25, "camber link outer screw"),
            "frontUpperInner": (None, 17.85, "camber link inner screw"),
            "frontTieOuter": (None, -18.7, "steering arm ballstud head (x 91.9 = measured)"),
            "frontTieInner": (21.4, -22.9, "rack ballstud ball, x 21.4 (b71 8: 21.0)")}
_W = P("frontWheelCenter")
for key, (x_, along, what) in SV_ALONG.items():
    q = P(key)
    q = q + FV_VIEW * (along - (q - _W).dot(FV_VIEW))
    if x_ is not None:
        q.x = x_
    manual(key, tuple(q), f"[SV] p.15 {what}: {along:+.1f} mm along the hinge axis from the axle")
# p.15 steering: posts at x +-10.6, 8.2 mm behind the axle along the kick; bellcranks reach 21.8 mm straight back to
# the rack pins; the rack crosses there and carries the tie-rod ballstuds lying forward, balls 7.1 mm ahead of the
# pins at x +-21.4. A parallelogram: each tie-rod ball moves like a point on a 21.8 mm crank whose (equivalent)
# pivot sits 21.8 mm ahead of it -- the sim's frontBellcrankPivot. b71 8's pivot is already there (x 21.4, -0.8 mm
# along the kick vs -1.1 from [SV]): kept, only the radius grows with the tie-rod ball move.
BC_POST_X, BC_POST_ALONG, BC_ARM, TI_AHEAD_OF_PIN = 10.6, -8.2, 21.8, 7.1
# the bellcranks sit on the sub-assembly too: their pivot axis is square to the kick-up, not vertical
AXES = {"frontBellcrankAxis": (list(G["frontBellcrankAxis"]), list(FV_UP), "bellcrank posts square to the 22.5 deg kick-up (front sub-assembly)")}
for key, (old, new, note) in AXES.items():
    G[key] = new
# [RV]: the 69 mm bone runs almost level (3 deg down inward) and enters the outdrive at x ~26; extended to the
# b71 8 joint x (15.1, inside the cup) it sits 4.6 mm below the axle line. The p.24 CAD pose has the chassis 3.5 mm
# lower than the design pose relative to the outer pin (both tower-hole sets show it), so in the chassis frame y 40.6.
manual("driveshaftInner", (P("driveshaftInner").x, 40.6, P("driveshaftInner").z), "[RV] bone line extended to the joint: 4.6 mm below the axle, chassis frame (was 52.8, b71 8, unmeasured)")
manual("rearShockTop", (32.9, 94.5, -100.5), "[RV] tower hole 2 of 4 (kit, p.13): 15.8 mm outboard / 65.2 mm above the inner arm pin (pill); [TV] shock axis 24 mm ahead of the axle")
manual("rearShockBottom", (78.5, 25.1, -100.5), "[RV] arm hole C (p.18, p.24 overlay dot): 17.5 mm inboard / 6.0 mm below the outer pin; [TV] z")

# Optional: write the geometry as a partial SeeD setup (env B71_SETUP_OUT): the overlay file's keys + the manual layer
SETUP_OUT = os.environ.get("B71_SETUP_OUT")
if SETUP_OUT:
    over_keys = [k for (sec, k) in parse(OVER) if sec == "RCBuggyGeometry"]
    keys = over_keys + [k for k in MANUAL if k not in over_keys] + [k for k in AXES if k not in over_keys]
    def fmt(v):
        return " ".join(repr(float(f"{c:.7g}")) for c in v)
    with open(SETUP_OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("# SeeD RC buggy setup -- [section] then key = value, '#' comments.\n")
        f.write("# Loading is partial: keys left out keep the car's current values.\n")
        f.write("# B7.1 kit geometry: '" + os.path.basename(OVER) + "' + measurements on the kit manual's CAD renders\n")
        f.write("# (G:\\Work\\RCProj\\Source\\RC\\B7.1_model_report.md, written by B7.1_build.py). Geometry only.\n")
        for k, (o, n, note) in MANUAL.items():
            f.write(f"# {k}: {note}\n")
        for k, (o, n, note) in AXES.items():
            f.write(f"# {k}: {note}\n")
        f.write("\n[RCBuggyGeometry]\n")
        for k in keys:
            f.write(f"{k} = {fmt(G[k])}\n")
    print("B71SETUP " + SETUP_OUT)

# ------------------------------------------------------------------------------------------------ materials
MATS = {
    "alu":      ((0.62, 0.64, 0.68, 1), 1.0, 0.30),
    "plastic":  ((0.035, 0.035, 0.04, 1), 0.0, 0.45),
    "carbon":   ((0.06, 0.06, 0.07, 1), 0.0, 0.25),
    "steel":    ((0.75, 0.75, 0.78, 1), 1.0, 0.20),
    "tin":      ((0.80, 0.62, 0.22, 1), 1.0, 0.25),
    "blue":     ((0.05, 0.22, 0.75, 1), 1.0, 0.30),
    "tire":     ((0.02, 0.02, 0.02, 1), 0.0, 0.85),
    "wheel":    ((0.85, 0.85, 0.82, 1), 0.0, 0.40),
    "spring":   ((0.42, 0.20, 0.55, 1), 0.5, 0.35),
    "servo":    ((0.12, 0.12, 0.13, 1), 0.0, 0.50),
    "battery":  ((0.10, 0.10, 0.11, 1), 0.0, 0.40),
    "motor":    ((0.20, 0.22, 0.25, 1), 1.0, 0.35),
    "gear":     ((0.85, 0.85, 0.85, 1), 0.0, 0.50),
}
def get_mat(name):
    m = bpy.data.materials.get(name)
    if m:
        return m
    col, metal, rough = MATS[name]
    m = bpy.data.materials.new(name)
    m.diffuse_color = col
    m.metallic = metal
    m.roughness = rough
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = col
        bsdf.inputs["Metallic"].default_value = metal
        bsdf.inputs["Roughness"].default_value = rough
    return m

# ------------------------------------------------------------------------------------------------ geometry kit
def frame(axis):
    w = axis.normalized()
    a = Y1 if abs(w.y) < 0.9 else X1
    u = a.cross(w).normalized()
    return u, w.cross(u), w

# -- 2D outlines (lists of (x, y) tuples), used for plates: filleted polygons, circles, slots, hulls of bosses
def V2(p):
    return Vector((p[0], p[1]))

def dedupe(loop):
    out = []
    for p in loop:
        if not out or abs(p[0] - out[-1][0]) > 1e-6 or abs(p[1] - out[-1][1]) > 1e-6:
            out.append((p[0], p[1]))
    if len(out) > 2 and abs(out[0][0] - out[-1][0]) < 1e-6 and abs(out[0][1] - out[-1][1]) < 1e-6:
        out.pop()
    return out

def fillet(poly, r, seg=5):
    """Round every corner of a polygon (r: one radius or one per vertex; clamped to the edge lengths)."""
    n = len(poly)
    rs = list(r) if isinstance(r, (list, tuple)) else [r] * n
    out = []
    for i in range(n):
        p0, p1, p2 = V2(poly[i - 1]), V2(poly[i]), V2(poly[(i + 1) % n])
        e0, e1 = p0 - p1, p2 - p1
        if rs[i] <= 0 or e0.length < 1e-6 or e1.length < 1e-6:
            out.append(p1)
            continue
        d0, d1 = e0.normalized(), e1.normalized()
        ang = math.acos(max(-1.0, min(1.0, d0.dot(d1))))
        if ang < 1e-3 or ang > math.pi - 1e-3:
            out.append(p1)
            continue
        t = min(rs[i] / math.tan(ang / 2), e0.length * 0.49, e1.length * 0.49)
        re = t * math.tan(ang / 2)
        c = p1 + (d0 + d1).normalized() * (re / math.sin(ang / 2))
        a, b = p1 + d0 * t, p1 + d1 * t
        A0 = math.atan2(a.y - c.y, a.x - c.x)
        A1 = math.atan2(b.y - c.y, b.x - c.x)
        dA = (A1 - A0 + math.pi) % (2 * math.pi) - math.pi
        for k in range(seg + 1):
            A = A0 + dA * k / seg
            out.append(c + Vector((math.cos(A), math.sin(A))) * re)
    return [(p.x, p.y) for p in out]

def circle(c, r, n=20):
    return [(c[0] + r * math.cos(2 * math.pi * i / n), c[1] + r * math.sin(2 * math.pi * i / n)) for i in range(n)]

def stadium(a, b, r, n=10):
    a, b = V2(a), V2(b)
    d = b - a
    ang = math.atan2(d.y, d.x) if d.length > 1e-6 else 0.0
    pts = [(b.x + r * math.cos(ang - math.pi / 2 + math.pi * k / n), b.y + r * math.sin(ang - math.pi / 2 + math.pi * k / n)) for k in range(n + 1)]
    pts += [(a.x + r * math.cos(ang + math.pi / 2 + math.pi * k / n), a.y + r * math.sin(ang + math.pi / 2 + math.pi * k / n)) for k in range(n + 1)]
    return pts

def hull(circles, n=28):
    """Convex outline round a set of bosses [((x, y), r), ...]: the shape of a lever, ear or link plate."""
    pts = set()
    for c, r in circles:
        for x, y in circle(c, r, n):
            pts.add((round(x, 5), round(y, 5)))
    pts = sorted(pts)
    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, up = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 1e-9:
            lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(up) >= 2 and cross(up[-2], up[-1], p) <= 1e-9:
            up.pop()
        up.append(p)
    return lo[:-1] + up[:-1]

def mirror_x(half):
    """Right half of a symmetric outline (ordered, from the top centre round to the bottom centre) -> whole outline."""
    return list(half) + [(-x, y) for x, y in reversed(half)]

def strip(pts, w):
    """Band w wide along a polyline (mitred joints)."""
    P_ = [V2(p) for p in pts]
    n = len(P_)
    L, R = [], []
    for i in range(n):
        if i == 0 or i == n - 1:
            d = (P_[1] - P_[0]) if i == 0 else (P_[-1] - P_[-2])
            d.normalize()
            nr, m = Vector((-d.y, d.x)), 1.0
        else:
            d0 = (P_[i] - P_[i - 1]).normalized()
            d1 = (P_[i + 1] - P_[i]).normalized()
            n0, n1 = Vector((-d0.y, d0.x)), Vector((-d1.y, d1.x))
            nr = (n0 + n1).normalized()
            m = 1.0 / max(0.3, nr.dot(n0))
        L.append(P_[i] + nr * (w / 2 * m))
        R.append(P_[i] - nr * (w / 2 * m))
    return [(p.x, p.y) for p in L + list(reversed(R))]

def inset_tri(a, b, c, d):
    """Triangle shrunk by d about its incentre (a window between ribs d wide)."""
    A, B, C = V2(a), V2(b), V2(c)
    la, lb, lc = (B - C).length, (C - A).length, (A - B).length
    p = la + lb + lc
    I = (A * la + B * lb + C * lc) / p
    area = abs((B - A).x * (C - A).y - (B - A).y * (C - A).x) / 2
    rin = area / (p / 2)
    k = max(0.05, (rin - d) / rin)
    return [tuple(I + (Q - I) * k) for Q in (A, B, C)]

class Part:
    def __init__(self, name):
        self.name, self.bm, self.mats, self.cuts = name, bmesh.new(), [], None
    def _mi(self, mat):
        if mat not in self.mats:
            self.mats.append(mat)
        return self.mats.index(mat)
    def _tag(self, faces, mat, smooth):
        mi = self._mi(mat)
        for f in faces:
            f.material_index = mi
            f.smooth = smooth
        return faces
    def cut(self):
        """Solids built on this Part are subtracted from the owner (exact boolean) when it is emitted."""
        if self.cuts is None:
            self.cuts = Part(self.name + " cut")
        return self.cuts

    def lathe(self, p0, axis, prof, mat, seg=24, loop=False, smooth=True):
        bm = self.bm
        u, v, w = frame(axis)
        angs = [2 * math.pi * i / seg for i in range(seg)]
        rings = []
        for r, t in prof:
            c = p0 + w * t
            if r <= 1e-9:
                rings.append([bm.verts.new(c)])
            else:
                rings.append([bm.verts.new(c + (u * math.cos(a) + v * math.sin(a)) * r) for a in angs])
        pairs = [(i, i + 1) for i in range(len(rings) - 1)] + ([(len(rings) - 1, 0)] if loop else [])
        faces = []
        for i, j in pairs:
            A, B = rings[i], rings[j]
            if len(A) == 1 and len(B) == 1:
                continue
            for k in range(seg):
                k1 = (k + 1) % seg
                if len(A) == 1:
                    faces.append(bm.faces.new((A[0], B[k], B[k1])))
                elif len(B) == 1:
                    faces.append(bm.faces.new((A[k], A[k1], B[0])))
                else:
                    faces.append(bm.faces.new((A[k], A[k1], B[k1], B[k])))
        return self._tag(faces, mat, smooth)

    def cyl(self, p0, p1, r, mat, seg=20):
        d = p1 - p0
        L = d.length
        if L < 1e-6:
            return []
        return self.lathe(p0, d, [(0, 0), (r, 0), (r, L), (0, L)], mat, seg)

    def tube(self, p0, p1, ri, ro, mat, seg=32):
        d = p1 - p0
        return self.lathe(p0, d, [(ri, 0), (ro, 0), (ro, d.length), (ri, d.length)], mat, seg, loop=True)

    def sphere(self, c, r, mat, seg=16, rings=8):
        prof = [(r * math.sin(math.pi * i / rings), -r * math.cos(math.pi * i / rings)) for i in range(rings + 1)]
        prof[0] = (0, -r); prof[-1] = (0, r)
        return self.lathe(c, Y1, prof, mat, seg)

    def prism(self, poly, origin, U, V, N, t0, t1, mat, smooth=False):
        bm = self.bm
        b = [bm.verts.new(origin + U * a + V * c + N * t0) for a, c in poly]
        t = [bm.verts.new(origin + U * a + V * c + N * t1) for a, c in poly]
        faces = [bm.faces.new(list(reversed(b))), bm.faces.new(t)]
        n = len(poly)
        for i in range(n):
            j = (i + 1) % n
            faces.append(bm.faces.new((b[i], b[j], t[j], t[i])))
        return self._tag(faces, mat, smooth)

    def plate(self, outline, holes, origin, U, V, N, t0, t1, mat, bev=0.45):
        """Machined/moulded plate: outline with through holes (even-odd), extruded t0..t1 along N, edges rounded.
        Built as a filled 2D curve (extrude + round bevel) and baked to a mesh."""
        t = t1 - t0
        b = max(0.0, min(bev, t * 0.3))
        cu = bpy.data.curves.new("_plate", "CURVE")
        cu.dimensions = "2D"
        cu.fill_mode = "BOTH"
        cu.extrude = t / 2 - b
        cu.bevel_depth = b
        cu.bevel_resolution = 2
        for loop in [outline] + list(holes):
            loop = dedupe(loop)
            sp = cu.splines.new("POLY")
            sp.points.add(len(loop) - 1)
            for i, (x, y) in enumerate(loop):
                sp.points[i].co = (x, y, 0.0, 1.0)
            sp.use_cyclic_u = True
        ob = bpy.data.objects.new("_plate", cu)
        bpy.context.scene.collection.objects.link(ob)
        dg = bpy.context.evaluated_depsgraph_get()
        dg.update()
        me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
        bpy.data.objects.remove(ob)
        bpy.data.curves.remove(cu)
        tm = bmesh.new()
        tm.from_mesh(me)
        bpy.data.meshes.remove(me)
        zc = (t0 + t1) / 2
        vm = {v: self.bm.verts.new(origin + U * v.co.x + V * v.co.y + N * (v.co.z + zc)) for v in tm.verts}
        faces = []
        for f in tm.faces:
            try:
                faces.append(self.bm.faces.new([vm[v] for v in f.verts]))
            except ValueError:
                pass
        tm.free()
        return self._tag(faces, mat, True)

    def bar(self, p0, p1, up, w, h, mat):
        """Rectangular bar p0 -> p1, w wide (perpendicular to up), h tall (along up)."""
        d = p1 - p0
        L = d.length
        if L < 1e-6:
            return []
        N = d / L
        V = (up - N * up.dot(N)).normalized()
        U = V.cross(N)
        return self.prism([(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)], p0, U, V, N, 0, L, mat)

    def box(self, lo, hi, mat):
        c = (lo + hi) / 2
        return self.bar(Vector((c.x, c.y, lo.z)), Vector((c.x, c.y, hi.z)), Y1, hi.x - lo.x, hi.y - lo.y, mat)

    def helix(self, p0, p1, R, wr, turns, mat, per_turn=28, tseg=10):
        bm = self.bm
        u, v, w = frame(p1 - p0)
        L = (p1 - p0).length
        n = int(turns * per_turn) + 1
        pts = []
        for i in range(n):
            f = i / (n - 1)
            a = 2 * math.pi * turns * f
            pts.append(p0 + w * (L * f) + (u * math.cos(a) + v * math.sin(a)) * R)
        rings = []
        for i, c in enumerate(pts):
            T = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized()
            fu, fv, _ = frame(T)
            rings.append([bm.verts.new(c + (fu * math.cos(2 * math.pi * k / tseg) + fv * math.sin(2 * math.pi * k / tseg)) * wr)
                          for k in range(tseg)])
        faces = []
        for i in range(n - 1):
            A, B = rings[i], rings[i + 1]
            for k in range(tseg):
                k1 = (k + 1) % tseg
                faces.append(bm.faces.new((A[k], A[k1], B[k1], B[k])))
        faces.append(bm.faces.new(list(reversed(rings[0]))))
        faces.append(bm.faces.new(rings[-1]))
        return self._tag(faces, mat, True)

    # a turnbuckle link between two ball centres: moulded ball cups and a steel turnbuckle with wrench flats
    def link(self, a, b, cup=22.4, head=4.6, neck=3.4, rod=1.75):
        d = b - a
        L = d.length
        n = d / L
        c = min(cup, L / 2 - 0.5)
        self.cyl(a + n * (c - 2), b - n * (c - 2), rod, "steel", 12)
        gap = L - 2 * c
        if gap > 9.0:
            mid = (a + b) / 2
            self.cyl(mid - n * 3.0, mid + n * 3.0, rod + 0.75, "steel", 6)          # turnbuckle wrench flats
        for p, s in ((a, 1), (b, -1)):
            self.sphere(p, head, "plastic", 20, 10)
            self.lathe(p, n * s, [(0, 2.0), (neck + 0.3, 2.0), (neck + 0.3, 3.2), (neck, 4.2), (neck - 0.25, c - 1.4),
                                  (neck + 0.15, c - 0.9), (neck + 0.15, c), (0, c)], "plastic", 20)
        return gap   # visible rod (turnbuckle gap)

    def ballstud(self, ball, toward, length=7.0):
        """Ball at `ball`, shank running `length` mm along `toward` (into the part it screws into)."""
        t = toward.normalized()
        self.sphere(ball, 2.9, "steel", 16, 8)
        self.lathe(ball, t, [(0, 1.5), (2.2, 2.4), (3.0, 3.0), (3.0, 3.8), (1.6, 3.8), (1.6, length), (0, length)], "steel", 16)

# SeeD model frame (mm, left-handed) -> Blender (m): bx = -x, by = -z, bz = y
CONV = Matrix(((-0.001, 0, 0, 0), (0, 0, -0.001, 0), (0, 0.001, 0, 0), (0, 0, 0, 1)))

def emit(part, parent=None, collection=None, bevel=0.35):
    """Bake a Part into an object: optional boolean cuts, a small edge bevel (angle-limited, so the
    plates' rounded edges and the lathed curvature are left alone), then convert to the Load-visual frame."""
    bmesh.ops.recalc_face_normals(part.bm, faces=part.bm.faces)
    me = bpy.data.meshes.new(part.name)
    part.bm.to_mesh(me)
    part.bm.free()
    for m in part.mats:
        me.materials.append(get_mat(m))
    ob = bpy.data.objects.new(part.name, me)
    (collection or bpy.context.scene.collection).objects.link(ob)
    tmp = []
    if part.cuts is not None and len(part.cuts.bm.faces):
        bmesh.ops.recalc_face_normals(part.cuts.bm, faces=part.cuts.bm.faces)
        cme = bpy.data.meshes.new("_cut")
        part.cuts.bm.to_mesh(cme)
        part.cuts.bm.free()
        cob = bpy.data.objects.new("_cut", cme)
        bpy.context.scene.collection.objects.link(cob)
        cob.hide_render = True
        mod = ob.modifiers.new("cut", "BOOLEAN")
        mod.operation, mod.solver, mod.object = "DIFFERENCE", "EXACT", cob
        mod.use_self, mod.use_hole_tolerant = True, True
        tmp.append(cob)
    if bevel:
        mod = ob.modifiers.new("bevel", "BEVEL")
        mod.width, mod.segments = bevel, 2
        mod.limit_method, mod.angle_limit = "ANGLE", math.radians(40)
        mod.use_clamp_overlap = True
    if ob.modifiers:
        dg = bpy.context.evaluated_depsgraph_get()
        dg.update()
        new = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
        ob.modifiers.clear()
        old = ob.data
        ob.data = new
        bpy.data.meshes.remove(old)
        new.name = part.name
        for c in tmp:
            cm = c.data
            bpy.data.objects.remove(c)
            bpy.data.meshes.remove(cm)
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.transform(bm, matrix=CONV, verts=bm.verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces:
        f.smooth = True
    for e in bm.edges:
        e.smooth = len(e.link_faces) == 2 and e.calc_face_angle(0) <= math.radians(35)
    bm.to_mesh(ob.data)
    bm.free()
    if parent:
        ob.parent = parent
    return ob

# ------------------------------------------------------------------------------------------------ scene
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob)
col_car = bpy.data.collections.new("B7.1")
bpy.context.scene.collection.children.link(col_car)
col_hp = bpy.data.collections.new("Hardpoints")
bpy.context.scene.collection.children.link(col_hp)

chassis_root = bpy.data.objects.new("Chassis", None)
col_car.objects.link(chassis_root)

SIDES = ((+1, "Right"), (-1, "Left"))
def M(v, s):
    return Vector((v.x * s, v.y, v.z))

DEBUG = {}

# ================================================================================================ FRONT END
KICK = math.radians(22.5)
fa = D("frontLowerAxis")                      # kick-up direction (forward + up)
kick_meas = math.degrees(math.atan2(fa.y, fa.z))
report["front hinge pin kick-up (deg)"] = round(kick_meas, 2)

fLI = P("frontLowerInner")
# The 34 mm inner pin starts where its centre is 4.5 mm above the flat plate top (arm lug just clears the plate);
# the kick-up bends right there, so the bulkhead sits on it. Driven by the hardpoint's (unmeasured) pin height.
CLEAR = 4.5
s0_bend = (TOP + CLEAR - fLI.y) / fa.y
BEND_Z = (fLI + fa * s0_bend).z - 2.0
# [SV] p.15 Bag 8 Step 1 (camber links not fitted yet, so the arm's front bar shows; registered on Step 2 at 7.61 px/mm,
# NCC 0.83): the front arm spans -9.5 .. +22.5 mm along the hinge axis from the axle at its inner end and -8.0 .. +18.5
# at the outer clevis (26.5 = the 26 mm outer pin). Its front edge is a 5 mm bar (it lies under the camber link in
# Step 2, which the fifth pass mistook for the arm's edge). The 34 mm inner pin is centred on the inner span.
# (The web outline adds 2 mm round the corner points, so they sit 2 mm inside those edges.)
FA_IN, FA_OUT = (-9.5, 22.5), (-8.0, 18.5)
vLI = (fLI - P("frontWheelCenter")).dot(fa)
s0 = (FA_IN[0] + FA_IN[1]) / 2 - 17.0 - vLI
pin0 = fLI + fa * s0
pin1 = fLI + fa * (s0 + 34.0)
FA_T0 = FA_IN[0] + 2.0 - vLI
FA_T1 = FA_IN[1] - 2.0 - vLI
report["kick-up bend z (mm, from front axle)"] = round(BEND_Z - P("frontWheelCenter").z, 1)
report["front inner pin span z (mm)"] = (round(pin0.z, 1), round(pin1.z, 1))

kick_dir = Vector((0, math.sin(KICK), math.cos(KICK)))          # along the kick-up, forward
kick_up = Vector((0, math.cos(KICK), -math.sin(KICK)))          # kick-up plate normal
KICK_TIP_Z = 183.0                                              # [TV] bumper front at z 186.3
KICK_LEN = (KICK_TIP_Z - BEND_Z) / math.cos(KICK)
def on_kick(u, v=0.0):      # point on the kick-up TOP surface, u along it from the bend, v above it
    return Vector((0, TOP, BEND_Z)) + kick_dir * u + kick_up * v

# -------------------------------------------------------------- chassis plate (7075 alu, 2.5 mm), manual p.6
ch = Part("Chassis Plate")
REAR_END = -168.0
# [TV] outer edge of plate + side rails (z, half width): the rails sit on the plate edge and converge into the bulkhead
RAIL = [(-72.5, 54.4), (-32.5, 57.0), (27.5, 57.0), (47.5, 51.6), (67.5, 47.6), (87.5, 42.0), (103.5, 34.0), (123.5, 24.0)]
half = [(REAR_END + 4, 25.0), (-84.0, 25.0), (-77.0, 40.0)] + RAIL + [(BEND_Z, 22.0)]
poly = [(20.0, REAR_END)] + [(hw, z) for z, hw in half] + [(-hw, z) for z, hw in reversed(half)] + [(-20.0, REAR_END)]
ch_holes = [circle((0.0, z), 1.6, 16) for z in (-158.0, -140.0, -60.0, 45.0)]
ch_holes += [circle((s * 40.0, z), 1.6, 16) for s in (1, -1) for z in (-55.0, -10.0, 35.0)]
ch_holes += [circle((s * 12.0, 118.0), 1.6, 16) for s in (1, -1)]
ch.plate(fillet(poly, 3.0), ch_holes, Vector((0, 0, 0)), X1, Z1, Y1, CB, TOP, "alu", bev=0.3)
kpoly = [(22.0, 0), (21.0, KICK_LEN - 4), (17.0, KICK_LEN), (-17.0, KICK_LEN), (-21.0, KICK_LEN - 4), (-22.0, 0)]
ch.plate(fillet(kpoly, [0, 3, 3, 3, 3, 0]), [circle((s * 12.0, KICK_LEN - 7.0), 1.6, 16) for s in (1, -1)],
         Vector((0, TOP, BEND_Z)), X1, kick_dir, kick_up, -PLATE, 0.0, "alu", bev=0.3)
emit(ch, chassis_root, col_car)

foam = Part("Battery Foam")                     # the two foam strips on the battery bay (p.6 Bag 1)
for s in (1, -1):
    foam.plate(stadium((s * 29.6, -30.0), (s * 29.6, 30.0), 3.5), [], Vector((0, 0, 0)), X1, Z1, Y1, TOP, TOP + 1.0, "tire", bev=0.3)
emit(foam, chassis_root, col_car)

# 2S shorty LiPo, ULCG (p.20 Bag 10 Steps 3-4): laid ACROSS the car on the foam strips, ends just inside the side
# rails, clamped by the two "Standard" holders screwed on the rails (kit setting #2 = middle hole of each rail group,
# z -20.5 / +7.5). Shorty format 96 x 47 mm; ULCG height 18.5 mm (Tekin / Aerox spec sheets, see report).
BAT_L, BAT_W, BAT_H = 96.0, 47.0, 18.5
BAT_Z = (-20.5 + 7.5) / 2
BAT_Y0 = TOP + 1.0
bat = Part("Battery")
bat.plate(fillet([(-BAT_L / 2, BAT_Z - BAT_W / 2), (BAT_L / 2, BAT_Z - BAT_W / 2), (BAT_L / 2, BAT_Z + BAT_W / 2),
                  (-BAT_L / 2, BAT_Z + BAT_W / 2)], 3.0), [], Vector((0, 0, 0)), X1, Z1, Y1, BAT_Y0, BAT_Y0 + BAT_H, "battery", bev=1.0)
for x in (-6.0, 6.0):                                                         # 5 mm bullet plugs on the top, rear edge
    bat.lathe(Vector((x, BAT_Y0 + BAT_H, BAT_Z - BAT_W / 2 + 7.0)), Y1, [(0, 0), (3.6, 0), (3.6, 4.0), (2.4, 4.6), (0, 4.6)], "steel", 20)
emit(bat, chassis_root, col_car)
DEBUG["battery (mm, L x W x H, centre z, bottom y)"] = [BAT_L, BAT_W, BAT_H, BAT_Z, round(BAT_Y0, 2)]

bh = Part("Battery Holders")                     # "Standard" holder: bridge over the pack end, legs on the rail
HY = BAT_Y0 + BAT_H                              # underside of the bridge on the pack top
for s, _ in SIDES:
    xo, xi = s * 56.0, s * (BAT_L / 2 - 7.0)
    x0, x1 = sorted((xo, xi))
    bh.plate(fillet([(x0, -25.5), (x1, -25.5), (x1, 12.5), (x0, 12.5)], 3.0), [circle((s * 50.0, BAT_Z), 1.6, 16)],
             Vector((0, 0, 0)), X1, Z1, Y1, HY, HY + 3.0, "plastic", bev=0.5)
    for z in (-20.5, 7.5):                                                     # legs down to the rail top + screws
        bh.cyl(Vector((s * 53.5, TOP + 13.0, z)), Vector((s * 53.5, HY + 0.5, z)), 3.2, "plastic", 20)
        bh.lathe(Vector((s * 53.5, HY + 3.0, z)), Y1, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 16)
    tsc = Vector((s * 50.0, HY + 3.0, BAT_Z))                                  # thumb screw
    bh.lathe(tsc, Y1, [(0, 0), (4.5, 0), (4.5, 3.5), (3.8, 4.5), (0, 4.5)], "plastic", 24)
emit(bh, chassis_root, col_car)

# ESC + receiver (top photo of a built B7.1): side by side on the plate between the battery's front edge and the
# servo -- ESC (with fan) on the car's left, receiver on its right. Positions and footprints measured on the
# [TV] p.19 render, which draws both (the photo confirms the layout).
esc = Part("ESC")
EX, EZ, EW, ED, EH = -13.0, 52.0, 38.0, 32.0, 15.0           # [TV] p.19: x +5.6..-32, z 36..68
esc.plate(fillet([(EX - EW / 2, EZ - ED / 2), (EX + EW / 2, EZ - ED / 2), (EX + EW / 2, EZ + ED / 2), (EX - EW / 2, EZ + ED / 2)], 2.0),
          [], Vector((0, 0, 0)), X1, Z1, Y1, TOP, TOP + EH, "battery", bev=0.8)
fan = [(EX - 15.0, EZ - 15.0), (EX + 15.0, EZ - 15.0), (EX + 15.0, EZ + 15.0), (EX - 15.0, EZ + 15.0)]
esc.plate(fillet(fan, 3.0), [circle((EX, EZ), 12.0, 40)], Vector((0, 0, 0)), X1, Z1, Y1, TOP + EH, TOP + EH + 6.0, "motor", bev=0.6)
esc.lathe(Vector((EX, TOP + EH, EZ)), Y1, [(0, 0), (4.0, 0), (4.0, 4.5), (0, 4.5)], "motor", 24)     # fan hub
for k in range(7):                                                                                    # fan blades
    ang = 2 * math.pi * k / 7
    d = Vector((math.cos(ang), 0, math.sin(ang)))
    esc.bar(Vector((EX, TOP + EH + 2.5, EZ)) + d * 4.0, Vector((EX, TOP + EH + 2.5, EZ)) + d * 11.5, Y1, 1.2, 3.0, "motor")
for k in range(3):                                                                                    # motor wire posts
    esc.cyl(Vector((EX - 7.0 + 7.0 * k, TOP + EH - 2.0, EZ - ED / 2 - 1.0)), Vector((EX - 7.0 + 7.0 * k, TOP + EH - 2.0, EZ - ED / 2 - 4.0)), 2.0, "steel", 12)
emit(esc, chassis_root, col_car)
rx = Part("Receiver")
RX, RZ, RWD, RD, RH_ = 21.0, 56.0, 19.0, 24.0, 11.0       # [TV] p.19: x 30.8..11.6, z 44..68
rx.plate(fillet([(RX - RWD / 2, RZ - RD / 2), (RX + RWD / 2, RZ - RD / 2), (RX + RWD / 2, RZ + RD / 2), (RX - RWD / 2, RZ + RD / 2)], 1.5),
         [], Vector((0, 0, 0)), X1, Z1, Y1, TOP, TOP + RH_, "battery", bev=0.6)
for i in range(3):                                                                                    # servo/ESC plug pins
    for j in range(2):
        rx.box(Vector((RX - 5.0 + 3.5 * i - 1.2, TOP + RH_, RZ + 4.0 + 3.0 * j - 1.0)), Vector((RX - 5.0 + 3.5 * i + 1.2, TOP + RH_ + 1.0, RZ + 4.0 + 3.0 * j + 1.0)), "steel")
emit(rx, chassis_root, col_car)
DEBUG["ESC / receiver centre (x, z), battery front z"] = [[EX, EZ], [RX, RZ], BAT_Z + BAT_W / 2]

# -------------------------------------------------------------- front bulkhead, pins, ballstud mount, bumper
bk = Part("Front Bulkhead")
v_pin = (fLI - on_kick(0)).dot(kick_up)          # pin centre height above the kick-up surface
u0 = (pin0 - on_kick(0)).dot(kick_dir)
u1 = (pin1 - on_kick(0)).dot(kick_dir)
report["front inner pin above kick-up (mm)"] = round(v_pin, 2)
BK_TOP = 51.0
# core block: sloped bottom on the kick-up, flat top, chamfered nose, between the arms
def kick_profile(ua, ub, top_y):
    a, b = on_kick(ua), on_kick(ub)
    return [(a.z, a.y), (b.z, b.y), (b.z, top_y), (a.z, top_y)]
pa, pb, _, _ = kick_profile(max(u0 - 1.0, 0.0), u1 + 1.0, BK_TOP)   # sixth pass: the pin now starts behind the bend
core = [pa, pb, (pb[0], pb[1] + 4.0), (pb[0] - 8.0, BK_TOP), (pa[0], BK_TOP)]
bk.plate(fillet(core, [1, 1, 2, 4, 2]), [], Vector((0, 0, 0)), Z1, Y1, X1, -9.5, 9.5, "plastic")
# pin carrier: one block per side between the arm's inner clevis ears (ears at 3..7 / 27..31 mm along the pin)
for s in (1, -1):
    ua, ub = max(u0 + (FA_T0 - s0) + 4.4, 0.5), u0 + (FA_T1 - s0) - 4.4
    pa_, pb_ = on_kick(ua), on_kick(ub)
    ta_, tb_ = on_kick(ua, v_pin + 4.0), on_kick(ub, v_pin + 4.0)
    pr = [(pa_.z, pa_.y), (pb_.z, pb_.y), (tb_.z, tb_.y), (ta_.z, ta_.y)]
    x0, x1 = sorted((s * 9.0, s * (fLI.x + 4.5)))
    bk.plate(fillet(pr, [0.5, 0.5, 2.5, 2.5]), [], Vector((0, 0, 0)), Z1, Y1, X1, x0, x1, "plastic")
emit(bk, chassis_root, col_car)

pins = Part("Front Hinge Pins")
for s, _ in SIDES:
    pins.cyl(M(pin0, s), M(pin1, s), 1.5, "steel", 12)
brace = Part("Hinge Pin Brace")
for s, _ in SIDES:
    brace.cyl(M(pin1, s) + fa * 0.2, M(pin1, s) + fa * 2.2, 3.2, "alu", 16)
brace.bar(M(pin1, 1) + fa * 1.2, M(pin1, -1) + fa * 1.2, kick_up, 2.0, 5.0, "alu")
emit(pins, chassis_root, col_car)
emit(brace, chassis_root, col_car)

# ballstud mount (-2 mm) on top of the bulkhead, carries the front camber link inner balls (p.8)
bsm = Part("Front Ballstud Mount")
fUI = P("frontUpperInner")
# square to the kick-up like the rest of the front sub-assembly: plate 6 mm under the balls, down to the bulkhead
SUB_UP, SUB_FWD = kick_up, kick_dir
bo = Vector((0, fUI.y, fUI.z))
bsm.plate(hull([((-fUI.x, 0.0), 6.0), ((fUI.x, 0.0), 6.0), ((0.0, -2.0), 7.0)]),
          [circle((s * 8.0, 0.0), 1.5, 16) for s in (1, -1)], bo, X1, SUB_FWD, SUB_UP,
          -6.0 - max(3.0, (fUI.y - 6.0 - BK_TOP) / SUB_UP.y), -6.0, "plastic")
for s, _ in SIDES:
    bsm.ballstud(M(fUI, s), -SUB_UP, 8.0)
emit(bsm, chassis_root, col_car)

bump = Part("Front Bumper")
tipu = KICK_LEN
# bumper (p.8): a 3 mm moulded skid under the kick-up nose, curling down and back below the arms' front
bp_line = [on_kick(tipu - 22, -PLATE - 1.5), on_kick(tipu - 2, -PLATE - 1.5), on_kick(tipu + 5, -PLATE - 6.0)]
bp_line.append(bp_line[-1] + Vector((0, -6.0, -3.0)))
bp_poly = strip([(p.z, p.y) for p in bp_line], 3.0)
bump.plate(fillet(bp_poly, 1.2), [], Vector((0, 0, 0)), Z1, Y1, X1, -34, 34, "plastic")
emit(bump, chassis_root, col_car)

# -------------------------------------------------------------- front shock tower (behind the bulkhead, raked back)
# star-shaped plate (manual p.8 Bag 2): two legs on the bulkhead, waist with a window, arms out to 3 shock holes,
# a centre lobe on top
fST = P("frontShockTop")
tw = Part("Front Shock Tower")
# the [FV] hinge-axis view shows the tower's holes as true circles: the plate is square to the kick-up axis (22.5 deg
# rake), through the shock holes, down to the bulkhead at y 30
top_pt = Vector((0, fST.y, fST.z - 4.0))        # shocks hang on the tower's front face
Wn = FV_UP
Nn = X1.cross(Wn)                                # tower normal (fore-aft-ish)
# outline traced on [FV] in mm from the middle shock hole (|x| outward, up along the tower): the shock lobe, a top
# edge falling inward to the hole's height, a waist at |x| 18.5, a leg down to 38.6 mm below the hole carrying two
# screws, a centre window
Ws = 38.6                                        # shock hole 2 above the leg foot, along the tower
w2 = (Vector((0, fST.y, fST.z)) - top_pt).dot(Wn)
base_pt = top_pt + Wn * (w2 - Ws)
Ltw = Ws + 6.0
Xs_ = fST.x
TW = [(0, 0.0), (2.4, 0.1), (5.2, 0.2), (10.2, 0.5), (15.2, 1.3), (20.2, 2.0), (25.2, 3.3), (30.2, 4.5), (32.7, 5.5),
      (34.2, 5.3), (36.4, 3.5), (36.8, 2.0), (36.2, -1.0), (34.2, -2.3), (32.2, -3.0), (27.2, -5.0), (23.2, -7.5),
      (21.0, -9.0), (20.0, -10.0), (18.7, -12.0), (18.5, -14.0), (18.6, -16.0), (19.2, -18.0), (19.7, -20.0),
      (20.5, -24.0), (21.2, -30.0), (21.6, -36.0), (21.0, -38.0), (19.5, -38.6), (0, -38.6)]
tw_half = [(Xs_ - 30.2 + x if x > 9.0 else x, Ws + u) for x, u in TW]
TW_STEP = Vector((2.4, 1.25))                    # 3 overlapping holes rising outward (adjustable shock top)
tw_holes = [circle((s * (Xs_ + k * TW_STEP.x), Ws + k * TW_STEP.y), 1.65, 16) for s in (1, -1) for k in (-1, 0, 1)]
tw_holes += [circle((s * (Xs_ - 15.5), Ws - 4.0), 1.75, 16) for s in (1, -1)]
tw_holes.append(fillet([(-9.7, Ws - 8.0), (9.7, Ws - 8.0), (9.7, Ws - 16.5), (-9.7, Ws - 16.5)], 3.5))   # centre window
TW_SCREWS = [(Xs_ - 15.0, Ws - 25.0), (Xs_ - 12.5, Ws - 34.7)]
tw_holes += [circle((s * x, w), 1.6, 16) for s in (1, -1) for x, w in TW_SCREWS]
tw.plate(fillet(mirror_x(tw_half), 0.8), tw_holes, base_pt, X1, Wn, Nn, -2.0, 2.0, "carbon", bev=0.3)
for s in (1, -1):                                # tower screws into the bulkhead (button heads on the front face)
    for x, w in TW_SCREWS:
        tw.lathe(base_pt + X1 * (s * x) + Wn * w + Nn * 2.0, Nn, [(0, 0), (3.0, 0), (3.0, 0.8), (2.3, 1.6), (0, 1.6)], "steel", 20)
report["front tower rake from vertical (deg)"] = round(math.degrees(math.atan2(-Wn.z, Wn.y)), 1)
emit(tw, chassis_root, col_car)

studs = Part("Front Tower Hardware")
for s, _ in SIDES:
    t = M(fST, s)
    plane_pt = base_pt + Wn * ((t - base_pt).dot(Wn))
    plane_pt.x = t.x
    dn = (t - plane_pt).normalized()
    studs.cyl(plane_pt - dn * 3.5, t + dn * 4.0, 1.5, "steel", 12)
    studs.cyl(plane_pt - dn * 5.5, plane_pt - dn * 2.0, 3.2, "steel", 6)          # nut behind the tower
    studs.lathe(plane_pt, dn, [(1.6, 2.0), (3.6, 2.0), (3.6, 3.0), (2.4, 4.5), (1.6, 4.5)], "alu", 20, loop=True)  # spacer
emit(studs, chassis_root, col_car)

# -------------------------------------------------------------- steering: rack, servo, servo link, posts, top plate
fBP = P("frontBellcrankPivot")
fTI = P("frontTieInner")
# [SV] p.15 layout (see BC_POST_X ...): posts at x +-10.6, bellcranks pointing straight back to the rack pins,
# the rack crossing under their tails, the tie-rod ballstuds lying forward out of its end blocks. All square to the
# kick-up, in a frame (x, along the hinge axis, up) at the tie-rod ball's level.
fW_ = P("frontWheelCenter")
TI_ALONG = (fTI - fW_).dot(SUB_FWD)
TI_UP = (fTI - fW_).dot(SUB_UP)
def sub_pt(x, along, up):
    return Vector((x, fW_.y, fW_.z)) + SUB_FWD * along + SUB_UP * up
J_ALONG = TI_ALONG - TI_AHEAD_OF_PIN                     # rack pins
RP_ALONG = J_ALONG + BC_ARM                              # bellcrank posts
RACK_O = sub_pt(0.0, J_ALONG, TI_UP)
BC_LO, BC_HI = 2.8, 5.8                                  # bellcrank plates sit on the rack (up, from the ball level)
steer = Part("Steering Rack")
steer.plate(fillet([(-27.5, -6.5), (27.5, -6.5), (27.5, 3.0), (17.5, 3.0), (15.0, 1.5), (-15.0, 1.5), (-17.5, 3.0), (-27.5, 3.0)],
                   [2.5, 2.5, 2.0, 1.0, 1.5, 1.5, 1.0, 2.0]),
            [circle((s * BC_POST_X, 0.0), 1.6, 16) for s in (1, -1)], RACK_O, X1, SUB_FWD, SUB_UP, -2.5, 2.5, "alu")
for s, _ in SIDES:
    jp = sub_pt(s * BC_POST_X, J_ALONG, TI_UP)
    rp = sub_pt(s * BC_POST_X, RP_ALONG, TI_UP)
    steer.cyl(jp - SUB_UP * 3.0, jp + SUB_UP * (BC_HI + 1.0), 1.5, "steel", 12)            # rack pin
    steer.lathe(jp + SUB_UP * (BC_HI + 1.0), SUB_UP, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.6), (0, 1.6)], "steel", 16)
    # bellcrank: pivot boss on its post, plate straight back to the rack pin (static here: SeeD swings the tie-rod
    # ball about the equivalent pivot, see "Bellcrank" below)
    o2 = lambda p: (p.x, (p - RACK_O).dot(SUB_FWD))
    bos = [(o2(rp), 4.6), (o2(jp), 3.6)]
    steer.plate(hull(bos), [circle(o2(rp), 2.1, 16)], RACK_O, X1, SUB_FWD, SUB_UP, BC_LO, BC_HI, "alu")
    steer.tube(rp + SUB_UP * (BC_LO - 1.5), rp + SUB_UP * (BC_HI + 1.0), 2.1, 4.6, "alu", 28)  # pivot boss (bearings)
emit(steer, chassis_root, col_car)

# servo ([TV] p.19, p.7): a low-profile servo lying on its side across the car, output shaft facing FORWARD.
# Case 40 mm across (x -20..+20, 55 mm over the flanges), 20 mm tall, z 80.7..109.5; the output sits 10 mm right
# of centre on the front face; the servo saver hub reaches z ~118 and its 15 mm horn points up to a ball that
# the servo link joins, across to the ball on the left bellcrank (x -9.6, z 123.5 [TV]).
SV_Y0, SV_Y1 = TOP + 1.0, TOP + 21.0
SV_Z0, SV_Z1 = 80.7, 109.5
sv = Part("Servo")
sv.plate(fillet([(-20, SV_Z0), (20, SV_Z0), (20, SV_Z1), (-20, SV_Z1)], 1.5), [], Vector((0, 0, 0)), X1, Z1, Y1, SV_Y0, SV_Y1, "servo", bev=0.8)
sv.plate(fillet([(-27.5, SV_Y0), (27.5, SV_Y0), (27.5, SV_Y1), (-27.5, SV_Y1)], 2.0),      # mounting flanges
         [circle((s * 24.5, y), 1.4, 12) for s in (1, -1) for y in (SV_Y0 + 4.5, SV_Y1 - 4.5)],
         Vector((0, 0, 0)), X1, Y1, Z1, 99.0, 101.5, "servo")
for y in (SV_Y0 + 1.6, SV_Y1 - 1.6):             # case screws
    for s in (1, -1):
        sv.cyl(Vector((s * 18.4, y, SV_Z0 - 0.4)), Vector((s * 18.4, y, SV_Z1 - 4.0)), 1.1, "servo", 12)
shaft = Vector((10.0, (SV_Y0 + SV_Y1) / 2, SV_Z1))
horn_ball = Vector((10.0, shaft.y + 15.0, 123.5))
sv.lathe(shaft, Z1, [(0, 0), (6.0, 0), (6.0, 1.0), (3.0, 1.4), (3.0, 3.0), (0, 3.0)], "servo", 28)        # output boss + spline
sv.lathe(shaft, Z1, [(0, 1.0), (6.0, 1.0), (6.0, 7.5), (5.2, 8.5), (0, 8.5)], "alu", 32)                  # servo saver hub
sv.plate(hull([((shaft.x, shaft.y), 6.0), ((horn_ball.x, horn_ball.y), 3.6)]), [circle((horn_ball.x, horn_ball.y - 5.0), 1.2, 12)],
         Vector((0, 0, 0)), X1, Y1, Z1, SV_Z1 + 8.5, SV_Z1 + 11.0, "alu")                                 # horn
sv.ballstud(horn_ball, -Z1, horn_ball.z - (SV_Z1 + 11.0))
# servo mount (92418, p.7): a bridge straddling the servo, flanges screwed to the back of its legs, top plate on top
TP_REAR_Y = TOP + 29.0
sv.plate(fillet([(-28.5, TOP), (-20.5, TOP), (-20.5, SV_Y1 + 2.2), (20.5, SV_Y1 + 2.2), (20.5, TOP), (28.5, TOP), (28.5, TP_REAR_Y), (-28.5, TP_REAR_Y)],
                [0, 0, 2, 2, 0, 0, 2.5, 2.5]),
         [circle((s * 24.5, y), 1.4, 12) for s in (1, -1) for y in (SV_Y0 + 4.5, SV_Y1 - 4.5)],
         Vector((0, 0, 0)), X1, Y1, Z1, 101.5, 107.0, "plastic")
emit(sv, chassis_root, col_car)

# the left bellcrank's servo arm: a ball on a stud square to the kick-up, level with the horn ball
# [SV]: on the left bellcrank's arm at x -11.0, 24.0 mm behind the axle along the kick; slid along the kick from the
# horn ball's level, its stud stands square to the kick-up down onto the bellcrank
servo_arm_ball = Vector((-11.0, horn_ball.y, horn_ball.z))
servo_arm_ball += SUB_FWD * (-24.0 - (servo_arm_ball - fW_).dot(SUB_FWD))
sl = Part("Servo Link")
sl.link(horn_ball, servo_arm_ball, cup=9.0, head=4.2, neck=3.2)
sab_stud = (servo_arm_ball - RACK_O).dot(SUB_UP) - BC_HI
steer2 = Part("Bellcrank Servo Ball")
steer2.ballstud(servo_arm_ball, -SUB_UP, sab_stud)
emit(steer2, chassis_root, col_car)
DEBUG["[SV] (x, along kick from axle) of UO UI TO TI BP"] = {k: [round(P(k).x, 2), round((P(k) - fW_).dot(SUB_FWD), 2), round((P(k) - fW_).dot(SUB_UP), 2)]
                                                            for k in ("frontUpperOuter", "frontUpperInner", "frontTieOuter", "frontTieInner", "frontBellcrankPivot")}
DEBUG["equivalent crank TI->BP (dx, along, up; mm)"] = [round(c, 2) for c in ((fBP - fTI).x, (fBP - fTI).dot(SUB_FWD), (fBP - fTI).dot(SUB_UP))]
DEBUG["servo ball stud length / horn ball along / up vs ball level (mm)"] = [round(sab_stud, 1), round((horn_ball - fW_).dot(SUB_FWD), 1), round((horn_ball - fW_).dot(SUB_UP) - TI_UP, 1)]
emit(sl, chassis_root, col_car)

posts = Part("Bellcrank Posts")
TP_FRONT = Vector((0, 54.5, base_pt.z + (54.5 - base_pt.y) / Wn.y * Wn.z - 3.0))
TP_REAR = Vector((0, TP_REAR_Y, 101.0))           # rear edge on the servo bridge
def top_plate_y(z):
    f = (z - TP_REAR.z) / (TP_FRONT.z - TP_REAR.z)
    return TP_REAR.y + (TP_FRONT.y - TP_REAR.y) * f
for s, _ in SIDES:
    bp = sub_pt(s * BC_POST_X, RP_ALONG, TI_UP + BC_LO)  # [SV] bellcrank posts
    t0 = max(-(bp - on_kick(0)).dot(SUB_UP), -(bp.y - TOP) / SUB_UP.y)   # down to the first plate surface (flat or kick-up)
    t1 = 0.0
    for _ in range(3):                                   # up to the top plate
        q = bp + SUB_UP * t1
        t1 += (top_plate_y(q.z) - q.y) / SUB_UP.y
    posts.cyl(bp + SUB_UP * t0, bp + SUB_UP * (t1 + 2.5), 2.0, "steel", 12)
    posts.lathe(bp + SUB_UP * (t1 + 2.5), SUB_UP, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 20)   # screw head
    posts.cyl(bp + SUB_UP * t0, bp - SUB_UP * 6.5, 3.6, "plastic", 16)   # hat bushing stack
emit(posts, chassis_root, col_car)

# top plate (p.9): a ladder frame -- two side bars from the servo tabs forward round the shock tower to the
# bellcrank posts, joined by a bridge bolted to the back of the tower; open over the servo
tp = Part("Top Plate")
tdir = (TP_FRONT - TP_REAR)
tl = tdir.length
tn = tdir / tl
tup = X1.cross(tn) * -1 if X1.cross(tn).y < 0 else X1.cross(tn)
_rp0 = sub_pt(0.0, RP_ALONG, TI_UP)
v_b = (Vector((0, top_plate_y(_rp0.z), _rp0.z)) - TP_REAR).dot(tn)
tp_half = [(19.0, tl), (19.0, v_b + 5.0), (24.0, v_b + 7.5), (28.5, v_b + 3.0), (31.0, tl * 0.45), (30.0, 0.0), (0.0, 0.0)]
tp_poly = mirror_x(tp_half)
tp_holes = [circle((s * BC_POST_X, v_b), 1.6, 16) for s in (1, -1)] + [circle((s * 10.0, tl - 4.5), 1.6, 16) for s in (1, -1)]
tp_holes += [circle((s * 24.5, 3.0), 1.6, 16) for s in (1, -1)]
_wf = min(tl - 9.0, v_b - 6.5)                   # window front stops short of the bellcrank posts
tp_holes.append(fillet([(-19.5, 7.0), (19.5, 7.0), (17.0, _wf), (-17.0, _wf)], 4.0))   # window: servo link passes through
tp_r = [3, 2.5, 4, 4, 6, 3, 0]
tp.plate(fillet(tp_poly, tp_r + tp_r[::-1]), tp_holes, TP_REAR, X1, tn, tup, 0, 2.5, "carbon", bev=0.3)
emit(tp, chassis_root, col_car)

# -------------------------------------------------------------- side rails ([TV] outline, converging into the bulkhead)
# moulded rails (p.6): 7 mm wide on the plate edge, rear ends hooked inward, two rows of body/strap holes on top,
# dipped between the battery bay and the front
rails = Part("Side Rails")
RW, RH = 7.0, 13.0
for s, _ in SIDES:
    cl_ = [(s * 41.0, -80.5), (s * 48.0, -79.0)] + [(s * (hw - RW / 2), z) for z, hw in RAIL] + [(s * 7.5, 139.5)]
    band = strip([(x, z) for x, z in cl_], RW)
    hole_row = [circle((s * (57.0 - RW / 2), z), 1.1, 12) for z in (-25.0, -20.5, -16.0, 3.0, 7.5, 12.0)]
    rails.plate(fillet(band, 1.5), hole_row, Vector((0, 0, 0)), X1, Z1, Y1, TOP, TOP + RH, "plastic")
dip = [(26.0, RH + 0.5), (42.0, 8.5), (80.0, 8.5), (98.0, 11.0), (150.0, 11.0), (150.0, 40.0), (26.0, 40.0)]
rails.cut().prism(fillet(dip, [0, 8, 8, 6, 0, 0, 0]), Vector((0, TOP, 0)), Z1, Y1, X1, -80.0, 80.0, "plastic")
emit(rails, chassis_root, col_car)

# ================================================================================================ REAR END
ra = D("rearLowerAxis")                       # points rearward; sideways lean = toe-in, tilt = anti-squat
rLI = P("rearLowerInner")
report["rear inner pin toe-in (deg)"] = round(math.degrees(math.atan2(ra.x, -ra.z)), 2)
report["rear inner pin anti-squat (deg)"] = round(math.degrees(math.atan2(-ra.y, -ra.z)), 2)
sc = (-128.0 - rLI.z) / ra.z
rp0 = rLI + ra * (sc - 24.75)                 # front end (C mount)
rp1 = rLI + ra * (sc + 24.75)                 # rear end (D mount)

mounts = Part("Rear Arm Mounts C D")
for p in (rp0 + ra * 4.0, rp1 - ra * 4.0):
    prof = fillet([(-25.0, TOP), (25.0, TOP), (25.0, p.y + 1.0), (20.0, p.y + 5.0), (-20.0, p.y + 5.0), (-25.0, p.y + 1.0)], [0, 0, 1.5, 2, 2, 1.5])
    mounts.plate(prof, [], Vector((0, 0, p.z)), X1, Y1, Z1, -4.0, 4.0, "alu", bev=0.4)
emit(mounts, chassis_root, col_car)
rpins = Part("Rear Hinge Pins")
for s, _ in SIDES:
    rpins.cyl(M(rp0, s), M(rp1, s), 1.75, "steel", 12)
emit(rpins, chassis_root, col_car)

# [TV]: spur (78T 48P, 41.3 mm pitch dia) on the right at x +21..+27.6, centre z -73.7; motor across the car,
# x -32.4..+19.6, centre z -52.5; 25T pinion (13.2 mm) -> centre distance 27.25 -> spur 17 mm above the motor axis
DI = P("driveshaftInner")
MOT_C = Vector((0, TOP + 19.0, -52.5))
SPUR_C = Vector((21.0, MOT_C.y + math.sqrt(27.25 ** 2 - 21.2 ** 2), -73.7))
IDLER = ((DI.z + -73.7) / 2 - 1.0, (DI.y + MOT_C.y + 17.0) / 2 + 2.0)   # between the diff and the top shaft

# gearbox (3-gear laydown, p.11-12): case side profile round the diff, idler and top shaft, drums for the bearings
gb = Part("Gearbox")
gprof = hull([((DI.z, DI.y), 14.5), (IDLER, 10.5), ((SPUR_C.z, SPUR_C.y), 8.0), ((-150.0, TOP + 2.0), 2.0), ((-96.0, TOP + 2.0), 2.0)])
gb.plate(gprof, [circle((DI.z, DI.y), 6.5, 24), circle(IDLER, 2.5, 16), circle((SPUR_C.z, SPUR_C.y), 2.6, 16)],
         Vector((0, 0, 0)), Z1, Y1, X1, -10.0, 10.0, "plastic", bev=0.8)
for s in (1, -1):
    gb.tube(Vector((s * 9.5, DI.y, DI.z)), Vector((s * 15.5, DI.y, DI.z)), 6.5, 12.5, "plastic", 36)
    gb.tube(Vector((s * 9.5, IDLER[1], IDLER[0])), Vector((s * 12.5, IDLER[1], IDLER[0])), 2.5, 8.0, "plastic", 28)
gb.tube(Vector((9.5, SPUR_C.y, SPUR_C.z)), Vector((17.5, SPUR_C.y, SPUR_C.z)), 2.6, 6.5, "plastic", 28)
emit(gb, chassis_root, col_car, bevel=0.5)
od = Part("Diff Outdrives")
for s, _ in SIDES:
    d = M(DI, s)
    od.lathe(Vector((s * 12.0, d.y, d.z)), X1 * s, [(0, 0), (6.0, 0), (6.0, abs(d.x) - 12.0 + 3.0), (4.5, abs(d.x) - 12.0 + 4.0), (0, abs(d.x) - 12.0 + 4.0)], "steel", 24)
emit(od, chassis_root, col_car)

spur = Part("Spur Gear 78T")
NT, RP = 78, 41.3 / 2
mod_ = 41.3 / NT
teeth = []
for i in range(NT):
    a0 = 2 * math.pi * i / NT
    for da, r in ((-0.30, RP - 1.25 * mod_), (-0.14, RP + mod_), (0.14, RP + mod_), (0.30, RP - 1.25 * mod_)):
        a = a0 + da * 2 * math.pi / NT
        teeth.append((r * math.cos(a), r * math.sin(a)))
spur.plate(teeth, [circle((0, 0), 3.0, 20)] + [circle((13.0 * math.cos(k * math.pi / 3), 13.0 * math.sin(k * math.pi / 3)), 2.6, 16) for k in range(6)],
           SPUR_C, Z1, Y1, X1, 0.0, 3.0, "gear", bev=0.2)
spur.tube(SPUR_C - X1 * 3.0, SPUR_C, 2.6, 9.0, "alu", 32)                     # slipper hub
spur.tube(SPUR_C + X1 * 3.0, SPUR_C + X1 * 4.0, 7.0, 14.0, "tire", 40)         # slipper pad
spur.tube(SPUR_C + X1 * 4.0, SPUR_C + X1 * 5.5, 3.0, 14.0, "alu", 40)          # outer slipper plate
spur.lathe(SPUR_C + X1 * 5.5, X1, [(0, 0), (4.0, 0), (4.0, 1.5), (2.4, 4.0), (0, 4.0)], "steel", 6)   # adjust nut + spring
emit(spur, chassis_root, col_car, bevel=0)

mot = Part("Motor")
mot.lathe(Vector((19.6, MOT_C.y, MOT_C.z)), -X1, [(0, 0), (15.5, 0), (17.0, 0.6), (17.0, 3.2), (18.0, 3.8), (18.0, 40.0),
                                                  (17.4, 40.5), (17.4, 42.0), (18.0, 42.5), (18.0, 48.2), (17.0, 49.5), (15.0, 52.0), (0, 52.0)], "motor", 48)
for k in range(3):                               # solder tabs
    zc_ = MOT_C.z - 6.0 + 6.0 * k
    mot.box(Vector((-35.4, MOT_C.y + 8.0, zc_ - 1.5)), Vector((-32.0, MOT_C.y + 11.0, zc_ + 1.5)), "steel")
mot.cyl(Vector((19.6, MOT_C.y, MOT_C.z)), Vector((24.0, MOT_C.y, MOT_C.z)), 6.6, "steel", 25)       # 25T pinion
# motor plate: carries the motor and the top shaft (screw slots for the mesh)
mprof = hull([((MOT_C.z, MOT_C.y), 17.0), ((SPUR_C.z, SPUR_C.y), 7.0), ((-74.0, TOP + 2.0), 2.0), ((-36.0, TOP + 2.0), 2.0)])
mholes = [circle((MOT_C.z, MOT_C.y), 4.0, 20), circle((SPUR_C.z, SPUR_C.y), 2.6, 16)]
mholes += [stadium((MOT_C.z + dz, MOT_C.y - 3.0), (MOT_C.z + dz, MOT_C.y + 3.0), 1.6) for dz in (-12.5, 12.5)]
mot.plate(mprof, mholes, Vector((0, 0, 0)), Z1, Y1, X1, 19.6, 21.0, "alu", bev=0.25)
emit(mot, chassis_root, col_car)

# rear tower (p.13, p.24 rear view): a VERTICAL T-shaped carbon plate bolted to the front face of a post that rises
# from the diff box; wings out to 4 shock holes per side. [TV] p.19 shows it edge-on as a straight bar across the car
# at z -110..-116. The rear camber links' inner balls stand on bosses on the diff box (p.13 Bag 9).
rST = P("rearShockTop")
rUI = P("rearUpperInner")
STUD_SH = 9.0                                 # shock eyelet centre in front of the tower face (FT shock bushing, p.13)
RT_F = rST.z - STUD_SH                        # tower front face z
RT_T = 4.0
RT_BOT = 62.0                                 # tower foot, sitting on the diff box
mnt = Part("Rear Tower Mount")
mnt.plate(fillet([(RT_F - RT_T - 8.0, 46.0), (RT_F - RT_T, 46.0), (RT_F - RT_T, 84.0), (RT_F - RT_T - 8.0, 84.0)], [0, 0, 2.5, 2.5]), [],
          Vector((0, 0, 0)), Z1, Y1, X1, -11.0, 11.0, "plastic")
for s, _ in SIDES:
    u = M(rUI, s)
    mnt.bar(Vector((s * 9.0, 50.0, u.z)), Vector((u.x, 50.0, u.z)), Y1, 7.0, 12.0, "plastic")
    mnt.cyl(Vector((u.x, 44.0, u.z)), Vector((u.x, u.y - 3.4, u.z)), 4.0, "plastic", 24)
    mnt.ballstud(u, -Y1, 6.0)
emit(mnt, chassis_root, col_car)

rt = Part("Rear Shock Tower")
XS, YS = rST.x, rST.y
# outline traced on [RV] in mm from shock hole 2 (counted from the inner end; |x| outward, up): a blade carrying the
# 4-hole slot out to |x| 43.7, a top edge falling inward to the hole's height, the body narrowing to |x| 16 above
# the gearbox, a centre window
RT = [(0, 0.0), (12.0, 0.3), (20.4, 2.8), (30.0, 5.5), (36.4, 7.8), (39.7, 8.2), (42.7, 6.6), (43.7, 3.4), (42.9, 0.4),
      (40.5, -2.2), (37.7, -3.4), (30.9, -8.9), (29.8, -9.4), (22.4, -13.4), (18.4, -17.3), (17.3, -20.2), (16.7, -24.7)]
rt_half = [(XS - 32.9 + x if x > 12.0 else x, YS + u) for x, u in RT] + [(16.0, RT_BOT + 4.0), (15.5, RT_BOT), (0, RT_BOT)]
RT_STEP = Vector((2.4, 1.25))
rt_holes = [circle((s * (XS + k * RT_STEP.x), YS + k * RT_STEP.y), 1.6, 16) for s in (1, -1) for k in (-1, 0, 1, 2)]
rt_holes += [circle((s * 7.5, y), 1.6, 16) for s in (1, -1) for y in (RT_BOT + 4.5, RT_BOT + 14.0)]
rt_holes.append(fillet([(-9.9, YS - 7.0), (9.9, YS - 7.0), (9.9, YS - 16.7), (-9.9, YS - 16.7)], 3.5))      # centre window
rt.plate(fillet(mirror_x(rt_half), 0.8), rt_holes, Vector((0, 0, 0)), X1, Y1, Z1, RT_F - RT_T, RT_F, "carbon", bev=0.3)
report["rear tower rake from vertical (deg)"] = 0.0
emit(rt, chassis_root, col_car)
rth = Part("Rear Tower Hardware")
for s, _ in SIDES:
    t = M(rST, s)
    face = Vector((t.x, t.y, RT_F))
    rth.cyl(face - Z1 * (RT_T + 3.5), t + Z1 * 3.0, 1.5, "steel", 12)
    rth.cyl(face - Z1 * (RT_T + 3.0), face - Z1 * RT_T, 3.2, "steel", 6)                    # nut behind the tower
    rth.lathe(face, Z1, [(1.6, 0), (3.6, 0), (3.6, 1.2), (2.6, STUD_SH - 3.2), (1.6, STUD_SH - 3.2)], "alu", 20, loop=True)
    for y in (RT_BOT + 4.5, RT_BOT + 14.0):                                                 # tower screws into the post
        rth.lathe(Vector((s * 7.5, y, RT_F)), Z1, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 16)
emit(rth, chassis_root, col_car)

# ================================================================================================ CORNERS
def shock(prefix, top, bot, body_len, eye_top_axis, eye_bot_axis, s, spring_turns, BOT, inverted=False):
    """top = eyelet carrying the damper body, bot = rod-end eyelet. RCBuggyVisual poses "Shock Body" on the
    shockTop hardpoint and "Shock Shaft" on shockBottom, so an inverted shock (body on the arm, p.18 Step 8)
    swaps the node names: the cylinder rides the bottom eyelet and the rod the top one."""
    d = (bot - top)
    L = d.length
    n = d / L
    CAP, BCAP = 10.0, 3.0      # top eyelet centre -> body top (cap + bushing); VCS3 bottom cap
    E = CAP + body_len
    body = Part(prefix + (" Shock Shaft" if inverted else " Shock Body"))
    body.tube(top - eye_top_axis * 3.0, top + eye_top_axis * 3.0, 1.6, 4.6, "plastic", 24)          # top eyelet
    body.lathe(top, n, [(0, 2.5), (3.4, 2.5), (6.4, 3.6), (8.4, 5.6), (8.4, CAP), (0, CAP)], "blue", 40)  # cap
    body.lathe(top, n, [(0, CAP), (7.7, CAP), (7.7, CAP + body_len * 0.35), (7.35, CAP + body_len * 0.35 + 0.5),
                        (7.7, CAP + body_len * 0.35 + 1.0), (7.7, E), (0, E)], "blue", 40)               # 13 mm big bore
    body.lathe(top, n, [(0, E), (7.2, E), (7.2, E + BCAP - 0.8), (6.0, E + BCAP), (0, E + BCAP)], "blue", 40)  # bottom cap
    coll = [(0, CAP + 1.0), (9.0, CAP + 1.0)]
    for i in range(7):                                                                                   # knurled collar
        t = CAP + 1.3 + i * 0.45
        coll.append((9.6 if i % 2 == 0 else 9.25, t))
    coll += [(9.0, CAP + 4.5), (0, CAP + 4.5)]
    body.lathe(top, n, coll, "blue", 40)
    shaft = Part(prefix + (" Shock Body" if inverted else " Shock Shaft"))
    exposed = L - CAP - body_len - BCAP - BOT
    shaft.cyl(top + n * (CAP + body_len - 2.0), bot - n * BOT, 1.5, "tin", 16)
    shaft.lathe(bot, -n, [(0, BOT), (4.0, BOT), (9.6, BOT + 0.8), (9.6, BOT + 2.0), (8.6, BOT + 2.4), (0, BOT + 2.4)], "plastic", 40)  # spring cup
    shaft.lathe(bot, -n, [(0, 2.0), (3.2, 2.0), (3.2, BOT - 2.0), (4.2, BOT - 0.8), (4.2, BOT), (0, BOT)], "plastic", 20)  # rod end
    shaft.tube(bot - eye_bot_axis * 3.0, bot + eye_bot_axis * 3.0, 1.6, 4.6, "plastic", 24)
    body.helix(top + n * (CAP + 5.0), bot - n * (BOT + 2.5), 8.9, 0.8, spring_turns, "spring")
    return body, shaft, L, exposed

# arm bend, (v from the inner pin, offset from the pin-to-pin plane), measured on the p.18 / p.24 front and rear views
FRONT_ARM_BEND = lambda ov: [(0.0, -3.3), (52.0, -3.8), (ov - 4.0, 0.0)]
REAR_ARM_BEND = lambda ov: [(0.0, 0.5), (41.5, -3.75), (ov - 5.0, 0.0)]

def arm(name, inner0, inner1, outer0, outer1, ax, SB, bend, style):
    """Moulded A-arm, shapes from top photos of the kit parts + p.7, p.10, p.18:
    front -- straight tapered frame, clevis ears at BOTH ends (bulkhead between the inner ears, caster block between
             the outer ones), one big window with an X brace either side of a solid pad carrying the shock slot and
             the ridged A/B/C bosses;
    rear  -- full-width tube on the inner pin, waisted sides, X-braced windows, a deep clevis at the outer end for
             the hub, the shock fins in an opening just inboard of the clevis bridge."""
    part = Part(name)
    U = ax.normalized()
    V = outer0 - inner0
    V = (V - U * V.dot(U)).normalized()
    N = U.cross(V)
    if N.y < 0:
        N = -N
    def uv(p):
        q = p - inner0
        return (q.dot(U), q.dot(V))
    iu0, iu1 = uv(inner0)[0], uv(inner1)[0]
    (ou0, ov), ou1 = uv(outer0), uv(outer1)[0]
    front = style == "front"
    T, RIB = (3.0 if front else 2.7), 2.8           # half thickness: [FV] / [RV] arm sections
    ET_I, ET_O = 4.0, (3.5 if front else 5.5)       # ear thickness along the pin, inner / outer
    NOTCH_I = 5.5 if front else None                # clevis depth from the pin centre
    NOTCH_O = 6.0 if front else 13.0
    su, sv_ = uv(SB)
    sn = (SB - inner0).dot(N)
    pts = [(iu0, 0.0), (iu1, 0.0), (ou1, ov), (ou0, ov)]
    web = hull([(p, 2.0) for p in pts], 16)
    def span(poly, v):
        xs = []
        for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]):
            if (y0 - v) * (y1 - v) <= 0 and abs(y1 - y0) > 1e-9:
                xs.append(x0 + (x1 - x0) * (v - y0) / (y1 - y0))
        return min(xs), max(xs)
    if not front:   # waisted sides (photo): resample the outline and pull the side edges in
        wa, wb, WD = 6.0, ov - NOTCH_O - 2.0, 4.5      # waist ~22 mm wide (kit photo)
        if wb - wa > 15.0:
            dense = []
            for (x0, y0), (x1, y1) in zip(web, web[1:] + web[:1]):
                n_ = max(1, int(math.hypot(x1 - x0, y1 - y0) / 1.5))
                dense += [(x0 + (x1 - x0) * i / n_, y0 + (y1 - y0) * i / n_) for i in range(n_)]
            out = []
            for x, y in dense:
                if wa < y < wb:
                    lo, hi = span(web, y)
                    c = (lo + hi) / 2
                    b = math.sin(math.pi * (y - wa) / (wb - wa)) ** 2
                    if abs(x - c) > 2.0:
                        x += (c - x) / abs(c - x) * WD * b
                out.append((x, y))
            web = out
    span_at = lambda v: span(web, v)
    holes = []
    # side bars: the front arm's leading bar is 5 mm, its trailing one 4 mm ([SV] p.15 Step 1); U points forward
    RIB_R, RIB_F = (4.0, 5.0) if front else (RIB, RIB)
    def x_windows(v0, v1, skip):
        (a0, a1), (b0, b1) = span_at(v0), span_at(v1)
        A = (a0 + RIB_R, v0); B = (a1 - RIB_F, v0); C = (b1 - RIB_F, v1); D_ = (b0 + RIB_R, v1)
        O = ((A[0] + B[0] + C[0] + D_[0]) / 4, (v0 + v1) / 2)
        for k, tri in enumerate(((A, B, O), (B, C, O), (C, D_, O), (D_, A, O))):
            if k not in skip:
                holes.append(fillet(inset_tri(*tri, 1.6 if front else 1.3), 1.0, 4))
    if front:
        P0, P1 = NOTCH_I + RIB, sv_ - 14.0
        P2, P3 = sv_ + 7.0, ov - NOTCH_O - 1.0
        x_windows(P0, P1, ())                  # inner X
        if P3 - P2 > 8.0:
            x_windows(P2, P3, ())              # outer X
        holes.append(stadium((su, sv_ - 11.0), (su, sv_ + 3.5), 3.3))  # shock slot, centred on hole B (photo)
    else:
        x_windows(9.0, ov - NOTCH_O - 5.0, ())
    part.plate(web, holes, inner0, U, V, N, -T, T, "plastic", bev=0.6)
    # the arm is not flat: seen from the front/rear (p.18 Bag 9 Steps 7-8, p.24) it drops from the outer pin to a
    # kink, then runs below the pin-to-pin line to the inner pin. Slice the frame across and bend it by h(v).
    bk_ = bend(ov)
    def h(v):
        if v <= bk_[0][0]:
            return bk_[0][1]
        for (v0, h0), (v1, h1) in zip(bk_, bk_[1:]):
            if v <= v1:
                f = (v - v0) / (v1 - v0)
                f = f * f * (3 - 2 * f)                     # eased, so the kink reads as a moulded bend
                return h0 + (h1 - h0) * f
        return bk_[-1][1]
    v = 1.25
    while v < ov:
        g = part.bm.verts[:] + part.bm.edges[:] + part.bm.faces[:]
        bmesh.ops.bisect_plane(part.bm, geom=g, dist=1e-5, plane_co=inner0 + V * v, plane_no=V)
        v += 2.0
    for vert in part.bm.verts:
        vert.co += N * h((vert.co - inner0).dot(V))
    # clevis notches (exact boolean in emit)
    hand = U.cross(V).dot(N) > 0
    orient = lambda poly: poly if hand else list(reversed(poly))
    part.cut().prism(orient(fillet([(ou0 + ET_O, ov - NOTCH_O), (ou1 - ET_O, ov - NOTCH_O), (ou1 - ET_O, ov + 12.0), (ou0 + ET_O, ov + 12.0)],
                            [2.0, 2.0, 0, 0])), inner0, U, V, N, -15.0, 15.0, "plastic")
    if front:
        part.cut().prism(orient(fillet([(iu0 + ET_I, -12.0), (iu1 - ET_I, -12.0), (iu1 - ET_I, NOTCH_I), (iu0 + ET_I, NOTCH_I)],
                                [0, 0, 2.0, 2.0])), inner0, U, V, N, -15.0, 15.0, "plastic")
        for ua, ub in ((iu0, iu0 + ET_I), (iu1 - ET_I, iu1)):          # inner ears round the pin
            part.plate(hull([((0.0, 0.0), 3.8), ((NOTCH_I + 3.0, h(NOTCH_I + 3.0)), T)]), [circle((0.0, 0.0), 1.6, 16)],
                       inner0, V, N, U, ua, ub, "plastic")
    else:
        part.tube(inner0, inner1, 1.6, 4.2, "plastic", 24)
    for ua, ub in ((ou0, ou0 + ET_O), (ou1 - ET_O, ou1)):              # outer ears
        part.plate(hull([((ov, 0.0), 4.2), ((ov - NOTCH_O - 4.0, h(ov - NOTCH_O - 4.0)), T)]), [circle((ov, 0.0), 1.6, 16)],
                   inner0, V, N, U, ua, ub, "plastic")
    if front:
        for side in (-1, 1):
            ua, ub = sorted((su + side * 3.3, su + side * 7.3))
            # ridged pads: a low block either side of the slot, a boss round each of the A/B/C holes
            base = hull([((sv_ + 0.5, sn), 2.2), ((sv_ - 8.5, sn), 2.2), ((sv_ - 10.5, h(sv_ - 10.5)), T), ((sv_ + 2.5, h(sv_ + 2.5)), T)])
            part.plate(base, [circle((sv_ - 4.0 * k, sn), 1.5, 16) for k in range(3)], inner0, V, N, U, ua, ub, "plastic")
            for k in range(3):
                part.plate(circle((sv_ - 4.0 * k, sn), 2.6, 20), [circle((sv_ - 4.0 * k, sn), 1.5, 16)], inner0, V, N, U, ua, ub, "plastic")
        part.cyl(SB - U * 8.2, SB + U * 8.2, 1.5, "steel", 12)                    # shock screw through both pads
    else:
        # p.9 Bag 4 Step 1: the shock hangs on ONE side -- gull dropper 92578 screwed to the arm's face toward the
        # shock (2x M3x12 FHCS), the eyelet on an FT shock bushing 92497 (9 mm) held by an M3x22 FHCS and a 7.8x1
        # bulkhead washer 31385
        lo_, hi_ = span_at(sv_)
        side_ = -1.0 if su < (lo_ + hi_) / 2 else 1.0
        fu = lo_ if side_ < 0 else hi_                                            # the face toward the shock
        Pu = lambda u: SB + U * (u - su)
        hv = h(sv_)
        da, db = sorted((fu - side_ * 1.5, fu + side_ * 3.2))
        drop = fillet([(sv_ - 5.5, sn - 4.2), (sv_ + 5.5, sn - 4.2), (sv_ + 5.5, hv + T - 0.4), (sv_ - 5.5, hv + T - 0.4)], 1.6)
        part.plate(drop, [circle((sv_, sn), 1.6, 16)], inner0, V, N, U, da, db, "plastic")
        for d_ in (-3.4, 3.4):                                                    # the two FHCS heads, flush on the far face
            part.lathe(inner0 + U * (fu - side_ * (hi_ - lo_)) + V * (sv_ + d_) + N * hv, U * side_, [(0, 0), (2.9, 0), (1.5, 1.4), (0, 1.4)], "steel", 16)
        e_near = su - side_ * 3.0                                                 # eyelet face toward the arm
        if (e_near - (fu + side_ * 3.2)) * side_ > 0.05:
            part.cyl(Pu(fu + side_ * 3.2), Pu(e_near), 3.0, "alu", 20)            # bushing collar
        part.cyl(Pu(e_near), Pu(su + side_ * 3.0), 1.55, "alu", 16)               # bushing shank (in the eyelet)
        part.cyl(Pu(su + side_ * 3.0), Pu(su + side_ * 4.0), 3.9, "steel", 24)    # bulkhead washer
        part.lathe(Pu(su + side_ * 4.0), U * side_, [(0, 0), (2.6, 0), (2.6, 1.6), (0, 1.6)], "steel", 6)   # nut / screw end
    DEBUG[name] = {"shock mount u v n": [round(su, 1), round(sv_, 1), round(sn, 1)], "inner u": [round(iu0, 1), round(iu1, 1)],
                   "outer u v": [round(ou0, 1), round(ou1, 1), round(ov, 1)]}
    return part

def tire_profile(R, W, RR, ribs, depth):
    prof = [(RR, -W / 2), (R - 3, -W / 2), (R - 0.8, -W / 2 + 0.9), (R, -W / 2 + 3.5)]
    span = W - 7.0
    for i in range(1, ribs):
        t = -W / 2 + 3.5 + span * i / ribs
        prof += [(R, t - 0.9), (R - depth, t - 0.5), (R - depth, t + 0.5), (R, t + 0.9)]
    prof += [(R, W / 2 - 3.5), (R - 0.8, W / 2 - 0.9), (R - 3, W / 2), (RR, W / 2)]
    return prof

def wheel_rim(wh, WC, AX, W, RR, face_t, hub_t):
    wh.tube(WC - AX * (W / 2 - 1.0), WC + AX * (W / 2 - 1.0), RR - 3.0, RR, "wheel", 48)
    wh.lathe(WC, AX, [(RR - 3.0, W / 2 - 1.0), (RR + 0.8, W / 2 - 1.0), (RR + 0.8, W / 2 + 0.4), (RR - 3.0, W / 2 + 0.4)], "wheel", 48, loop=True)
    wh.plate(fillet(circle((0, 0), RR - 2.5, 48), 0), [circle((13.0 * math.cos(k * math.pi / 4 + 0.39), 13.0 * math.sin(k * math.pi / 4 + 0.39)), 4.6, 20) for k in range(8)]
             + [circle((0, 0), 6.0, 20)], WC, frame(AX)[0], frame(AX)[1], AX, face_t, face_t + 2.4, "wheel", bev=0.5)
    wh.tube(WC + AX * hub_t[0], WC + AX * hub_t[1], 6.0, 9.5, "wheel", 32)

HP_POINTS = []

for s, side in SIDES:
    # ------------------------------------------------------------------ FRONT corner
    pre = "Front " + side
    LI, LO = M(fLI, s), M(P("frontLowerOuter"), s)
    a = M(fa, s)
    WC = M(P("frontWheelCenter"), s)
    AX = M(D("frontAxle"), s)
    KT, KB = M(P("frontKingpinTop"), s), M(P("frontKingpinBottom"), s)
    UI, UO = M(P("frontUpperInner"), s), M(P("frontUpperOuter"), s)
    TI, TO = M(fTI, s), M(P("frontTieOuter"), s)
    SB, ST = M(P("frontShockBottom"), s), M(fST, s)
    BP = M(fBP, s)
    k = (KT - KB).normalized()
    Xs = X1 * s

    so = (WC - LO).dot(a)
    q0, q1 = LO + a * (so + FA_OUT[0] + 2.0), LO + a * (so + FA_OUT[1] - 2.0)   # [SV] outer clevis (+2 mm web)
    i0, i1 = LI + a * FA_T0, LI + a * FA_T1                      # [SV] inner ears within the arm's edges

    emit(arm(pre + " Lower Arm", i0, i1, q0, q1, a, SB, FRONT_ARM_BEND, "front"), None, col_car)

    # caster block (p.9, 2.5 deg): C-shaped -- hinge-pin boss low inboard, a spine up to the camber-link ball,
    # top and bottom ears round the kingpin
    cb = Part(pre + " Caster Block")
    qc = (q0 + q1) / 2
    cb.tube(q0 + a * 4.3, q1 - a * 4.3, 1.6, 4.6, "plastic", 24)
    cb.cyl(q0, q1, 1.5, "steel", 12)                                   # outer hinge pin (tight in the block)
    Ue = (Xs - k * Xs.dot(k)).normalized()
    Ve = k.cross(Ue)
    def ear(centre, bosses, holes, t0, t1):
        to2 = lambda p: ((p - centre).dot(Ue), (p - centre).dot(Ve))
        cb.plate(hull([(to2(p), r) for p, r in bosses]), [circle(to2(p), r, 16) for p, r in holes], centre, Ue, Ve, k, t0, t1, "plastic")
    ear(KB, [(KB, 4.6), (q0 + a * 5.0, 4.2), (q1 - a * 5.0, 4.2)], [(KB, 1.6)], -3.5, 0.5)
    spine_x = s * (abs(UO.x) - 1.5)
    sp_bot = Vector((spine_x, qc.y, qc.z))
    sp_top = Vector((spine_x, 0, 0)) + Vector((0, UO.y, UO.z)) - SUB_UP * 3.4
    cb.bar(sp_bot, sp_top, Xs, 9.0, 4.5, "plastic")
    ear(KT, [(KT, 4.6), (KT - Ue * 7.5, 3.2)], [(KT, 1.6)], -3.0, 1.0)
    # caster block link mount 92467 (p.9 Bag 3 Step 2): block on the caster block carrying the camber ballstud on
    # washers, two M3x8 screws -- [FV] |x| 76.7..94.7, 7.2..14.2 mm under the ball; [SV] reaches 14..16 mm behind it
    UOo = Vector((0, UO.y, UO.z))
    lm = hull([((UO.x - s * 12.0, -14.0), 2.0), ((UO.x + s * 1.9, -14.0), 2.0), ((UO.x + s * 1.9, 1.0), 2.0), ((UO.x - s * 12.0, 1.0), 2.0)])
    lm_scr = [(UO.x - s * 10.0, -7.5), (UO.x - s * 10.0, -12.5)]
    cb.plate(lm, [circle(p_, 1.6, 16) for p_ in lm_scr], UOo, X1, SUB_FWD, SUB_UP, -14.2, -7.2, "plastic")
    for x_, v_ in lm_scr:
        cb.lathe(UOo + X1 * x_ + SUB_FWD * v_ - SUB_UP * 7.2, SUB_UP, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 16)
    cb.tube(UO - SUB_UP * 7.2, UO - SUB_UP * 5.2, 1.6, 3.6, "alu", 20)        # ballstud washers (1 + 2 mm)
    cb.ballstud(UO, -SUB_UP, 7.2)
    cb.cyl(KB - k * 4.0, KT + k * 1.5, 1.5, "steel", 12)                 # kingpin screws
    for p, dk in ((KB - k * 3.5, -k), (KT + k * 1.0, k)):
        cb.lathe(p, dk, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.6), (0, 1.6)], "steel", 16)          # screw heads
    emit(cb, None, col_car)

    # steering block (p.8, 4L KPI0 3T): round bearing housing, kingpin boss between the ears, steering arm plate
    sbk = Part(pre + " Steering Block")
    hc = WC - AX * 7.5
    sbk.lathe(hc, AX, [(0, -5.5), (5.8, -5.5), (7.4, -4.6), (8.3, -2.5), (8.3, 2.5), (7.6, 4.2), (6.6, 4.8), (0, 4.8)], "plastic", 40)
    sbk.tube(hc + AX * 4.4, hc + AX * 5.0, 2.6, 5.0, "steel", 32)                 # 5x10x4 bearing face
    sbk.cyl(KB + k * 0.8, KT - k * 3.3, 4.3, "plastic", 24)
    so_ = Vector((0, TO.y, TO.z)) + SUB_UP * 5.25                     # arm plate centre, 5.25 mm above the ball
    kp_at = KB + k * ((so_ - KB).dot(SUB_UP) / k.dot(SUB_UP))
    d2 = lambda p: (p.x, (p - so_).dot(SUB_FWD))
    # [SV] p.15: a broad plate, the tie-rod ball on its inner hole and two more holes outboard (x +12.7 / +11.8,
    # 0.4 behind / 8.5 ahead of it)
    tv_ = d2(TO)[1]
    sh_ = [(TO.x + s * 12.7, tv_ - 0.4), (TO.x + s * 11.8, tv_ + 8.5)]
    sbk.plate(hull([(d2(kp_at), 5.0), (d2(TO), 4.2)] + [(p_, 4.0) for p_ in sh_]),
              [circle(p_, 1.4, 12) for p_ in sh_], so_, X1, SUB_FWD, SUB_UP, -1.75, 1.75, "plastic")
    sbk.ballstud(TO, SUB_UP, 5.0)                                      # ball hangs under the arm
    sbk.cyl(hc, WC + AX * 9.0, 2.5, "steel", 16)                        # front axle
    sbk.lathe(hc + AX * 5.0, AX, [(2.5, 0), (5.6, 0), (5.6, 1.2), (2.5, 1.2)], "steel", 6, loop=True)   # axle flange
    emit(sbk, None, col_car)

    wh = Part(pre + " Wheel")
    R, W, RR = 38.5, 26.0, 27.5
    wh.lathe(WC, AX, tire_profile(R, W, RR, 5, 1.4), "tire", 72, loop=True)
    wheel_rim(wh, WC, AX, W, RR, 1.5, (-2.5, 4.0))
    wh.cyl(WC - AX * 2.5, WC + AX * 4.0, 6.93, "alu", 6)                                           # 12 mm hex
    wh.cyl(WC + AX * 4.0, WC + AX * 8.0, 4.5, "alu", 6)                                            # nut
    emit(wh, None, col_car)

    cl = Part(pre + " Camber Link")
    gap_c = cl.link(UI, UO)
    emit(cl, None, col_car)
    stl = Part(pre + " Steering Link")
    gap_s = stl.link(TI, TO)
    emit(stl, None, col_car)

    # "Bellcrank" = what SeeD swings about frontBellcrankPivot (the equivalent pivot of the parallelogram): the
    # tie-rod ballstud, lying forward out of the rack's end block ([SV] p.15). The real bellcranks, rack and posts
    # are in the chassis ("Steering Rack", "Bellcrank Posts").
    bc = Part(pre + " Bellcrank")
    bc.ballstud(TI, -SUB_FWD, TI_AHEAD_OF_PIN - 3.0)
    emit(bc, None, col_car)

    eye_top = Vector((0, 0, 1))
    body, shaft, Ls, exp = shock(pre, ST, SB, 23.0, eye_top, a, s, 6.5, 14.0)    # front: 13x23 body, +2 mm eyelet (p.16)
    emit(body, None, col_car)
    emit(shaft, None, col_car)
    if s > 0:
        report["front camber turnbuckle gap (mm, manual 25.70)"] = round(gap_c, 2)
        report["front steering turnbuckle gap (mm, manual 27.00)"] = round(gap_s, 2)
        report["front camber link ball-ball (mm)"] = round((UO - UI).length, 2)
        report["front steering link ball-ball (mm)"] = round((TO - TI).length, 2)
        report["front arm pin-pin (mm, manual 78)"] = round(((LO - LI) - a * (LO - LI).dot(a)).length, 2)
        kk = (KT - KB).normalized()
        report["front caster (deg, kit 25)"] = round(math.degrees(math.atan2(-kk.z, kk.y)), 2)
        report["front KPI (deg)"] = round(math.degrees(math.atan2(-kk.x, kk.y)), 2)
        report["front shock eye-eye (mm)"] = round(Ls, 1)
        report["front shock exposed shaft (mm, stroke 20)"] = round(exp, 1)
        report["front shock bottom (derived, mm)"] = [round(c, 1) for c in SB]

    # ------------------------------------------------------------------ REAR corner
    pre = "Rear " + side
    LI, LO = M(rLI, s), M(P("rearLowerOuter"), s)
    a = M(ra, s)
    WC = M(P("rearWheelCenter"), s)
    AX = M(D("rearAxle"), s)
    UI, UO = M(rUI, s), M(P("rearUpperOuter"), s)
    SB, ST = M(P("rearShockBottom"), s), M(rST, s)
    DIs = M(DI, s)
    Xs = X1 * s

    so = (WC - LO).dot(a)
    q0, q1 = LO + a * (so - 16.0), LO + a * (so + 16.0)          # arm clevis: 5.5 mm ears, 21 mm gap (photo)
    i0, i1 = M(rp0, s) + a * 8.5, M(rp1, s) - a * 8.5

    emit(arm(pre + " Lower Arm", i0, i1, q0, q1, a, SB, REAR_ARM_BEND, "rear"), None, col_car)

    # rear hub (p.14, 0 deg / 2 deg toe): bearing housing, web down to the hinge-pin boss, link mount on top
    hub = Part(pre + " Hub Carrier")
    # [RV]: the bearing housing spans |x| 86.6..106.5 (17 mm tall) with the wheel hex outboard of it at 106.5..111.6,
    # i.e. it sits inside the deep-offset rear wheel, centred 0.8 mm inboard of the wheel plane
    hc = WC - AX * 0.8
    qc = (q0 + q1) / 2
    hub.lathe(hc, AX, [(0, -10.0), (6.6, -10.0), (7.9, -9.2), (8.5, -7.5), (8.5, 7.0), (9.2, 7.6), (9.2, 9.4), (8.3, 10.0), (0, 10.0)], "plastic", 44)
    hub.tube(hc + AX * 10.0, hc + AX * 10.4, 3.0, 6.0, "steel", 32)                # bearing face
    hub.tube(q0 + a * 5.8, q1 - a * 5.8, 1.6, 4.6, "plastic", 24)
    hub.cyl(q0, q1, 1.5, "steel", 12)
    Nh = (AX - a * AX.dot(a)).normalized()
    Vh = Nh.cross(a)
    to2 = lambda p: ((p - hc).dot(a), (p - hc).dot(Vh))
    hub.plate(hull([(to2(q0 + a * 6.1), 4.6), (to2(q1 - a * 6.1), 4.6), (to2(hc), 8.5)]), [], hc, a, Vh, Nh, -5.5, 0.5, "plastic")
    mt_y = UO.y - 4.4
    lugs = [hc + a * 7.5, hc - a * 7.5]
    for lg in lugs:
        hub.cyl(Vector((lg.x, hc.y + 6.0, lg.z)), Vector((lg.x, mt_y - 1.5, lg.z)), 3.8, "plastic", 20)
    hub.plate(hull([((UO.x, UO.z), 4.5)] + [((lg.x, lg.z), 4.0) for lg in lugs]),
              [circle((lg.x, lg.z), 1.5, 16) for lg in lugs], Vector((0, mt_y, 0)), X1, Z1, Y1, -1.5, 1.5, "plastic")
    hub.ballstud(UO, -Y1, 6.0)
    emit(hub, None, col_car)

    wh = Part(pre + " Wheel")
    R, W, RR = 40.5, 43.0, 28.0
    wh.lathe(WC, AX, tire_profile(R, W, RR, 9, 1.6), "tire", 72, loop=True)
    wheel_rim(wh, WC, AX, W, RR, 11.0, (9.6, 14.7))
    wh.cyl(WC + AX * 9.6, WC + AX * 14.7, 6.93, "alu", 6)                                         # 12 mm hex ([RV] |x| 106.5..111.6)
    wh.cyl(hc - AX * 12.0, WC + AX * 17.5, 2.5, "steel", 16)                                     # CVA axle
    wh.cyl(WC + AX * 14.7, WC + AX * 18.7, 4.5, "alu", 6)
    emit(wh, None, col_car)

    cl = Part(pre + " Camber Link")
    gap_r = cl.link(UI, UO)
    emit(cl, None, col_car)

    # 67 mm HD CVA (p.14)
    ds = Part(pre + " Driveshaft")
    hub_in = hc - AX * 12.0
    dd = hub_in - DIs
    dn = dd.normalized()
    ds.cyl(DIs + dn * 3.0, hub_in - dn * 3.0, 2.3, "steel", 16)
    ds.sphere(DIs, 3.6, "steel")
    ds.cyl(DIs - Y1 * 4.5 + dn * 0.0, DIs + Y1 * 4.5, 1.0, "steel", 12)                        # cross pin
    ds.lathe(hub_in, -dn, [(0, -1.0), (6.2, -1.0), (6.2, 2.0), (4.0, 4.5), (2.6, 6.0), (0, 6.0)], "steel", 28)   # CVA cup
    emit(ds, None, col_car)

    eye_top = Vector((0, 0, 1))
    # rear: 13x27.5 body, 0 mm eyelet (p.16), mounted upside down -- body on the arm, rod end on the tower (p.18 Step 8)
    body, shaft, Ls, exp = shock(pre, SB, ST, 27.5, a, eye_top, s, 8.0, 12.0, inverted=True)
    emit(body, None, col_car)
    emit(shaft, None, col_car)
    if s > 0:
        report["rear camber turnbuckle gap (mm, manual 27.20)"] = round(gap_r, 2)
        report["rear camber link ball-ball (mm)"] = round((UO - UI).length, 2)
        report["rear arm pin-pin (mm, manual 78)"] = round(((LO - LI) - a * (LO - LI).dot(a)).length, 2)
        report["rear shock eye-eye (mm)"] = round(Ls, 1)
        report["rear shock exposed shaft (mm, stroke 29)"] = round(exp, 1)
        report["CVA ball-ball (mm, bone 69)"] = round(dd.length, 1)
        report["rear axle toe-in (deg, kit 2)"] = round(math.degrees(math.atan2(-AX.z, AX.x)), 2)
        dsb = SB - WC
        ax_ = dsb.dot(AX)
        DEBUG["rear shock bottom vs wheel: radius from axle, axial from wheel centre (rim r 28, tyre inner face -21.5)"] = \
            [round(math.sqrt(max(0.0, dsb.length_squared - ax_ * ax_)), 1), round(ax_, 1)]

print("B71DEBUG " + str(DEBUG))

report["manual overrides (old -> new, mm)"] = {k: [[round(c, 1) for c in o], [round(c, 1) for c in n], note] for k, (o, n, note) in MANUAL.items()}
report["front minus rear wheel centre height (mm)"] = round(P("frontWheelCenter").y - P("rearWheelCenter").y, 1)
report["wheelbase (mm)"] =round(P("frontWheelCenter").z - P("rearWheelCenter").z, 1)
report["front track (mm, wheel centres)"] = round(2 * P("frontWheelCenter").x, 1)
report["rear track (mm, wheel centres)"] = round(2 * P("rearWheelCenter").x, 1)

# parts hang under the chassis root too? No: Load visual wants one node per part at the top level.
# ------------------------------------------------------------------------------------------------ hardpoints
for key, v in sorted(G.items()):
    if len(v) != 3 or "Axis" in key or "Axle" in key:
        continue
    for s, side in SIDES:
        e = bpy.data.objects.new(f"HP {key} {side[0]}", None)
        e.empty_display_type = "SPHERE"
        e.empty_display_size = 0.0018
        p = CONV @ M(Vector(v) * 1000.0, s)
        e.location = p
        col_hp.objects.link(e)
col_hp.hide_render = True

# ------------------------------------------------------------------------------------------------ save + render
bpy.context.scene.unit_settings.system = "METRIC"
bpy.context.scene.unit_settings.length_unit = "MILLIMETERS"
os.makedirs(os.path.dirname(OUT_BLEND), exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)

import json
print("B71REPORT " + json.dumps(report))

if RENDER_DIR:
    os.makedirs(RENDER_DIR, exist_ok=True)
    sc_ = bpy.context.scene
    col_r = bpy.data.collections.new("Render")
    sc_.collection.children.link(col_r)
    gy = min(P("frontWheelCenter").y - 38.5, P("rearWheelCenter").y - 40.5) * 0.001
    bpy.ops.mesh.primitive_plane_add(size=2.0, location=(0, 0, gy))
    ground = bpy.context.active_object
    ground.name = "Ground"
    for c in ground.users_collection:
        c.objects.unlink(ground)
    col_r.objects.link(ground)
    sc_.render.engine = "BLENDER_WORKBENCH"
    sh = sc_.display.shading
    sh.light = "STUDIO"
    sh.color_type = "MATERIAL"
    sh.show_shadows = True
    sh.show_cavity = True
    sh.cavity_type = "BOTH"
    sh.show_object_outline = False
    sc_.render.resolution_x, sc_.render.resolution_y = 1600, 1000
    sc_.render.film_transparent = False
    sc_.world = sc_.world or bpy.data.worlds.new("World")
    sc_.world.color = (0.55, 0.57, 0.6)

    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    col_r.objects.link(cam)
    sc_.camera = cam

    def look(loc, target, ortho=None, lens=50):
        cam.location = loc
        d = Vector(target) - Vector(loc)
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        if ortho:
            cam_data.type = "ORTHO"
            cam_data.ortho_scale = ortho
        else:
            cam_data.type = "PERSP"
            cam_data.lens = lens
        cam_data.clip_start, cam_data.clip_end = 0.001, 10

    wheels = [o for o in bpy.data.objects if o.name.endswith(" Wheel")]
    views = [
        ("persp_front_left", (0.42, -0.48, 0.30), (0.0, -0.01, 0.04), None, 50, False),
        ("persp_rear_right", (-0.42, 0.46, 0.30), (0.0, 0.0, 0.04), None, 50, False),
        ("side_right", (-1.0, 0.0, 0.05), (0.0, 0.0, 0.05), 0.44, 0, False),
        ("side_right_nowheels", (-1.0, 0.0, 0.05), (0.0, 0.0, 0.05), 0.44, 0, True),
        ("top", (0.0, 0.0, 1.0), (0.0, 0.0, 0.0), 0.44, 0, False),
        ("top_nowheels", (0.0, 0.0, 1.0), (0.0, 0.0, 0.0), 0.40, 0, True),
        ("front", (0.0, -1.0, 0.045), (0.0, 0.0, 0.045), 0.30, 0, False),
        ("front_nowheels", (0.0, -1.0, 0.045), (0.0, 0.0, 0.045), 0.26, 0, True),
        ("rear_nowheels", (0.0, 1.0, 0.05), (0.0, 0.0, 0.05), 0.26, 0, True),
        ("close_front_left", (0.20, -0.30, 0.13), (0.07, -0.15, 0.04), None, 50, True),
        ("close_rear_left", (0.22, 0.02, 0.15), (0.07, 0.13, 0.05), None, 45, True),
    ]
    for name, loc, tgt, ortho, lens, hide_w in views:
        for wobj in wheels:
            wobj.hide_render = hide_w
        portrait = name.startswith("top")
        sc_.render.resolution_x, sc_.render.resolution_y = (1000, 1600) if portrait else (1600, 1000)
        look(loc, tgt, ortho, lens or 50)
        sc_.render.filepath = os.path.join(RENDER_DIR, name + ".png")
        bpy.ops.render.render(write_still=True)
    # the manual's look: one grey, white background, outlines, no ground or wheels
    sh.color_type = "SINGLE"
    sh.single_color = (0.42, 0.42, 0.44)
    sh.show_object_outline = True
    sh.object_outline_color = (0.05, 0.05, 0.05)
    sc_.world.color = (1.0, 1.0, 1.0)
    sc_.view_settings.view_transform = "Standard"
    ground.hide_render = True
    for wobj in wheels:
        wobj.hide_render = True
    manual_views = [
        ("manual_front_3q", (-0.30, -0.44, 0.30), (0.0, -0.02, 0.03), 38),
        ("manual_rear_3q", (0.32, 0.42, 0.30), (0.0, 0.02, 0.03), 38),
        ("manual_front_corner", (-0.20, -0.30, 0.16), (-0.07, -0.15, 0.04), 50),
        ("manual_rear_corner", (0.24, 0.30, 0.17), (0.07, 0.12, 0.045), 50),
        ("manual_top", (0.0, 0.0, 1.0), (0.0, 0.0, 0.0), 0),
    ]
    for name, loc, tgt, lens in manual_views:
        portrait = name.endswith("top")
        sc_.render.resolution_x, sc_.render.resolution_y = (1000, 1600) if portrait else (1600, 1000)
        look(loc, tgt, 0.40 if portrait else None, lens or 50)
        sc_.render.filepath = os.path.join(RENDER_DIR, name + ".png")
        bpy.ops.render.render(write_still=True)

    # ---- camera-matched views: the manual's orthographic CAD views, re-rendered at the same scale and pixel size,
    # registered on one hardpoint; composite = manual | model | overlay (red: manual only, cyan: model only).
    # (pixel = registration pixel of the reference point, px_mm = the scale measured for that view, see report)
    import numpy as np
    REF_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "B7.1_manual_refs")
    def gray(path):
        im = bpy.data.images.load(path, check_existing=False)
        w, h = im.size
        a = np.empty(w * h * 4, dtype=np.float32)
        im.pixels.foreach_get(a)
        a = a.reshape(h, w, 4)[::-1]                                      # top row first
        g = a[..., :3].mean(axis=2) * a[..., 3] + (1.0 - a[..., 3])       # transparent -> white
        bpy.data.images.remove(im)
        return g
    def save_rgb(path, rgb):
        h, w, _ = rgb.shape
        im = bpy.data.images.new("cmp", w, h, alpha=True)
        px = np.concatenate([rgb, np.ones((h, w, 1), np.float32)], axis=2)[::-1].astype(np.float32).ravel()
        im.pixels.foreach_set(px)
        im.filepath_raw = path
        im.file_format = "PNG"
        im.save()
        bpy.data.images.remove(im)
    def best_shift(a, b, lim=40):
        """Translation (px) of the model render that best lines it up with the manual (FFT cross-correlation)."""
        A, B = 1.0 - a, 1.0 - b
        A -= A.mean(); B -= B.mean()
        c = np.fft.irfft2(np.fft.rfft2(A) * np.conj(np.fft.rfft2(B)), s=A.shape)
        c = np.roll(np.roll(c, lim, 0), lim, 1)[:2 * lim + 1, :2 * lim + 1]
        dy, dx = np.unravel_index(np.argmax(c), c.shape)
        return int(dx - lim), int(dy - lim)
    # what each manual view leaves out: p.19 is before the battery goes in; the p.24 setup-sheet corners have no
    # shock or links fitted
    hide_for = {"TV_p19": ("Battery", "Battery Holders"),
                "FV_p24": ("Shock Body", "Shock Shaft", "Camber Link", "Steering Link"),
                "RV_p24": ("Shock Body", "Shock Shaft", "Camber Link", "Motor"),
                # p.15 Bag 8 Step 2: camber links fitted, steering links still loose; shocks (Bag 9) and electronics
                # (Bag 10) not in yet
                "SV_p15": ("Shock Body", "Shock Shaft", "Steering Link", "Battery", "Battery Holders", "ESC", "Receiver", "Top Plate")}
    def edges(g):
        b = g.copy()
        for _ in range(2):                                                   # light blur, then gradient magnitude
            b[1:-1, 1:-1] = (b[1:-1, 1:-1] * 4 + b[:-2, 1:-1] + b[2:, 1:-1] + b[1:-1, :-2] + b[1:-1, 2:]) / 8
        gx = np.zeros_like(b); gy = np.zeros_like(b)
        gx[:, 1:-1] = b[:, 2:] - b[:, :-2]
        gy[1:-1, :] = b[2:, :] - b[:-2, :]
        return np.clip(np.hypot(gx, gy) * 6.0, 0.0, 1.0)
    sh.single_color = (0.80, 0.80, 0.82)
    # view = model-frame direction from the subject toward the camera; up = the image's up hint
    #   p.24 front corner (= p.18 Bag 9 Step 7 bottom right) looks along the front sub-assembly's hinge axis (the
    #   22.5 deg kick-up), not along the car: its image "up" is tilted back by the kick angle.
    matched = [
        # name, ref (model mm), its pixel, px/mm, axis, view, up
        ("TV_p19", (0.0, 0.0, -124.8), (314.0, 118.0), 2.50, "top", (0, 1, 0), (0, 0, -1)),       # rear axle on the centreline
        ("FV_p24", tuple(P("frontLowerOuter")), (318.0, 565.0), 10.0, "front", tuple(fa.normalized()), (0, 1, 0)),  # right outer pin
        ("RV_p24", tuple(M(P("rearLowerOuter"), -1)), (247.0, 605.0), 8.8, "rear", (0, 0, -1), (0, 1, 0)),           # left outer pin
        # p.15 Bag 8 Step 2: the front sub-assembly from "above" in its own frame (camera along the tower / kick-up
        # normal, front at the top); scale from the camber outer balls, 920 px = 2 x 90.8 mm (tie-rod balls: 5.057).
        # Registered on the axle (stub tips at x 10 / 1264, centreline y 223.75): the caster-block balls disagree
        # with the rest by ~5 mm along the kick (see the report)
        ("SV_p15", tuple(P("frontWheelCenter")), (637.0 + 108.1 * 5.06, 223.75), 5.06, "sub", tuple(SUB_UP), tuple(SUB_FWD)),  # right axle
    ]
    match_report = {}
    to_b = lambda v: Vector((-v.x, -v.z, v.y))
    for name, ref, pix, k, axis, view, uphint in matched:
        path = os.path.join(REF_DIR, name + ".png")
        if not os.path.exists(path):
            continue
        man = gray(path)
        H, W = man.shape
        cu, cv = W / 2.0, H / 2.0
        fv = Vector(view).normalized()
        upv = Vector(uphint)
        upv = (upv - fv * upv.dot(fv)).normalized()
        rt = fv.cross(upv)                                    # image right (car's left in a front view)
        C = Vector(ref) + rt * ((cu - pix[0]) / k) + upv * ((pix[1] - cv) / k)
        R = Matrix((to_b(rt), to_b(upv), to_b(fv))).transposed()   # camera X, Y, Z (looks along -Z = -view)
        assert R.determinant() > 0
        cam.location = to_b(C + fv * 1000.0) * 0.001
        cam.rotation_euler = R.to_euler()
        cam_data.type = "ORTHO"
        cam_data.ortho_scale = max(W, H) / k * 0.001
        cam_data.clip_start, cam_data.clip_end = 0.001, 10
        def by(o):     # world bbox along Blender Y (= -z), metres
            ys = [(o.matrix_world @ Vector(c)).y for c in o.bound_box]
            return min(ys), max(ys)
        hidden = [o for o in bpy.data.objects if o.type == "MESH" and (
                  any(o.name == t or o.name.endswith(" " + t) for t in hide_for.get(name, ()))
                  # the p.24 corners are sub-assembly views: the other end of the car is not drawn behind them
                  or (axis == "front" and by(o)[1] > -0.06) or (axis == "rear" and by(o)[1] < 0.06))]
        was = {o: o.hide_render for o in hidden}
        for o in hidden:
            o.hide_render = True
        sc_.render.resolution_x, sc_.render.resolution_y = W, H
        out = os.path.join(RENDER_DIR, "match_" + name + "_model.png")
        sc_.render.filepath = out
        bpy.ops.render.render(write_still=True)
        for o in hidden:
            o.hide_render = was[o]
        mod = gray(out)                                       # kept: match_<view>_model.png, for annotating
        save_rgb(out, np.repeat(mod[..., None], 3, 2))        # on white (the render is transparent)
        e_man, e_mod = edges(man), edges(mod)
        ov = np.clip(np.stack([1.0 - e_mod, 1.0 - e_man, 1.0 - e_man], axis=2), 0, 1)
        save_rgb(os.path.join(RENDER_DIR, "match_" + name + "_overlay.png"), ov)
        cmp_ = np.concatenate([np.repeat(man[..., None], 3, 2), np.ones((H, 8, 3), np.float32),
                               np.repeat(mod[..., None], 3, 2), np.ones((H, 8, 3), np.float32), ov], axis=1)
        save_rgb(os.path.join(RENDER_DIR, "match_" + name + ".png"), np.clip(cmp_, 0, 1))
        dx, dy = best_shift(man, mod)
        match_report[name] = {"residual shift to best fit (px)": [dx, dy], "(mm)": [round(dx / k, 1), round(dy / k, 1)]}
    print("B71MATCH " + json.dumps(match_report))
    for wobj in wheels:
        wobj.hide_render = False
    # keep the render setup out of the saved model
