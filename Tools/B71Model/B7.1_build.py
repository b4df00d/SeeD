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

import bpy, bmesh, math, sys, os, json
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
    keep = key in ALIGNED and not note.startswith("[ALIGN]")   # the user's aligned value is final: later corrections only chain
    if key in MANUAL:                                  # a second correction: keep the original value, chain the notes
        old, note = MANUAL[key][0], MANUAL[key][2] + "; then " + note
    if keep:
        v, note = ALIGNED[key][0], note + " (superseded: the [ALIGN] value is kept)"
    G[key] = list(Vector(v) / 1000.0)
    MANUAL[key] = (old, Vector(v), note)

# 36th pass (user, 2026-12-08, "freeze the front"): hardpoints the user placed in the alignment tool
# (tools/alignment_2026-12-08.json, rev 483), after re-fitting the FV_p24 / TV_p19 cameras (now in views.json).
# Applied here, before anything is derived from them, and kept over any later manual() of the same key.
ALIGNED = {
    "frontLowerInner": ((13.9276, 30.658, 163.8455), "[ALIGN] dragged in FV_p24 (alignment tool rev 483)"),
    "frontLowerOuter": ((91.4365, 35.6571, 159.4828), "[ALIGN] dragged in FV_p24 (alignment tool rev 483)"),
    "frontShockTop": ((28.6554, 80.4894, 135.9908), "[ALIGN] dragged in SV_p15 (alignment tool rev 483)"),
    "frontTieInner": ((20.4044, 36.6786, 130.1031), "[ALIGN] dragged in SV_p15 (alignment tool rev 483)"),
    "frontUpperInner": ((20.9353, 55.9992, 166.4681), "[ALIGN] dragged in SV_p15, ISO_p19 (alignment tool rev 483, again rev 527)"),
    "frontUpperOuter": ((90.9394, 65.0732, 158.1035), "[ALIGN] dragged in FV_p24, ISO_p20b, ISO_p20a, SV_p15, ISO_p19, TV_p19 (alignment tool rev 483, again rev 527)"),
    "frontTieOuter": ((91.8159, 41.87, 132.8884), "[ALIGN] dragged in ISO_p19, TV_p19, SV_p15 (alignment tool rev 527)"),
    "driveshaftInner": ((17.7563, 41.8956, -127.6758), "[ALIGN] dragged in RC_p15, RV_p24 (alignment tool rev 610; RC_p15 re-scaled, RV_p24 centre fixed)"),
    "rearLowerInner": ((16.8763, 29.8397, -145.4824), "[ALIGN] dragged in RV_p24, RC_p15 (alignment tool rev 610; RC_p15 re-scaled, RV_p24 centre fixed)"),
    "rearLowerOuter": ((92.5798, 34.8675, -126.4964), "[ALIGN] dragged in RV_p24 (alignment tool rev 610; RC_p15 re-scaled, RV_p24 centre fixed)"),
    "rearShockBottom": ((68.9932, 23.2034, -99.1892), "[ALIGN] dragged in RC_p15, ISO_p19, REAR3Q_p19 (alignment tool rev 610; RC_p15 re-scaled, RV_p24 centre fixed)"),
    "rearShockTop": ((30.5, 93.7901, -100.5203), "measured on the car (user, 2026-12-18): shock studs 61 mm apart -> |x| 30.5, as [RV] p.24 draws tower hole 2 (30.4); the [ALIGN] drag to 41.8 was wrong (y, z kept)"),
    "rearUpperInner": ((18.5639, 57.4000, -136.1347), "[ALIGN] dragged in RC_p15 (alignment tool rev 610; RC_p15 re-scaled, RV_p24 centre fixed)"),
    "rearUpperOuter": ((87.8, 64.7, -125.2276), "[RV] p.24 camber ball 29.8 mm over the outer pin, 4.8 mm inboard of it; the measured car reads 29.7 (user approved 2026-12-18; the [ALIGN] value y 72.0 was 7.3 mm high; z kept)"),
    "rearWheelCenter": ((97.1302, 45.6325, -124.8738), "[ALIGN] dragged in RV_p24 (alignment tool rev 610; RC_p15 re-scaled, RV_p24 centre fixed)"),
}
for _k, (_v, _n) in ALIGNED.items():
    manual(_k, _v, _n)

DEG = math.pi / 180.0
fO = P("frontLowerOuter")
fW = P("frontWheelCenter")
# B7.1 caster/steering block from [FV], placed on the measured outer hinge pin (the setup file's hub was the B5 one)
# Thirteenth pass, 4x/8x gridded zooms of [FV] (your go-ahead): the axle is 11.6 mm above the outer pin (axle stubs
# 11.5 / 11.7, hex flange 11.65, housing centre 11.35; was 12.4) and the kingpin 11.4 mm outboard of it (screw heads
# |x| 102.75 top / 103.9 bottom, boss 103.0 / 103.6, [SV] top screw 103.5 -> 103.3; was 12.2 = 104.1). The top-to-
# bottom lean (~2 deg, like the axle flange's) looks like the CAD hub's camber: KPI 0 kept, x averaged.
FV_AXLE_UP, FV_KP_OUT = 11.6, 11.4
CASTER = 25.0          # 22.5 kick-up + 2.5 caster insert (manual p.9 Bag 3 Step 2, p.24)
TRAIL = 3.0            # "3 Trail" steering block 92576 (manual p.8 Bag 3 Step 1, p.24 "KPI 0 3 Trail")
FV_VIEW = D("frontLowerAxis").normalized()                       # [FV] looks along the front hinge axis
FV_UP = (Vector((0, 1, 0)) - FV_VIEW * FV_VIEW.y).normalized()    # its image "up"
def fv_y(img_up, z):
    """y of a point whose [FV] image height above the outer pin is img_up, given its z."""
    return fO.y + (img_up - (z - fO.z) * FV_UP.z) / FV_UP.y
wy = fv_y(FV_AXLE_UP, fW.z)
manual("frontWheelCenter", (fW.x, wy, fW.z), f"[FV] axle {FV_AXLE_UP} mm above the outer hinge pin in the hinge-axis view (setup file: B5 hub; 12.4 until the thirteenth pass)")
kdir = Vector((0, math.cos(CASTER * DEG), -math.sin(CASTER * DEG)))
kp = Vector((fO.x + FV_KP_OUT, wy, fW.z + TRAIL))
def on_kp(img_up):
    return kp + kdir * ((img_up - (kp - fO).dot(FV_UP)) / kdir.dot(FV_UP))
manual("frontKingpinBottom", on_kp(-1.0), f"[FV] kingpin {FV_KP_OUT} mm outboard of the outer pin (12.2 until the thirteenth pass); 25 deg caster, KPI 0, axle 3 mm behind it")
manual("frontKingpinTop", on_kp(24.0), "[FV] as kingpin bottom; caster block spans -3.1..+26.9 mm about the outer pin (hinge-axis view)")
_sb = Vector((65.7, fv_y(-6.3, P("frontShockBottom").z), P("frontShockBottom").z))
_sb += FV_VIEW * (2.5 - (_sb - P("frontWheelCenter")).dot(FV_VIEW))     # [SV] p.15: the arm's shock slot is centred 2.5 mm ahead of the axle along the kick
manual("frontShockBottom", tuple(_sb), "[FV] arm hole C ('use outer hole', p.18; p.24 overlay dot): 26.2 mm inboard, 6.3 mm below the outer pin (hinge-axis view); [SV] p.15 shock slot 2.5 mm ahead of the axle along the hinge axis")
manual("frontShockTop", (30.2, fv_y(50.1, 142.0), 142.0), "[FV] tower hole 2 of 3: x 30.2; 50.1 mm above the outer pin (hinge-axis view; eighth pass: tower slot, 4th hole and both screws read 2.6-4.0 mm under the old model, which carried a +3.2 mm CAD-pose correction -- dropped, the p.24 arm already overlays, so tower and pins are in the same pose); [TV] z of the shock cap")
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
# thirteenth pass (your call: the kit setup, "Mount plate on top face for Kit Setup", p.9 Bag 3 Step 2): the tie-rod
# ballstud stands UP on the 71144 arm plate, which sits on TOP of the steering block's arm. [TV] p.19 + [SV] p.15 put
# the arm's top face (its two screw holes) level with the axle along the sub-assembly up (-0.5 / +0.2 mm); on it the
# plate (2.5 mm + the 1 mm ballstud boss of the "+1mm" arm), the 1 mm washer 31382 and the HD ballstud's head (flange
# 4.8 mm under the ball, read off the camber ballstud in [FV] at 8x). The manual's CAD mounts the plate on the BOTTOM face
# (screw tips, not heads, on the arm's top; ball ~12 mm over the outer pin, hidden in [FV]): no view shows the kit
# ball, its height is this stack.
ST_ARM_TOP, ST_PLATE, ST_BOSS, ST_WASHER, HD_FLANGE = -0.1, 2.5, 1.0, 1.0, 4.8   # mm along the sub-assembly up
TO_UP = FV_AXLE_UP + ST_ARM_TOP + ST_PLATE + ST_BOSS + ST_WASHER + HD_FLANGE       # over the outer pin
TO_PREV = P("frontTieOuter")                     # the twelfth pass's ball (hung under the arm), for the bump-steer compare
_q = fO + FV_UP * TO_UP
_q.x = TO_PREV.x
_q += FV_VIEW * (SV_ALONG["frontTieOuter"][1] - (_q - _W).dot(FV_VIEW))
manual("frontTieOuter", tuple(_q), f"kit setup, ballstud UP on the 71144 plate on the steering arm's TOP face (p.9 Bag 3 Step 2): "
       f"arm top level with the axle ([TV] p.19 + [SV] p.15 screw holes) + plate {ST_PLATE} + boss {ST_BOSS} + washer {ST_WASHER} "
       f"+ ballstud head {HD_FLANGE} = {TO_UP:.1f} mm over the outer pin along the hinge-axis up")
# eighth pass (your arrows on [FV]): the camber links' inner balls sit on the '-2mm' ballstud mount (p.8 Bag 2: a low
# block in front of the bulkhead's two tower posts). p.24 draws its top 9 mm lower than the model's (the measured
# file's height), along the hinge-axis 'up'; x and the [SV] position along the kick are kept
FV_BSM_DROP = 9.0
manual("frontUpperInner", tuple(P("frontUpperInner") - FV_UP * FV_BSM_DROP),
       f"[FV] p.24 '-2mm' ballstud mount top {FV_BSM_DROP} mm lower along the hinge-axis up (ball 6 mm over it)")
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
# ---- rear corner pose (seventh pass, your arrows on [RV]). p.24's rear view draws the arm 4.2 deg up outward: the
# inner pin (pill centre) 5.6 mm below and 76.6 mm inboard of the outer pin (8x zoom). The measured file's design
# pose has it 1.3 deg (1.85 mm), so the whole chassis sat ~4 mm high on the rear corner (pill and tower holes alike).
# Same links, new pose: the arm turns about its inner pin until the outer pin is 5.6 mm above it, the hub turns about
# the outer pin until the camber link has its old length. Chassis-side points (inner pins, camber inner ball,
# tower, diff) stay put.
RV_ARM_DROP = 5.6
rLI0, rLO0, rax = P("rearLowerInner"), P("rearLowerOuter"), D("rearLowerAxis")
rUI0, rUO0, rWC0 = P("rearUpperInner"), P("rearUpperOuter"), P("rearWheelCenter")
def rot_about(p, o, axis, ang):
    return o + Matrix.Rotation(ang, 3, axis) @ (p - o)
def solve(f, lo, hi):                                  # bisection on a sign change
    flo = f(lo)
    for _ in range(60):
        mid = (lo + hi) / 2
        if (f(mid) > 0) == (flo > 0):
            lo, flo = mid, f(mid)
        else:
            hi = mid
    return (lo + hi) / 2
th_arm = solve(lambda t: (rot_about(rLO0, rLI0, rax, t) - rLI0).y - RV_ARM_DROP, -0.25, 0.25)
if abs((rot_about(rLO0, rLI0, rax, th_arm) - rLI0).y - RV_ARM_DROP) > 0.01:
    th_arm = solve(lambda t: (rot_about(rLO0, rLI0, rax, t) - rLI0).y - RV_ARM_DROP, 0.25, -0.25)
rLO1 = rot_about(rLO0, rLI0, rax, th_arm)
L_cam = (rUO0 - rUI0).length
hub1 = lambda p, ph: rot_about(rot_about(p, rLI0, rax, th_arm), rLO1, rax, ph)
ph_hub = solve(lambda ph: (hub1(rUO0, ph) - rUI0).length - L_cam, -0.3, 0.3)
POSE_NOTE = f"[RV] rear corner re-posed: arm {math.degrees(th_arm):+.2f} deg about the inner pin (outer pin {RV_ARM_DROP} mm above it, as p.24 draws it), hub {math.degrees(ph_hub):+.2f} deg about the outer pin (camber link length kept)"
manual("rearLowerOuter", tuple(rLO1), POSE_NOTE)
manual("rearUpperOuter", tuple(hub1(rUO0, ph_hub)), POSE_NOTE)
manual("rearWheelCenter", tuple(hub1(rWC0, ph_hub)), POSE_NOTE)
# sixteenth pass (user: apply): [RV] p.24 draws the axle (threaded stub and hex) 2.1-2.2 mm lower than the measured hub
# put it: 10.5 mm above the outer pin, not 12.6. Moved straight down; the camber ball and pins stay
RV_AXLE_UP = 10.5
_wc = P("rearWheelCenter")
manual("rearWheelCenter", (_wc.x, P("rearLowerOuter").y + RV_AXLE_UP, _wc.z),
       f"[RV] axle stub + hex: {RV_AXLE_UP} mm above the outer pin (the measured hub gave {(_wc - P('rearLowerOuter')).y:.1f})")
_ax0 = D("rearAxle")
_ax1 = (Matrix.Rotation(ph_hub, 3, rax) @ (Matrix.Rotation(th_arm, 3, rax) @ _ax0)).normalized()
AXES["rearAxle"] = (list(G["rearAxle"]), list(_ax1), POSE_NOTE)
G["rearAxle"] = list(_ax1)
rLO = P("rearLowerOuter")
# [RV]: the 69 mm bone runs almost level (3 deg down inward) and enters the outdrive at x ~26; extended to the
# b71 8 joint x (15.1, inside the cup) it sits 4.6 mm below the axle line, i.e. 5.9 mm above the outer pin in p.24's
# pose -- now the model's pose too
manual("driveshaftInner", (P("driveshaftInner").x, rLO.y + 5.9, P("driveshaftInner").z), "[RV] bone line extended to the joint: 4.6 mm below the axle = 5.9 mm above the outer pin (was 52.8, b71 8, unmeasured)")
manual("rearShockTop", (32.9, 94.5, -100.5), "[RV] tower hole 2 of 4 (kit, p.13): 15.8 mm outboard / 65.2 mm above the inner arm pin (pill); [TV] shock axis 24 mm ahead of the axle")
manual("rearShockBottom", (rLO.x - 17.5, rLO.y - 6.0, -100.5), "[RV] arm hole C (p.18, p.24 overlay dot): 17.5 mm inboard / 6.0 mm below the outer pin; [TV] z")
# eleventh pass (your engine test: 'too far toward the wheels'): that was a misread. The kit dot (p.18 Bag 9 Step 8
# and the p.24 setup sheet) is on the MIDDLE dropper hole, B: 25.3 mm inboard of the outer pin on p.18 (C 21.9,
# A 28.4), 24.5 mm on your rear photo (perspective-corrected). Same 6 mm under the arm line (0.6 mm more drop
# along the 4.2 deg arm).
manual("rearShockBottom", (rLO.x - 25.3, rLO.y - 6.6, -100.5), "eleventh pass: dropper hole B (the kit dot on p.18 Bag 9 Step 8 and p.24), 25.3 mm inboard of the outer pin (your photo: 24.5)")
# 33rd pass (user: "A", the inner camber ball sets x / z from the exact top view): [RC] p.15 ball centre (5.5 mm ball,
# hex socket on top) at x 18.35, z -136.25. Height from the 3/4 views (camber link fitted): the hex top shows in the
# open cup at y 59.65 [REAR3Q], 59.55 [ISO p19], 59.6 [ISO p20b]; flat top ~2.2 above the centre -> y 57.4.
# Set after the [RV] re-pose, so the hub pose is unchanged and only the link length follows.
manual("rearUpperInner", (18.35, 57.4, -136.25), "[RC] p.15 exact top view: ball centre x 18.35, z -136.25; height from REAR3Q / ISO p19 / ISO p20b hex top y 59.6 - 2.2")
# 33rd pass (user: apply): [RC] p.15 exact top view, the bone runs level at z -122.7 from the outdrive cup (x 15) to the
# hub (x 85); the old z -131.1 ("b71 6", unmeasured) left the outdrive 8 mm behind. Gearbox, idler and outdrives follow.
manual("driveshaftInner", (P("driveshaftInner").x, P("driveshaftInner").y, -123.0), "[RC] p.15 exact top view: the bone runs level at z -122.7 from the outdrive cup (x 15) to the hub (x 85)")
# TEST ONLY (env B71_HP_TEST, never in a real build): the user's [TV] overlay zones -- tie-rod outer ball 2.6 mm
# forward ("tie"), rear wheel centre 1.7 mm inboard ("rear")
_hpt = os.environ.get("B71_HP_TEST", "")
if "tie" in _hpt:
    manual("frontTieOuter", tuple(P("frontTieOuter") + Vector((0, 0, 2.6))), "TEST [TV] overlay: 2.6 mm forward")
if "cam" in _hpt:
    manual("rearUpperOuter", (P("rearUpperOuter").x, P("rearUpperOuter").y, -124.5), "TEST [RC p.15] exact top view: hub-top link screw at x 90.5, z -124.5 ([TV] also read the ball forward)")
if "rear" in _hpt:
    manual("rearWheelCenter", tuple(P("rearWheelCenter") - Vector((1.7, 0, 0))), "TEST [TV] overlay: 1.7 mm inboard")
# TEST ONLY (env B71_ALIGN = tools/alignment.json, never in a real build): the hardpoints the user moved in the
# alignment tool ("proposed_hardpoints", right-side values, build frame mm). A real build takes them only once the user
# approves them, as manual() lines with their own notes.
_align = os.environ.get("B71_ALIGN", "")
if _align:
    _aj = json.load(open(_align, encoding="utf-8"))
    for _k, _pr in sorted(_aj.get("proposed_hardpoints", {}).items()):
        if _k in G and len(G[_k]) == 3 and _pr.get("p") and _pr.get("status", "proposed") != "rejected":
            manual(_k, tuple(_pr["p"]), f"TEST [ALIGN] alignment.json rev {_aj.get('rev')}: {_pr.get('from', '')}" + (f" ({_pr['note']})" if _pr.get("note") else ""))
DEBUG_POSE = {"rear arm / hub turn (deg)": [round(math.degrees(th_arm), 2), round(math.degrees(ph_hub), 2)],
              "rear axle above outer pin (manual 10.5), hub ball above / inboard of it (manual 29.8 / 4.3)":
              [round((P("rearWheelCenter") - rLO).y, 1), round((P("rearUpperOuter") - rLO).y, 1), round(rLO.x - P("rearUpperOuter").x, 1)]}

# The kit setup (env B71_SETUP_OUT) is written at the end, with the hardpoint empties: it carries the B5 tyres' size.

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
    "spring":   ((0.42, 0.20, 0.55, 1), 1.0, 0.35),      # coated steel: a metal
    "servo":    ((0.12, 0.12, 0.13, 1), 0.0, 0.50),
    "battery":  ((0.10, 0.10, 0.11, 1), 0.0, 0.40),
    "motor":    ((0.20, 0.22, 0.25, 1), 1.0, 0.35),
    "gear":     ((0.85, 0.85, 0.85, 1), 0.0, 0.50),
    "body":     ((0.04, 0.16, 0.55, 1), 0.0, 0.15),      # painted polycarbonate (your photo: blue)
    "window":   ((0.78, 0.82, 0.86, 1), 0.0, 0.10),
    "wing":     ((0.90, 0.91, 0.93, 1), 0.0, 0.15),      # clear polycarbonate, painted white (your photo)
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
        # a filled curve comes out as separate cap and side sheets: weld them into one closed shell
        bmesh.ops.remove_doubles(tm, verts=tm.verts, dist=WELD_MM)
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

    def mesh(self, verts, faces, mat):
        """Imported triangles / polygons as they are (B5 wheels, B5 CAD parts): they join the part after its bevel and
        booleans, keeping their own edges."""
        if not hasattr(self, "raw"):
            self.raw = []
        self.raw.append((list(verts), list(faces), mat))

    def hw(self, key, o, z, x, mat, keep=None):
        """A B5 CAD hardware part (HW) at origin o, its axis along z, its cross axis toward x. keep(local z) -> bool
        drops the faces hidden inside what it plugs into (threads)."""
        L, F = HW[key]
        z = z.normalized()
        x = (x - z * x.dot(z)).normalized()
        y = z.cross(x)
        if keep:
            F = [f for f in F if any(keep(L[i][2]) for i in f)]
        self.mesh([o + x * a + y * b + z * c for a, b, c in L], F, mat)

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
    def link(self, a, b, cup=22.4, head=4.6, neck=3.4, rod=1.75, up=None):
        if HW and cup > 15.0:                                    # 45th pass: B5 CAD rod ends 91453 + turnbuckle 6263
            n = (b - a).normalized()
            up = up or Vector((0, 1, 0))
            self.hw("91453", a, n, up, "plastic")
            self.hw("91453", b, -n, up, "plastic")
            gap = (b - a).length - 2 * HW_EYE_TO_SHANK
            self.hw("6263", (a + b) / 2, n, up, "steel", keep=lambda c: abs(c) < gap / 2 + 1.0)
            return gap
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

    def ballstud(self, ball, toward, length=7.0, flange=None):
        """Ball at `ball`, shank running `length` mm along `toward` (into the part it screws into). flange: the
        heavy-duty ballstud's head (91048 / 91049, [FV] p.24 camber stud): neck r 1.3, flange r 2.7 ending `flange`
        mm under the ball."""
        t = toward.normalized()
        if HW:                                                   # 45th pass: B5 CAD ballstuds, thread clipped at `length`
            side = t.cross(Vector((0, 1, 0)) if abs(t.y) < 0.9 else Vector((1, 0, 0)))
            self.hw("91049" if flange else "91047", ball, t, side, "steel", keep=lambda c: c < length)
            return
        self.sphere(ball, 2.9, "steel", 16, 8)
        if flange:
            self.lathe(ball, t, [(0, 1.5), (1.3, 2.4), (1.3, flange - 1.1), (2.7, flange - 1.1), (2.7, flange), (1.5, flange),
                                 (1.5, length), (0, length)], "steel", 16)
            return
        self.lathe(ball, t, [(0, 1.5), (2.2, 2.4), (3.0, 3.0), (3.0, 3.8), (1.6, 3.8), (1.6, length), (0, length)], "steel", 16)

# SeeD model frame (mm, left-handed) -> Blender (m): bx = -x, by = -z, bz = y
CONV = Matrix(((-0.001, 0, 0, 0), (0, 0, -0.001, 0), (0, 0.001, 0, 0), (0, 0, 0, 1)))

def clean_bm(bm, weld):
    """Game-engine hygiene (FBX -> SeeD has no 'auto-smooth / recalc normals' safety net): weld coincident
    verts, drop degenerate faces, triangulate (n-gons can be concave, a fan triangulation then goes wrong),
    then orient every connected shell outward by its signed volume (recalc_face_normals alone can leave a
    whole shell inside out)."""
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=weld)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=weld * 0.1)
    bmesh.ops.triangulate(bm, faces=bm.faces, quad_method="BEAUTY", ngon_method="BEAUTY")
    bad = [f for f in bm.faces if f.calc_area() <= (weld * 0.01) ** 2]
    if bad:
        bmesh.ops.delete(bm, geom=bad, context="FACES_ONLY")
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.faces.ensure_lookup_table()
    seen = set()
    for f0 in bm.faces:
        if f0.index in seen:
            continue
        stack, comp = [f0], []
        seen.add(f0.index)
        while stack:
            f = stack.pop()
            comp.append(f)
            for e in f.edges:
                for g in e.link_faces:
                    if g.index not in seen:
                        seen.add(g.index)
                        stack.append(g)
        c = sum((v.co for f in comp for v in f.verts), Vector()) / max(1, sum(len(f.verts) for f in comp))
        vol = 0.0
        for f in comp:
            a, b, d = (v.co - c for v in f.verts[:3])
            vol += a.dot(b.cross(d))
        if vol < 0:
            bmesh.ops.reverse_faces(bm, faces=comp)

WELD_MM = 1e-4      # build units (mm); 0.1 um

def emit(part, parent=None, collection=None, bevel=0.35):
    """Bake a Part into an object: optional boolean cuts, a small edge bevel (angle-limited, so the
    plates' rounded edges and the lathed curvature are left alone), then convert to the Load-visual frame."""
    bmesh.ops.remove_doubles(part.bm, verts=part.bm.verts, dist=WELD_MM)      # booleans need closed input
    bmesh.ops.recalc_face_normals(part.bm, faces=part.bm.faces)
    if part.cuts is not None:
        bmesh.ops.remove_doubles(part.cuts.bm, verts=part.cuts.bm.verts, dist=WELD_MM)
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
    for verts, faces, mat in getattr(part, "raw", []):
        mats = [m.name for m in ob.data.materials]
        if get_mat(mat).name not in mats:
            ob.data.materials.append(get_mat(mat))
            mats.append(get_mat(mat).name)
        mi = mats.index(get_mat(mat).name)
        vs = [bm.verts.new(v) for v in verts]
        for f in faces:
            try:
                bm.faces.new([vs[i] for i in f]).material_index = mi
            except ValueError:
                pass
    bmesh.ops.transform(bm, matrix=CONV, verts=bm.verts)
    clean_bm(bm, WELD_MM * 0.001)                       # metres now; CONV mirrors (det < 0), so this also re-orients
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

# ---- B5 wheels and tyres (eleventh pass, your request): the AE rims + Pro-Line tyres of B5WithShocks.fbx, the
# file the engine already loads fine, instead of the lathed stand-ins. Read once, per corner (its own side, not a
# mirror), into the build frame (mm) about the TYRE's bounding-box centre; placed on this model's wheel centre and
# axle below. Their size goes to the kit setup's "model tire" radius / width (the engine scales the 3D wheel to
# the setup's tyre from those).
B5_FBX = os.path.join(os.path.dirname(os.path.abspath(sys.argv[sys.argv.index("--python") + 1])), "B5WithShocks.fbx")
B5_WHEELS = {}      # "Front Right" -> {"centre": Vector mm, "radius", "width", "meshes": [(mat, verts, faces)]}
B5_WING = {}        # "wing" / "mount" -> [(verts (build frame mm), faces)]
# 40th pass (user: "take some B5 parts that would match the B7 and adapt them, starting with the arms"): the B5's
# moulded lower arms with their own hinge pins, per side (Blender +x is the car's left)
B5_ARM_NAMES = {("rear", "Right"): ("Mirror91412(RH)", "91394(Rear, Inner) [X-]", "91394(Rear, Outer) [X-]"),
                ("rear", "Left"): ("91412(RH)", "91394(Rear, Inner) [X+]", "91394(Rear, Outer) [X+]"),
                ("front", "Right"): ("Mirror91526(LH)", "91394(Front, Inner) [X-]", "91394(Front, Outer) [X-]"),
                ("front", "Left"): ("91526(LH)", "91394(Front, Inner) [X+]", "91394(Front, Outer) [X+]")}
B5_ARMS = {}
# 41st pass (user: "hubs and caster blocks"): moulded bodies + the pins that place them. The B5 file's "Caster Block"
# / "Steering Block" groups are swapped against SeeD's (its "Caster Block" holds the axle): by shape, 91400.1 is the
# C-shaped caster block, 91404.1 the steering knuckle, 91414.1 the rear hub carrier.
B5_KNUCKLE_NAMES = {"Left": {"caster": "91400.1(LH)", "steer": "91404.1(LH)", "hub": "91414.1(LH)", "fpin": "91394(Front, Outer) [X+]",
                             "rpin": "91394(Rear, Outer) [X+]", "king": "91402 [X+] | Front Left Steering Block"},
                    "Right": {"caster": "Mirror91400.1(LH)", "steer": "Mirror91404.1(LH)", "hub": "Mirror91414.1(LH)", "fpin": "91394(Front, Outer) [X-]",
                              "rpin": "91394(Rear, Outer) [X-]", "king": "91402 [X-] | Front Right Steering Block"}}
B5_MESHES = {}
def load_b5_wheels():
    objs0, meshes0, mats0 = set(bpy.data.objects), set(bpy.data.meshes), set(bpy.data.materials)
    bpy.ops.import_scene.fbx(filepath=B5_FBX)
    new_objs = [o for o in bpy.data.objects if o not in objs0]
    INV = CONV.inverted()
    for corner in ("Front Right", "Front Left", "Rear Right", "Rear Left"):
        root = next(o for o in new_objs if o.name == corner + " Wheel")
        meshes = []
        for o in root.children_recursive:
            if o.type != "MESH":
                continue
            base = o.name.split(" ")[0]
            if "Pro-Line" in o.name:
                mat = "tire"
            elif base in ("2735-04", "2736-04"):
                mat = "wheel"
            else:
                continue                                # 91047 / 91453: stray screw bits, partly degenerate
            xf = INV @ o.matrix_world
            verts = [xf @ v.co for v in o.data.vertices]
            faces = [tuple(p.vertices) for p in o.data.polygons]
            meshes.append((mat, verts, faces))
        # the tyre's OWN axle and centre, measured from its mesh: the B5 CAD poses its wheels with camber and toe
        # (rear 6.6 deg off +-X), so assuming +-X put the tyre askew on the hardpoint axle SeeD spins it about
        # (wheel wobble). A lathed tyre's vertex spread is smallest along its axis.
        import numpy as np
        tv = np.array([tuple(v) for mat, vs, fs in meshes if mat == "tire" for v in vs])
        mean = tv.mean(0)
        axis = np.linalg.eigh(np.cov((tv - mean).T))[1][:, 0]
        if axis[0] * (1 if corner.endswith("Right") else -1) < 0:
            axis = -axis                                  # outward, like the hardpoint axle
        along = (tv - mean) @ axis
        centre = mean + axis * (along.min() + along.max()) / 2
        radial = np.linalg.norm((tv - centre) - np.outer((tv - centre) @ axis, axis), axis=1)
        lo, hi = tv.min(0), tv.max(0)                    # the setup's tyre size stays the old bounding-box figure (the
        B5_WHEELS[corner] = {"centre": Vector(centre), "axis": Vector(axis), "radius": float(radial.max()),       # rear's
                             "width": float(along.max() - along.min()), "meshes": meshes,                          # true width
                             "setup_radius": float((hi[1] - lo[1]) + (hi[2] - lo[2])) / 4,                        # is 44.0,
                             "setup_width": float(hi[0] - lo[0])}                                                 # not 51.7)
    by_name = {o.name: o for o in new_objs if o.type == "MESH"}
    for key, names in B5_ARM_NAMES.items():
        got = []
        for n_ in names:
            o = by_name[n_]
            xf = INV @ o.matrix_world
            got.append(([xf @ v.co for v in o.data.vertices], [tuple(p.vertices) for p in o.data.polygons]))
        B5_ARMS[key] = {"verts": got[0][0], "faces": got[0][1], "pin_in": got[1][0], "pin_out": got[2][0]}
    for names in B5_KNUCKLE_NAMES.values():
        for n_ in names.values():
            o = by_name[n_]
            xf = INV @ o.matrix_world
            B5_MESHES[n_] = ([xf @ v.co for v in o.data.vertices], [tuple(p.vertices) for p in o.data.polygons])
    # 28th pass (user): the B5's rear wing (Pro-Line Trifecta) and its mount (91531, for where it sits on it)
    for o in new_objs:
        if o.type == "MESH" and (o.name.startswith("Pro-Line Trifecta") or o.name.startswith("91531")):
            xf = INV @ o.matrix_world
            B5_WING.setdefault("wing" if o.name.startswith("Pro-Line") else "mount", []).append(
                ([xf @ v.co for v in o.data.vertices], [tuple(p.vertices) for p in o.data.polygons]))
    load_b5_cad()
    for o in new_objs:
        bpy.data.objects.remove(o)
    for m in [m for m in bpy.data.meshes if m not in meshes0]:
        bpy.data.meshes.remove(m)
    for m in [m for m in bpy.data.materials if m not in mats0]:
        bpy.data.materials.remove(m)
# 44th pass (user: "I also got the original CAD files"): the B5M STEP, tessellated by OpenCASCADE
# (Source\CAD\cad_export.py, 0.05 mm chord / 0.35 rad), replaces the FBX's low-poly bodies. The FBX pins still place them.
B5_CAD = os.path.join(os.path.dirname(B5_FBX), "B5_cad_parts.npz")
B5_CAD_KEYS = {"91412(RH)": "arm_rear_L", "Mirror91412(RH)": "arm_rear_R", "91526(LH)": "arm_front_L", "Mirror91526(LH)": "arm_front_R",
               "91400.1(LH)": "caster_L", "Mirror91400.1(LH)": "caster_R",
               "91414.1(LH)": "hub_L", "Mirror91414.1(LH)": "hub_R"}
def cad_mesh(key):
    import numpy as np
    d = np.load(B5_CAD)
    v = d[key + "/v"].astype(float) * (-1.0, 1.0, 1.0) + (0.0, 22.311, -163.453)    # STEP frame -> build frame (fitted on 5 parts)
    f = d[key + "/f"]
    if True:                                            # the x flip mirrors: keep the faces outward
        f = f[:, ::-1]
    return [Vector(tuple(q)) for q in v], [tuple(int(i) for i in q) for q in f]
def load_b5_cad():
    if not os.path.exists(B5_CAD):
        return
    for key, names in B5_ARM_NAMES.items():
        B5_ARMS[key]["verts"], B5_ARMS[key]["faces"] = cad_mesh(B5_CAD_KEYS[names[0]])
    for n_ in list(B5_MESHES):
        if n_ in B5_CAD_KEYS:
            B5_MESHES[n_] = cad_mesh(B5_CAD_KEYS[n_])
    report["B5 bodies from the STEP"] = sorted(B5_CAD_KEYS.values())
# 45th pass (user: "ball studs, turnbuckles with their plastic eyes ... done once then instantiated"): B5 CAD hardware
# (cad_export.py with a name list), each in a local frame measured from its own shape -- ballstud: origin at the ball
# centre, z down the shank; rod end: origin at the eye centre, z down the shank, x along the eye's hole; turnbuckle:
# origin at its middle, z along it.
B5_HW = os.path.join(os.path.dirname(B5_FBX), "B5_cad_hw.npz")
HW = {}
HW_EYE_TO_SHANK = 0.0
def load_hw():
    global HW_EYE_TO_SHANK
    import numpy as np
    if not os.path.exists(B5_HW):
        return
    d = np.load(B5_HW)
    for key in ("6263", "91453", "91047", "91049"):
        v, f = d[key + "/v"].astype(float), d[key + "/f"]
        m = v.mean(0)
        E = np.linalg.eigh(np.cov((v - m).T))[1]
        x, e1, z = E[:, 0], E[:, 1], E[:, 2]
        t = (v - m) @ z
        if key in ("91047", "91049"):
            r = np.linalg.norm((v - m) - np.outer(t, z), axis=1)
            if r[t > t.max() - 2].max() > r[t < t.min() + 2].max():
                z, t = -z, -t                                    # the ball end at the low end
            s = v[t < t.min() + 4.0]                             # sphere fit on the ball's cap
            A = np.c_[2 * s, np.ones(len(s))]
            c = np.linalg.lstsq(A, (s ** 2).sum(1), rcond=None)[0][:3]
            o = m + z * ((c - m) @ z)
        elif key == "91453":
            s1 = (v - m) @ e1
            if np.ptp(s1[t > t.max() - 3]) > np.ptp(s1[t < t.min() + 3]):
                z, t, e1, s1 = -z, -t, -e1, -s1                  # the eye at the low end
            W = np.ptp(s1)
            s2 = (v - m) @ x
            o = m + z * (t.min() + W / 2) + e1 * (s1.max() + s1.min()) / 2 + x * (s2.max() + s2.min()) / 2
            HW_EYE_TO_SHANK = float(t.max() - (t.min() + W / 2))
        else:
            o = m + z * (t.max() + t.min()) / 2
        y = np.cross(z, x)
        L = (v - o) @ np.c_[x, y, z]
        HW[key] = ([tuple(q) for q in L], [tuple(int(i) for i in q) for q in f])
    report["B5 CAD hardware: rod end eye centre to shank end (mm)"] = round(HW_EYE_TO_SHANK, 2)
load_hw()
load_b5_wheels()
report["B5 tyres (mm): front radius / width, rear radius / width"] = [round(B5_WHEELS["Front Right"]["radius"], 2), round(B5_WHEELS["Front Right"]["width"], 2),
                                                                     round(B5_WHEELS["Rear Right"]["radius"], 2), round(B5_WHEELS["Rear Right"]["width"], 2)]
report["B5 tyres as written to the setup (old bounding-box figures; mm)"] = [round(B5_WHEELS[c][k], 2) for c in ("Front Right", "Rear Right") for k in ("setup_radius", "setup_width")]

def b5_arm(name, end, side, inner0, inner1, outer0, outer1, ax):
    """40th pass: the B5 lower arm of this end / side, re-mapped onto the B7.1 hinge pins. Frames on both: U along the
    inner pin, V across to the outer pin, N up. A B5 vertex keeps its U and N offsets; V is stretched to the B7.1
    pin-to-pin; along U it slides so the B5 inner tube and outer clevis centres land on the B7.1 ones (linear in V)."""
    import numpy as np
    src = B5_ARMS[(end, side)]
    def pca(vs):
        a_ = np.array([tuple(v) for v in vs]); m_ = a_.mean(0)
        return Vector(m_), Vector(np.linalg.eigh(np.cov((a_ - m_).T))[1][:, 2])
    ci5, a5 = pca(src["pin_in"])
    co5, _ = pca(src["pin_out"])
    U = ax.normalized()
    if a5.dot(U) < 0:
        a5 = -a5
    def frame(o_, U_, far):
        V_ = far - o_
        V_ = (V_ - U_ * V_.dot(U_)).normalized()
        N_ = U_.cross(V_)
        return V_, (N_ if N_.y > 0 else -N_)
    V5, N5 = frame(ci5, a5, co5)
    V, N = frame(inner0, U, outer0)
    uvn = [((q - ci5).dot(a5), (q - ci5).dot(V5), (q - ci5).dot(N5)) for q in src["verts"]]
    ov5, ov7 = (co5 - ci5).dot(V5), (outer0 - inner0).dot(V)
    ends = lambda lo, hi: [u for u, v, n in uvn if lo <= v <= hi]
    u_in, u_out = ends(-8.0, 4.0), ends(ov5 - 4.0, ov5 + 8.0)
    m_in5, m_out5 = (min(u_in) + max(u_in)) / 2, (min(u_out) + max(u_out)) / 2
    m_in7, m_out7 = ((inner0 + inner1) / 2 - inner0).dot(U), ((outer0 + outer1) / 2 - inner0).dot(U)
    part = Part(name)
    k = ov7 / ov5
    verts = []
    for u, v, n in uvn:
        f = v / ov5
        verts.append(inner0 + U * (u + (m_in7 - m_in5) * (1 - f) + (m_out7 - m_out5) * f) + V * (v * k) + N * n)
    part.mesh(verts, src["faces"], "plastic")
    DEBUG[name] = {"B5 arm: pin-pin B5 / B7.1, stretch, tube shift, clevis shift, hand B5 / B7.1": [
        round(ov5, 2), round(ov7, 2), round(k, 4), round(m_in7 - m_in5, 2), round(m_out7 - m_out5, 2),
        round(a5.cross(V5).dot(N5)), round(U.cross(V).dot(N))]}
    return part, U, V, N, ov7

def b5_line(name, along):
    """A B5 pin / screw as a line: centroid and long axis (signed like `along`)."""
    import numpy as np
    a_ = np.array([tuple(v) for v in B5_MESHES[name][0]])
    m_ = a_.mean(0)
    d_ = Vector(np.linalg.eigh(np.cov((a_ - m_).T))[1][:, 2])
    return Vector(m_), (d_ if d_.dot(along) > 0 else -d_)

def b5_body(part, name, lines5, lines7):
    """41st pass: a B5 moulded body placed rigidly (Kabsch, no scale) so its two locating lines -- (point, direction)
    pairs in the B5 assembly -- best meet the B7.1 ones. Returns the fit's RMS (mm)."""
    import numpy as np
    src = np.array([tuple(q) for p_, d_ in lines5 for q in (p_, p_ + d_ * 8.0)])
    dst = np.array([tuple(q) for p_, d_ in lines7 for q in (p_, p_ + d_ * 8.0)])
    cs, cd = src.mean(0), dst.mean(0)
    U_, S_, Vt = np.linalg.svd((src - cs).T @ (dst - cd))
    R = Vt.T @ np.diag([1, 1, np.sign(np.linalg.det(Vt.T @ U_.T))]) @ U_.T
    tr = cd - R @ cs
    verts, faces = B5_MESHES[name]
    part.mesh([Vector(R @ np.array(tuple(v)) + tr) for v in verts], faces, "plastic")
    return float(np.sqrt((((src @ R.T + tr) - dst) ** 2).sum(1).mean()))

def strip_plastic(part):
    """41st pass: drop a built part's moulded (plastic) faces, keeping its hardware, before a B5 body goes in."""
    if "plastic" in part.mats:
        mi = part.mats.index("plastic")
        bmesh.ops.delete(part.bm, geom=[f for f in part.bm.faces if f.material_index == mi], context="FACES")

def b5_wheel(part, corner, WC, AX):
    """The B5 wheel of this corner on the model's wheel centre WC and outward axle AX (build frame, mm)."""
    w = B5_WHEELS[corner]
    q = w["axis"].rotation_difference(AX.normalized())          # the tyre's own axle onto the hardpoint axle
    c = w["centre"]
    for mat, verts, faces in w["meshes"]:
        part.mesh([WC + q @ (v - c) for v in verts], faces, mat)
    return w["radius"], w["width"]

col_car = bpy.data.collections.new("B7.1")
bpy.context.scene.collection.children.link(col_car)
col_hp = bpy.data.collections.new("Hardpoints")
bpy.context.scene.collection.children.link(col_hp)

chassis_root = bpy.data.objects.new("Chassis", None)
col_car.objects.link(chassis_root)

SIDES = ((+1, "Right"), (-1, "Left"))
def M(v, s):
    return Vector((v.x * s, v.y, v.z))

DEBUG = dict(DEBUG_POSE)
KNUCKLES_FROM_B5 = set()                                             # 41st pass: B5 caster blocks, steering knuckles, rear hub carriers; 44th: B5 knuckle only; 55th: none (the procedural knuckle scores better in the square-on [FV]/[SV])
ARMS_FROM_B5 = True                                   # 40th pass: the B5's moulded arms re-mapped (False: the built arms)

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
# tenth pass: [TV] p.19 centreline scan -- the car ends at z 184.0 and that last 9 mm is the BUMPER's upturned lip
# (top face 177.6..180.8, front face 180.8..184), so the alu kick-up ends just behind the lip
KICK_TIP_Z = 177.0
KICK_LEN = (KICK_TIP_Z - BEND_Z) / math.cos(KICK)
def on_kick(u, v=0.0):      # point on the kick-up TOP surface, u along it from the bend, v above it
    return Vector((0, TOP, BEND_Z)) + kick_dir * u + kick_up * v

# -------------------------------------------------------------- chassis plate (7075 alu, 2.5 mm), manual p.6
ch = Part("Chassis Plate")
# eighth pass: the plate ends in a narrow TONGUE under the gearbox (p.6 Bag 1, p.9 Bag 4 Step 1: 24 mm wide, ~44 mm
# long, a slot and the two D-mount screws at its end, just behind the rear arm mount D). Ratios read in the plate's
# plane on p.9 (tongue end and edges as the basis); [TV] p.19 shows nothing of the plate behind z -158 or outside
# |x| 20 there. Behind the rails' rear ends the body steps in to |x| <= 36.5 ([TV]: background shows past it at
# z -77..-84) and narrows in a straight edge to |x| 21.7 where the tongue starts.
REAR_END = -157.0
TONGUE_HW, TONGUE_Z = 12.0, -115.0
# [TV] outer edge of plate + side rails (z, half width): the rails sit on the plate edge and converge into the bulkhead
# fourteenth pass: re-read on [TV] p.19 row by row (manual silhouette half width - 0.4 mm of outline/bevel), the
# rails' rear ends round in from z -60 to a tip at z -72, and the front half bulges 2-3 mm more at z 40..55
# 31st pass (user, [TV] overlay): the rear-end rounding reads ~2 mm further forward on both sides (half width 44 at
# z -72.5, 51 at -67.5) -- the first three points moved 2 mm forward (were -71 / -68 / -64)
RAIL = [(-69.0, 45.0), (-66.0, 49.5), (-62.0, 52.0), (-57.0, 53.4), (-50.0, 54.0), (-40.0, 54.8), (-30.0, 55.2), (-20.0, 55.7),
        (-10.0, 56.3), (0.0, 56.6), (30.0, 56.6), (40.0, 56.0), (45.0, 55.0), (50.0, 53.4), (55.0, 51.2), (60.0, 48.8),
        (70.0, 45.2), (80.0, 42.6), (90.0, 40.0), (103.5, 34.0), (123.5, 24.0)]
half = [(REAR_END + 3, TONGUE_HW), (TONGUE_Z - 2.0, TONGUE_HW), (TONGUE_Z, 21.7), (-74.0, 36.5)] + RAIL + [(BEND_Z, 22.0)]
poly = [(TONGUE_HW - 3.0, REAR_END)] + [(hw, z) for z, hw in half] + [(-hw, z) for z, hw in reversed(half)] + [(-TONGUE_HW + 3.0, REAR_END)]
ch_holes = [circle((s * 6.0, REAR_END + 5.5), 1.6, 16) for s in (1, -1)]                   # rear arm mount D screws
ch_holes += [stadium((0.0, REAR_END + 17.0), (0.0, REAR_END + 31.0), 1.75)]                # tongue slot
ch_holes += [circle((0.0, z), 1.6, 16) for z in (-60.0, 45.0)]
ch_holes += [circle((s * 40.0, z), 1.6, 16) for s in (1, -1) for z in (-55.0, -10.0, 35.0)]
ch_holes += [circle((s * 12.0, 118.0), 1.6, 16) for s in (1, -1)]
ch.plate(fillet(poly, 3.0), ch_holes, Vector((0, 0, 0)), X1, Z1, Y1, CB, TOP, "alu", bev=0.3)
# [TV] p.19 column scans + p.7 Bag 2 Step 4 + REAR3Q p.19: a milled channel down the battery bay's centre, edges at
# |x| 6.2 (one shaded dark, one light: a step), z -36 .. +33; 0.6 mm deep
ch.cut().plate(fillet([(-6.2, -36.0), (6.2, -36.0), (6.2, 33.0), (-6.2, 33.0)], 2.0), [], Vector((0, 0, 0)), X1, Z1, Y1, TOP - 0.6, TOP + 1.0, "alu", bev=0.0)
kpoly = [(22.0, 0), (21.0, KICK_LEN - 4), (17.0, KICK_LEN), (-17.0, KICK_LEN), (-21.0, KICK_LEN - 4), (-22.0, 0)]
ch.plate(fillet(kpoly, [0, 3, 3, 3, 3, 0]), [circle((s * 6.0, KICK_LEN - 7.0), 1.6, 16) for s in (1, -1)],   # bumper screws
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
BSM_T = 9.0                                      # ballstud mount block height ([FV] p.24: 1..10 mm above the outer pin)
BK_TOP = min(51.0, P("frontUpperInner").y - (6.0 + BSM_T) * FV_UP.y)   # core top = the ballstud mount's underside
# core block: sloped bottom on the kick-up, flat top, chamfered nose, between the arms
def kick_profile(ua, ub, top_y):
    a, b = on_kick(ua), on_kick(ub)
    return [(a.z, a.y), (b.z, b.y), (b.z, top_y), (a.z, top_y)]
# sixth pass: the pin now starts behind the bend; tenth pass: the core stops at the kick-up tip, the pins' last 3 mm
# run on into the bumper lip
pa, pb, _, _ = kick_profile(max(u0 - 1.0, 0.0), min(u1 + 1.0, KICK_LEN - 0.5), BK_TOP)
report["front bulkhead core top y / kick front y (mm)"] = [round(BK_TOP, 1), round(pb[1], 1)]
core = [pa, pb, (pb[0], min(pb[1] + 4.0, BK_TOP - 0.5)), (pb[0] - 8.0, BK_TOP), (pa[0], BK_TOP)]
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
DEBUG["sub frame vs [FV] frame (angle deg: SUB_UP/FV_UP, SUB_FWD/FV_VIEW)"] = [round(math.degrees(SUB_UP.angle(FV_UP)), 4), round(math.degrees(SUB_FWD.angle(FV_VIEW)), 4)]
bo = Vector((0, fUI.y, fUI.z))
# [FV] p.24 grid zoom + p.8 Bag 2 Step 7 ("-2mm"): raised END BLOCKS under the balls (top 6 mm under the ball, 5.8 deep,
# open below them, |x| 15..31) and a CENTRE 4.7 mm lower, down on the bulkhead core, where the top plate's nose sits.
# Plan (x, fwd) as before (round ends, |x| 31), cut at |x| 15 into the end blocks and the centre
def clip_xs(poly, xa, xb):
    """Sutherland-Hodgman clip of a polygon to xa <= x <= xb."""
    for keep, xc in ((lambda p: p[0] >= xa, xa), (lambda p: p[0] <= xb, xb)):
        out = []
        for i in range(len(poly)):
            a_, b_ = poly[i - 1], poly[i]
            if keep(b_):
                if not keep(a_):
                    t = (xc - a_[0]) / (b_[0] - a_[0]); out.append((xc, a_[1] + (b_[1] - a_[1]) * t))
                out.append(b_)
            elif keep(a_):
                t = (xc - a_[0]) / (b_[0] - a_[0]); out.append((xc, a_[1] + (b_[1] - a_[1]) * t))
        poly = out
    return poly
bsm_plan = hull([((-fUI.x - 2.1, 0.0), 6.5), ((fUI.x + 2.1, 0.0), 6.5), ((0.0, -2.0), 7.0)])   # 55th pass [FV]: ends at |x| 29.8
bsm.plate(clip_xs(bsm_plan, -15.0, 15.0), [], bo, X1, SUB_FWD, SUB_UP, -6.0 - BSM_T, -10.7, "plastic")      # centre
for xa, xb in ((15.0, 40.0), (-40.0, -15.0)):
    bsm.plate(clip_xs(bsm_plan, xa, xb), [], bo, X1, SUB_FWD, SUB_UP, -11.2, -6.8, "plastic")              # end blocks ([FV] 55th pass: 4.4 thick)
for s, _ in SIDES:
    bsm.ballstud(M(fUI, s), -SUB_UP, 8.0)
emit(bsm, chassis_root, col_car)

bump = Part("Front Bumper")
# bumper 92427 (p.8 Bag 2 Step 7): a narrow moulded shield, NOT a wide skid. A base under the kick-up (two M3 x 14
# FHCS up through it, the plate and into the bulkhead) and an upturned lip in front of the kick-up tip that also
# takes the hinge pins' front ends. Tenth pass, measured:
#   [TV] p.19: lip top face z 177.6..180.8, front face to z 184.0, |x| 17.6 at the front, 20.8 at its back
#   [FV] p.24 (along the hinge axis): |x| <= 20.2, from 13.0 to 2.5 mm below the outer pin
#   [SV] p.15: nothing of it shows ahead of the bulkhead nose (along <= 25.5 from the axle)
fLO_ = P("frontLowerOuter")
h_kick = (on_kick(0) - fLO_).dot(kick_up)                  # [FV] height of the kick-up top surface
BP_TOP, BP_BOT, BP_HW = -2.5 - h_kick, -13.0 - h_kick, 19.0   # lip top / base bottom above the kick-up top
def kz(z, v):
    """(z, y) of the point v above the kick-up top surface whose car z is z."""
    p = on_kick((z - BEND_Z + v * math.sin(KICK)) / math.cos(KICK), v)
    return (p.z, p.y)
bp_poly = [kz(158.0, -PLATE), kz(158.0, BP_BOT), kz(181.5, BP_BOT), kz(184.0, BP_BOT + 5.0),
           kz(180.8, BP_TOP), kz(177.6, BP_TOP), kz(177.6, -PLATE)]
bump.plate(fillet(bp_poly, [0.5, 1.0, 3.0, 2.5, 1.5, 1.0, 0.0]), [], Vector((0, 0, 0)), Z1, Y1, X1, -BP_HW, BP_HW, "plastic", bev=0.8)
for s in (1, -1):                                          # countersunk screw heads, flush under the base
    bump.lathe(on_kick(KICK_LEN - 7.0, BP_BOT - 0.1) + X1 * (s * 6.0), kick_up, [(0, 0), (2.9, 0), (2.9, 0.2), (0, 0.2)], "steel", 20)
emit(bump, chassis_root, col_car)
report["front bumper: kick-up top above outer pin [FV], lip top / base bottom above the kick-up (mm)"] = \
    [round(h_kick, 2), round(BP_TOP, 2), round(BP_BOT, 2)]

# -------------------------------------------------------------- front shock tower (behind the bulkhead, raked back)
# star-shaped plate (manual p.8 Bag 2): two legs on the bulkhead, waist with a window, arms out to 3 shock holes,
# a centre lobe on top
fST = P("frontShockTop")
tw = Part("Front Shock Tower")
# the [FV] hinge-axis view shows the tower's holes as true circles: the plate is square to the kick-up axis (22.5 deg
# rake), through the shock holes, down to the bulkhead at y 30
TW_AHEAD = 6.0                                   # 22nd pass (user): the shocks hang BEHIND the tower; eyelet 6 mm behind its mid-plane
Wn = FV_UP
Nn = X1.cross(Wn)                                # tower normal (fore-aft-ish), + = forward
top_pt = Vector((0, fST.y, fST.z)) + Nn * TW_AHEAD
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
      (20.5, -24.0), (21.2, -30.0), (21.8, -36.5), (21.2, -38.8), (19.5, -39.5), (14.8, -39.5), (13.2, -39.0),
      (12.0, -38.1), (11.0, -35.6), (9.8, -32.6), (8.2, -29.1), (5.6, -25.9), (0, -25.6)]
# two legs |x| 13..21.8 ([FV] p.24); between them a trapezoid notch, its sides sloping out to the feet (51st pass,
# the exploded tower of manual p.8 Bag 2 Step 7 flattened onto the plate: Match\partfit.py + rectify.py)
tw_half = [(Xs_ - 30.2 + x if x > 9.0 else x, Ws + u) for x, u in TW]
TW_STEP = Vector((2.4, 1.25))                    # 3 overlapping holes rising outward (adjustable shock top)
tw_holes = [circle((s * (Xs_ + k * TW_STEP.x), Ws + k * TW_STEP.y), 1.65, 16) for s in (1, -1) for k in (-1, 0, 1)]
tw_holes += [circle((s * (Xs_ - 15.5), Ws - 4.0), 1.75, 16) for s in (1, -1)]
tw_holes.append(fillet([(-9.0, Ws - 7.6), (9.0, Ws - 7.6), (9.5, Ws - 10.1), (3.6, Ws - 16.4), (-3.6, Ws - 16.4), (-9.5, Ws - 10.1)],
                       [1.5, 1.5, 1.5, 1.8, 1.8, 1.5]))   # centre window: a trapezoid pointing down (p.8 exploded tower; bottom from the square-on [FV], 51st pass)
TW_SCREWS = [(16.0, Ws - 24.9), (17.0, Ws - 35.1)]       # [FV] p.24: countersunk (M3 x 10 FHCS, p.8 Step 8), rings r 3.2
tw_holes += [circle((s * x, w), 3.1, 24) for s in (1, -1) for x, w in TW_SCREWS]
tw.plate(fillet(mirror_x(tw_half), 0.8), tw_holes, base_pt, X1, Wn, Nn, -2.0, 2.0, "carbon", bev=0.3)
for s in (1, -1):                                # flat heads, flush in the countersinks (screws into the top plate's tabs)
    for x, w in TW_SCREWS:
        tw.cyl(base_pt + X1 * (s * x) + Wn * w - Nn * 0.5, base_pt + X1 * (s * x) + Wn * w + Nn * 1.9, 2.85, "steel", 24)
# the bulkhead's two tower posts (p.8 Bag 2), behind the tower: the tower's lower screws go into them
posts = Part("Top Plate Tabs")      # 92586 p.7 Bag 2 Step 5: the moulded tabs + centre block of the top plate
w_lo = (BK_TOP - 1.0 - (base_pt - Nn * 6.0).y) / Wn.y
for s in (1, -1):
    x0, x1 = sorted((s * (Xs_ - 19.0), s * (Xs_ - 8.7)))
    posts.plate(fillet([(x0, w_lo), (x1, w_lo), (x1, Ws - 20.5), (x0, Ws - 20.5)], [0, 0, 2.0, 2.0]),
                [circle((s * a, b), 1.3, 12) for a, b in TW_SCREWS] + [circle((s * 16.5, Ws - 30.0), 2.0, 16)],   # p.7: small/big/small
                base_pt, X1, Wn, Nn, -10.0, -2.0, "plastic")
# centre block between the tabs, its nose between the tower's legs: [FV] p.24 (tower w = FV up + 15.7) |x| 10.5 at the
# notch, tapering to |x| 5 at its front-bottom 6 mm under the legs; p.7 Step 5: a wedge reaching forward and down
NOSE_W = [(5.0, Ws - 45.4), (10.5, Ws - 33.9), (11.5, Ws - 32.0)]
blk = [(-x, w) for x, w in reversed(NOSE_W)] + [(x, w) for x, w in NOSE_W] + [(11.5, Ws - 24.0), (-11.5, Ws - 24.0)]
posts.plate(fillet(blk, [0, 1.0, 2.0, 2.0, 1.0, 0, 1.5, 1.5]), [], base_pt, X1, Wn, Nn, -10.0, -2.5, "plastic")
_nose = posts.plate(fillet([(-5.0, Ws - 45.4), (5.0, Ws - 45.4), (10.5, Ws - 33.9), (-10.5, Ws - 33.9)], [1.0, 1.0, 1.5, 1.5]), [],
                    base_pt, X1, Wn, Nn, -2.5, 2.5, "plastic")
for v in {v for f in _nose for v in f.verts}:           # front face leans forward toward the bottom (wedge)
    d_ = (v.co - base_pt)
    if d_.dot(Nn) > 0.0:
        v.co += Nn * max(0.0, (Ws - 33.9 - d_.dot(Wn)) * 0.35)
# the M3 x 16 BHCS down through the block into the bulkhead (p.7 Step 5): a counterbore in its top
_bh = base_pt + Wn * (Ws - 24.0) - Nn * 6.25
posts.cut().cyl(_bh - Y1 * 4.0, _bh + Y1 * 3.0, 2.9, "plastic", 24)
emit(posts, chassis_root, col_car)
report["front tower rake from vertical (deg)"] = round(math.degrees(math.atan2(-Wn.z, Wn.y)), 1)
emit(tw, chassis_root, col_car)

# front shock tower cover 92580 (p.8 Bag 2 Step 7: a curved moulded shield on the tower's front face over its top bar,
# two M2.5 x 6 BHCS into the tower nut behind). Tenth pass, from views square to the tower (it is square to the kick):
#   [SV] p.15 from above the tower: a band 7.5 .. 15 mm ahead of the tower's top-centre (along the hinge axis), open to
#        the tower face at |x| 15..21 (background shows between), ends curving back onto the tower before the shock mounts
#   [TV] p.19: the same band as a banana across the top of the tower, z 140..151 on the centreline
#   [FV] p.24 is drawn without it (the setup-sheet render shows the tower's top bar and holes bare), hidden there
# Plan in (x, ahead of the tower's centre plane); its height follows the top edge of the tower, -7 .. +1 mm, in slabs.
tc = Part("Front Shock Tower Cover")
along_top = (base_pt + Wn * Ws - P("frontWheelCenter")).dot(SUB_FWD)     # top-centre of the tower, along from the axle
TC_B = 2.3                                       # on the tower's front face (22nd pass)
TC_F = TC_B + 5.6                                # 55th pass [SV] p.15 (square down the kick-up): a 5.6 mm deep shell
# [TV] p.19 + ISO p.19: the cover runs tip to tip over the tower's top (|x| 36.8), front edge falling back ~2 mm at the
# ends, which return onto the tower face above the shock holes
# 55th pass [SV] p.15: the plan is a straight band, front edge level out to square ends at |x| 33.5 (what shows beyond
# them is the tower's top lobe, behind the tower face)
TC_HALF = [(0.0, TC_F), (10.0, TC_F), (20.0, TC_F), (30.0, TC_F - 0.1), (32.6, TC_F - 0.4), (33.5, TC_F - 1.4),
           (33.6, 2.6), (31.0, 2.0), (29.5, TC_B)]
tc_plan = fillet(TC_HALF + [(-x, n) for x, n in reversed(TC_HALF)] + [(0.0, TC_B)], 1.2)
TW_TOP = [(x, u) for x, u in TW[:11]]                                    # top edge of the tower (x, above Ws)
def tw_top(x):
    x = abs(x)
    for (xa, ua), (xb, ub) in zip(TW_TOP, TW_TOP[1:]):
        if xa <= x <= xb:
            return ua + (ub - ua) * (x - xa) / max(xb - xa, 1e-6)
    return TW_TOP[-1][1]
def clip_x(poly, xa, xb):
    """Sutherland-Hodgman clip of a polygon to xa <= x <= xb."""
    for keep, xc in ((lambda p: p[0] >= xa, xa), (lambda p: p[0] <= xb, xb)):
        out = []
        for i in range(len(poly)):
            a, b = poly[i - 1], poly[i]
            if keep(b):
                if not keep(a):
                    t = (xc - a[0]) / (b[0] - a[0]); out.append((xc, a[1] + (b[1] - a[1]) * t))
                out.append(b)
            elif keep(a):
                t = (xc - a[0]) / (b[0] - a[0]); out.append((xc, a[1] + (b[1] - a[1]) * t))
        poly = out
    return poly
def resample(poly, step=1.0):
    out = []
    for i in range(len(poly)):
        a_, b_ = poly[i], poly[(i + 1) % len(poly)]
        n_ = max(1, int(math.dist(a_, b_) / step))
        out += [(a_[0] + (b_[0] - a_[0]) * k / n_, a_[1] + (b_[1] - a_[1]) * k / n_) for k in range(n_)]
    return out
# the band spans w = Ws - 7 .. Ws + 1, then every vertex is lifted by the tower's top edge at its x: one smooth shell
# p.8 Step 7: a thin moulded shell, not a solid band: a 2 mm front wall the full 8 mm height and a 2 mm top over the
# band's depth (open behind and below)
TC_DROP, TC_END_RISE = 8.4, 0.45                # 51st pass, p.8 exploded cover: a 9 mm front face whose ends stay low
def tc_lift(faces, h):
    for v in {v for f in faces for v in f.verts}:
        x_ = (v.co - base_pt).dot(X1)
        low = min(max((Ws + 1.0 - (v.co - base_pt).dot(Wn)) / h, 0.0), 1.0)        # 0 on the top face, 1 on the bottom
        v.co += Wn * (tw_top(x_) + low * (h / 8.0) * min(max((abs(x_) - 22.0) * TC_END_RISE, 0.0), 4.5))   # clear the shock holes
_front = [(x, n) for x, n in TC_HALF[:6]]
_wall = [(-x, n) for x, n in reversed(_front)] + _front + [(x, n - 2.0) for x, n in reversed(_front)] + [(-x, n - 2.0) for x, n in _front]
_wall = [p_ for i, p_ in enumerate(_wall) if i == 0 or p_ != _wall[i - 1]]
tc_lift(tc.plate(resample(_wall, 1.0), [], base_pt, X1, Nn, -Wn, -(Ws + 0.6), -(Ws - TC_DROP), "plastic", bev=0.2), TC_DROP + 0.6)
# the top: its front edge 0.4 mm inside the wall's front face, its top 0.4 above the wall's (no shared faces)
_lip = [(x, n - 0.4) if i < 6 else (x, n) for i, (x, n) in enumerate(TC_HALF)]
_lip = fillet(_lip + [(-x, n) for x, n in reversed(_lip)] + [(0.0, TC_B)], 1.2)
tc_lift(tc.plate(resample(_lip, 1.0), [], base_pt, X1, Nn, -Wn, -(Ws + 1.0), -(Ws - 1.0), "plastic", bev=0.2), 2.0)
for s in (1, -1):                                          # the two M2.5 screws, through the cover into the tower nut
    hp = base_pt + X1 * (s * (Xs_ - 15.5)) + Wn * (Ws - 4.0)
    tc.cyl(hp + Nn * 2.0, hp + Nn * (TC_F - 1.5), 2.4, "plastic", 16)              # standoff, tower face to the front wall
    tc.lathe(hp + Nn * (TC_F - 0.3), Nn, [(0, 0), (2.4, 0), (2.4, 0.6), (1.8, 1.3), (0, 1.3)], "steel", 16)
emit(tc, chassis_root, col_car)
report["front tower cover band ahead of the tower centre plane (mm)"] = [round(TC_B, 2), round(TC_F, 2)]

studs = Part("Front Tower Hardware")
for s, _ in SIDES:
    t = M(fST, s)
    plane_pt = base_pt + Wn * ((t - base_pt).dot(Wn))
    plane_pt.x = t.x
    dn = (t - plane_pt).normalized()
    studs.cyl(plane_pt - dn * 3.8, t + dn * 4.0, 1.5, "steel", 12)               # M3 x 20 LP SHCS through the tower (p.8)
    studs.cyl(plane_pt - dn * 3.8, plane_pt - dn * 2.0, 2.75, "steel", 24)        # its low head on the front face
    _sp = max(3.0, (t - plane_pt).length - 3.0)
    studs.lathe(plane_pt, dn, [(1.6, 2.0), (3.6, 2.0), (3.6, 3.0), (2.6, _sp), (1.6, _sp)], "alu", 20, loop=True)  # nut + bushing, behind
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
RACK_HW = 24.0                                           # 49th pass: [SV] p.15 end blocks stop at |x| 23.9 (was 27.5)
# 54th pass, p.5 Bag 1 (obj 00575, the rack square down its bores; scale from [SV]'s |x| 23.9): a narrow bar between two
# round bearing bosses on the rack pins, tapered webs forward to the end bosses that take the tie-rod ball studs
RB_X, RB_R, RE_ALONG, RE_R = 9.6, 4.6, 3.7, 3.7
steer.plate(fillet([(-RB_X, -2.5), (RB_X, -2.5), (RB_X, 2.6), (-RB_X, 2.6)], 0.5), [], RACK_O, X1, SUB_FWD, SUB_UP, -2.0, 2.0, "alu")
for s in (1, -1):
    steer.plate(hull([((s * RB_X, 0.0), RB_R), ((s * (RACK_HW - RE_R), RE_ALONG), RE_R)]), [circle((s * RB_X, 0.0), 2.6, 20)],
                RACK_O, X1, SUB_FWD, SUB_UP, -2.5, 2.5, "alu")
    steer.cyl(sub_pt(s * (RACK_HW - 8.5), J_ALONG + RE_ALONG, TI_UP), sub_pt(s * RACK_HW, J_ALONG + RE_ALONG, TI_UP), RE_R, "alu", 24)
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
# servo mount (92418, p.7 Bag 2 Step 4): a bridge straddling the servo BEHIND its flanges -- the four screws go from
# the front through the flanges into the legs. Eleventh pass, [TV] p.19: the mount spans x +-27.5, z 86..99, the
# flange tabs show in front of it at z 99..100.5, its top ends are chamfered (light triangles at |x| 19.6..27.6);
# [SV] p.15: its top front edge sits 6.9 mm above the servo case's top front edge (was in front of the flanges,
# z 101.5..107, 2.2 mm over the case)
TP_REAR_Y = TOP + 15.4                         # 21st pass: the arms slope down to the rail posts, see below
SM_TOP = SV_Y1 + 6.9
sv.plate(fillet([(-27.5, TOP), (-20.5, TOP), (-20.5, SV_Y1 + 0.3), (20.5, SV_Y1 + 0.3), (20.5, TOP), (27.5, TOP),
                 (27.5, SM_TOP - 5.5), (22.0, SM_TOP), (-22.0, SM_TOP), (-27.5, SM_TOP - 5.5)],
                [0, 0, 1.5, 1.5, 0, 0, 1.0, 1.5, 1.5, 1.0]),
         [circle((s * 24.5, y), 1.4, 12) for s in (1, -1) for y in (SV_Y0 + 4.5, SV_Y1 - 4.5)],
         Vector((0, 0, 0)), X1, Y1, Z1, 86.0, 99.0, "plastic")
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
TP_REAR = Vector((0, TP_REAR_Y, 101.0))           # the plate's plane (underside) passes through these two points
TP_T = 2.5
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
    posts.cyl(bp + SUB_UP * t0, bp + SUB_UP * (t1 + TP_T), 2.0, "steel", 12)
    posts.lathe(bp + SUB_UP * (t1 + TP_T), SUB_UP, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 20)   # screw head
    posts.cyl(bp + SUB_UP * t0, bp - SUB_UP * 6.5, 3.6, "plastic", 16)   # hat bushing stack
emit(posts, chassis_root, col_car)

# top plate (92586, p.7 Bag 2 Step 5): a V. Its front block sits on the bulkhead behind the shock tower and carries
# the bellcrank posts; two arms run back and out to tall posts at the side rails' front ends, one M3 x 16 through
# each arm end into its post and one into the bulkhead. Eleventh pass, [TV] p.19 (8x zoom, both sides averaged):
# rail posts r 3.4 at (+-30.25, z 105.25); arm outer edge 34.0 @ z 110 -> 30.5 @ 120 -> 25 @ 128 -> 16 @ 140 ->
# 14.5 @ 142 (then under the tower cover); inner edge 27 @ 106.5 -> 21 @ 116 -> 14 @ 124 -> 8 @ 130.5, apex z 131.8 on
# the centreline; the servo saver, horn and link show through the V. [SV] p.15: the post screw heads sit 10.6 mm
# above the servo case top (12.5 with this plane, kept). Was a ladder frame resting on the servo bridge.
tp = Part("Top Plate")
tdir = (TP_FRONT - TP_REAR)
tl = tdir.length
tn = tdir / tl
tup = X1.cross(tn) * -1 if X1.cross(tn).y < 0 else X1.cross(tn)
_rp0 = sub_pt(0.0, RP_ALONG, TI_UP)
v_b = (Vector((0, top_plate_y(_rp0.z), _rp0.z)) - TP_REAR).dot(tn)
def az(z):                                        # [TV] z -> distance along the plate from TP_REAR
    return (z - TP_REAR.z) / tn.z
RP_X, RP_Z, RP_R = 30.25, 105.25, 3.4             # side rails' front posts
TP_OUT = [(14.5, 142.0), (16.0, 140.0), (19.0, 136.0), (22.5, 132.0), (25.0, 128.0), (27.5, 124.0), (30.5, 120.0),
          (32.5, 116.0), (33.6, 112.0)]
TP_IN = [(27.0, 106.6), (25.0, 110.0), (21.0, 116.0), (17.5, 120.0), (14.0, 124.0), (11.0, 127.5), (8.0, 130.5),
         (4.0, 131.5), (0.0, 131.8)]
_a_in = math.atan2(TP_IN[0][1] - RP_Z, TP_IN[0][0] - RP_X)
_a_out = 0.0                                      # the outer edge runs straight down onto the boss's outboard side
_boss = [(RP_X + RP_R * math.cos(a), RP_Z + RP_R * math.sin(a))
         for a in [_a_out - (_a_out - (_a_in - 2 * math.pi)) * k / 12 for k in range(13)]]   # round the rear end
tp_half = [(11.2, tl)]                         # front: into the moulded block (Top Plate Tabs)
tp_half += [(x, az(z)) for x, z in TP_OUT] + [(x, az(z)) for x, z in _boss[:-1]] + [(x, az(z)) for x, z in TP_IN]
tp_r = [1.0, 1.5] + [3.0] * (len(TP_OUT) - 1) + [0] * (len(_boss) - 1) + [0, 2.0, 3.0, 3.0, 3.0, 3.0, 2.0, 2.0, 0]
tp_poly = mirror_x(tp_half)
# the bellcrank-post screws and the bulkhead screws: where a pair overlaps it is one hole (overlapping hole loops
# break the curve fill, which then filled the V and left the arms empty)
_tph = [(s * BC_POST_X, v_b) for s in (1, -1)]
_tph += [c for c in [(s * 10.0, tl - 4.5) for s in (1, -1)] if all(math.dist(c, h) > 3.4 for h in _tph)]
tp_holes = [circle(c, 1.6, 16) for c in _tph]
tp_holes += [circle((s * RP_X, az(RP_Z)), 1.6, 16) for s in (1, -1)]
tp.plate(fillet(tp_poly, tp_r + tp_r[::-1]), tp_holes, TP_REAR, X1, tn, tup, 0, TP_T, "plastic", bev=0.3)
for s, _ in SIDES:                                # M3 x 16 BHCS into the rail posts
    hp = TP_REAR + X1 * (s * RP_X) + tn * az(RP_Z) + tup * TP_T
    tp.lathe(hp, tup, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 20)
emit(tp, chassis_root, col_car)
DEBUG["top plate: plane y at the rail posts / TOP / servo case top / bellcrank-post z / ear z (mm)"] = [
    round(top_plate_y(RP_Z), 1), round(TOP, 1), round(SV_Y1, 1), round((TP_REAR + tn * v_b).z, 1), round((TP_REAR + tn * (v_b + 3.0)).z, 1)]

# -------------------------------------------------------------- side rails ([TV] outline, converging into the bulkhead)
# moulded rails (p.6): 7 mm wide on the plate edge, two rows of body/strap holes on top,
# dipped between the battery bay and the front
rails = Part("Side Rails")
RW, RH = 7.0, 13.0
RH_FRONT = top_plate_y(RP_Z + RP_R) - TOP
# fourteenth pass: [TV] p.19 + the p.19/p.20 isometric views. Each rail is a moulded tub wall in three sections:
#   rear box z -72..-33 (inner wall x 41, a deep pocket x 42.5..55.5, z -62..-35.5),
#   battery bay z -33..29 (solid, inner face x 48.5; two 5-hole strap pads, holes x 52 on a 4 mm pitch at
#   z -25.8..-9.8 and 6.2..22.2, a round boss at z -2 between them),
#   front channel z 29..RP (outer wall + inner wall from x 48 at z 38 to x 33 at z 100, open between), with
#   the battery-stop hook at its start (z 29.5..36, reaching in to x 31 with a round end).
RAIL_OUT = lambda z: next((hw0 + (hw1 - hw0) * (z - z0) / (z1 - z0) for (z0, hw0), (z1, hw1) in zip(RAIL, RAIL[1:]) if z0 <= z <= z1), RAIL[-1][1])
RAIL_IN = [(-69.0, 43.0), (-65.0, 41.0), (-35.5, 41.0), (-33.0, 43.0), (-32.0, 48.5), (29.5, 48.5),
           (29.5, 36.0), (31.0, 31.6), (34.5, 31.0), (36.0, 34.0), (36.0, 47.0), (38.0, 47.6), (42.0, 47.0), (46.0, 46.2),
           (50.0, 45.0), (54.0, 43.6), (58.0, 42.2), (62.0, 40.9), (66.0, 39.7), (70.0, 38.6), (74.0, 37.6), (78.0, 36.6),
           (82.0, 35.5), (86.0, 34.4), (90.0, 33.4), (94.0, 32.4), (98.0, 31.2)]
# 23rd pass ([TV] p.19 edge scan, both sides): ahead of the battery bay the rail is TWO thin walls with an open channel:
# an outer wall ~2.2 mm on the plate edge and an inner S-wall ~2.4 mm continuing the bay's inner face (x 48) in to the
# front post (inner face above); cross ribs at z ~82 and ~94. (Was one 7 mm solid with a 2 mm groove.)
RAIL_WO, RAIL_WI = 2.2, 2.4
RAIL_LEDGE_H = 3.0                               # battery-bay ledge height (31st pass; not readable in [TV])
RAIL_CH = [(37.5, 80.8), (83.2, 92.8), (95.2, 99.5)]
RAIL_HOLES_Z = [-25.8, -21.8, -17.8, -13.8, -9.8, 6.2, 10.2, 14.2, 18.2, 22.2]
for s, _ in SIDES:
    outer = [(s * hw, z) for z, hw in RAIL if z < RP_Z - 10.0] + [(s * (RP_X + RP_R), RP_Z)]
    inner = [(s * (RP_X - RP_R + 0.5), RP_Z - 1.0)] + [(s * x, z) for z, x in reversed(RAIL_IN)]
    foot = outer + inner
    if s < 0:
        foot = list(reversed(foot))
    rails.plate(fillet(foot, 1.2), [circle((s * 52.0, z), 1.1, 12) for z in RAIL_HOLES_Z], Vector((0, 0, 0)), X1, Z1, Y1, TOP, top_plate_y(RP_Z + RP_R) + 0.5, "plastic")
    rails.cyl(Vector((s * 51.0, TOP, -2.0)), Vector((s * 51.0, TOP + RH + 0.8, -2.0)), 3.3, "plastic", 24)   # boss between the pads
    # 31st pass [TV] p.19, both sides: the battery bay's inner edge is at |x| 40, continuing the rear box's inner wall
    # (x 41) forward past the battery-stop hook to z ~48 -- a low ledge inside the rail's 48.5 face
    ledge = [(s * 40.0, -34.0), (s * 49.0, -34.0), (s * 49.0, 36.0), (s * 47.0, 42.0), (s * 45.5, 48.0), (s * 40.0, 48.0)]
    rails.plate(fillet(ledge if s > 0 else list(reversed(ledge)), [2.5, 0, 0, 0, 0, 1.5]), [], Vector((0, 0, 0)), X1, Z1, Y1,
                TOP, TOP + RAIL_LEDGE_H, "plastic", bev=0.3)
    # pockets, 2 mm floor
    rear_pk = fillet([(s * 42.5, -62.0), (s * 55.5 - s * 2.0, -62.0), (s * (RAIL_OUT(-36.0) - 1.6), -35.5), (s * 42.5, -35.5)], 2.5)
    rails.cut().plate(rear_pk, [], Vector((0, 0, 0)), X1, Z1, Y1, TOP + 2.0, TOP + RH + 5.0, "plastic", bev=0.0)
    inw = lambda z: next((x0 + (x1 - x0) * (z - z0) / (z1 - z0) for (z0, x0), (z1, x1) in zip(RAIL_IN[10:], RAIL_IN[11:]) if z0 <= z <= z1), RAIL_IN[-1][1])
    for za, zb in RAIL_CH:
        zs = [za + (zb - za) * i / 16 for i in range(17)]
        ch_pk = [(s * (RAIL_OUT(z) - RAIL_WO), z) for z in zs] + [(s * (inw(z) + RAIL_WI), z) for z in reversed(zs)]
        if s < 0:
            ch_pk = list(reversed(ch_pk))
        rails.cut().plate(fillet(ch_pk, 0.8), [], Vector((0, 0, 0)), X1, Z1, Y1, TOP + 2.0, TOP + RH_FRONT + 5.0, "plastic", bev=0.0)
# fifteenth pass (user, p.7 Bag 2 Step 4-5): the rails' tops RISE toward the front into tall front ends that the top
# plate's arms land on (no separate post showing). Height over the plate read on the p.19 / p.20 isometric views
# along the rails' outer faces: 9.2 @ z 36, 10.7 @ 56, 11.7 @ 64, then up 16.7 @ 68, 19.7 @ 76, 23.2 @ 84, 27.2 @ 92,
# meeting the top plate's underside at the post.
RH_FRONT = top_plate_y(RP_Z + RP_R) - TOP
# 22nd pass (user, on the model): the steep rise from z 64 to the post was wrong -- the pass-15 heights past z 64 were
# the top plate's arm read as the rail; the rail runs on low and meets the arm's underside at the post
RAIL_BAY_H = 10.5                                 # 46th pass: swept on the ISO / REAR3Q views (13 -> 10.5; flat 10..11, worse below)
rail_top = [(-90.0, RAIL_BAY_H), (24.0, RAIL_BAY_H), (36.0, 9.2), (56.0, 10.7), (64.0, 11.7), (98.0, top_plate_y(98.0) - TOP),
            (RP_Z + 10.0, top_plate_y(RP_Z + 10.0) - TOP)]
trim = rail_top + [(RP_Z + 10.0, RH_FRONT + 30.0), (-90.0, RH_FRONT + 30.0)]
rails.cut().prism(fillet(trim, [0, 0, 6, 6, 4, 4, 0, 0, 0]), Vector((0, TOP, 0)), Z1, Y1, X1, -80.0, 80.0, "plastic")
# 21st pass: the arms land LOWER than the rail tops ([FV] p.24 + [SV] p.15 + the [FV] ray through the arm end into [TV]
# and ISO p.19): ahead of z 98 the rails are notched down to the plate's underside, the arm ends sit in the notches
for s, _ in SIDES:
    rails.cut().plate(fillet([(s * 19.0, az(98.0)), (s * 40.0, az(98.0)), (s * 40.0, az(135.0)), (s * 19.0, az(135.0))], 1.0), [],
                      TP_REAR, X1, tn, tup, 0.0, 40.0, "plastic", bev=0.0)
emit(rails, chassis_root, col_car)
rposts = Part("Side Rail Posts")                  # moulded into the rails' front ends, up to the top plate's arms
for s, _ in SIDES:
    c = Vector((s * RP_X, 0.0, RP_Z))
    rposts.tube(c + Y1 * TOP, c + Y1 * top_plate_y(RP_Z), 1.25, RP_R, "plastic", 28)
emit(rposts, chassis_root, col_car)

# ================================================================================================ REAR END
ra = D("rearLowerAxis")                       # points rearward; sideways lean = toe-in, tilt = anti-squat
rLI = P("rearLowerInner")
report["rear inner pin toe-in (deg)"] = round(math.degrees(math.atan2(ra.x, -ra.z)), 2)
report["rear inner pin anti-squat (deg)"] = round(math.degrees(math.atan2(-ra.y, -ra.z)), 2)
# 34th pass (user: remodel the rear arm from the photo of the part, B7.1_part_photos/rear_arm_top.png, top view, inner
# tube at the bottom, clevis at the top, FRONT edge on the photo's left). tools/trace_part.py traced the outline and
# the four windows (rear_arm_top.json, photo px; the anti-roll-bar ball stud over the left window cleared).
# Calibration read on the photo: both pin axes lean 1.05 deg (tube edges slope 0.0195 / 0.0174, ear-boss tops 0.0170);
# inner pin = tube axis y 554.7 at x 135 (tube 48 px across), outer pin = the ear bosses' crest line y 52.0 at x 163;
# clevis x 50..276 (ears 43 px along the pin, gap 139 px), centre x 163. -> 502.7 px over the 79.2 mm pin-pin = 6.35 px/mm
# (clevis 35.6 mm; [RC] p.15 reads 35).
RA_PHOTO = os.path.join(os.path.dirname(B5_FBX), "B7.1_part_photos", "rear_arm_top.json")
RA_SLOPE, RA_IN, RA_OUT, RA_CX = 0.0185, (135.0, 554.7), (163.0, 52.0), 163.0
RA_CLEVIS_PX, RA_EAR_PX = 226.0, 43.0
RA_TUBE_PX = (21.0, 250.0, 557.0)            # inner tube ends (x) on its axis row
RA_DU = 1.5                                  # [RC] p.15 exact top view: the traced outline + windows fit best 1.5 mm further
                                             # back along the pin than centred on the hub (chamfer 4.84 -> 3.27 px)
def ra_px_mm(ov):
    th = math.atan(RA_SLOPE)
    return ov / (math.cos(th) * (RA_IN[1] - RA_OUT[1]) - math.sin(th) * (RA_IN[0] - RA_OUT[0]))
def ra_tube(ov):
    """inner tube from the photo: (centre offset from the clevis centre along the pin, + = backward; half length) mm."""
    th = math.atan(RA_SLOPE); c_, s_ = math.cos(th), math.sin(th); k_ = ra_px_mm(ov)
    rx = lambda x, y: x * c_ + y * s_
    x0, x1 = rx(RA_TUBE_PX[0], RA_TUBE_PX[2]), rx(RA_TUBE_PX[1], RA_TUBE_PX[2])
    xc = rx(RA_CX, (RA_IN[1] + RA_OUT[1]) / 2)
    return ((x0 + x1) / 2 - xc) * k_, (x1 - x0) / 2 * k_
_ra = json.load(open(RA_PHOTO))

# 34th pass: the C / D mounts close on the inner tube as the photo places it (it was a fixed +-24.75 about z -128)
_rLO = P("rearLowerOuter")
_ov = ((_rLO - rLI) - ra.normalized() * (_rLO - rLI).dot(ra.normalized())).length
_tc_off, _t_half = ra_tube(_ov)
_tc = (_rLO + ra * ((P("rearWheelCenter") - _rLO).dot(ra) + RA_DU) - rLI).dot(ra) + _tc_off
rp0 = rLI + ra * (_tc - _t_half - 8.5)       # front end (C mount); the tube starts 8.5 behind it
rp1 = rLI + ra * (_tc + _t_half + 8.5)       # rear end (D mount)

mounts = Part("Rear Arm Mounts C D")
p = rp0 + ra * 4.0                            # C (front)
prof = fillet([(-25.0, TOP), (25.0, TOP), (25.0, p.y + 1.0), (20.0, p.y + 5.0), (-20.0, p.y + 5.0), (-25.0, p.y + 1.0)], [0, 0, 1.5, 2, 2, 1.5])
mounts.plate(prof, [], Vector((0, 0, p.z)), X1, Y1, Z1, -4.0, 4.0, "alu", bev=0.4)
# 38th pass (user, 2026-12-08): [RV] p.24's camera had the car centre 3.16 mm right of the picture's border, which IS
# the centreline (the user's mirrored points via TV/RC agree to 0.5 px): every |x| read on [RV] with the old camera is
# 3.16 mm too far out. Absolute [RV] readings below are corrected with RV_DX; ones relative to a hardpoint move with it.
RV_DX = 3.16
rvs = lambda x: math.copysign(abs(x) - RV_DX, x)
# D (rear), [RV] p.24 grid zoom: a low centre block (top y 30.4) between two eyes (centre |x| 19.4 / y 29.9, r 4.85)
# that carry the hinge-pin pills (rounded squares 5.8 x 5.5 at |x| 19.7 / y 29.55, standing proud of the eye)
p = rp1 - ra * 4.0
_arc = [(19.4 - RV_DX + 4.85 * math.cos(math.radians(a)), 29.9 + 4.85 * math.sin(math.radians(a))) for a in range(174, -1, -12)]
d_half = [(0.0, 30.4), (14.6 - RV_DX, 30.4)] + _arc[1:] + [(24.25 - RV_DX, TOP), (0.0, TOP)]
_px = 19.7 - RV_DX
pill = lambda s_, i: fillet([(s_ * _px - 2.9 + i, 26.8 + i), (s_ * _px + 2.9 - i, 26.8 + i), (s_ * _px + 2.9 - i, 32.3 - i), (s_ * _px - 2.9 + i, 32.3 - i)], 1.2 - i)
mounts.plate(fillet(mirror_x(d_half), 0.6), [pill(s_, 0.0) for s_ in (1, -1)], Vector((0, 0, p.z)), X1, Y1, Z1, -4.0, 4.0, "alu", bev=0.4)
for s_ in (1, -1):
    mounts.plate(pill(s_, 0.3), [], Vector((0, 0, p.z)), X1, Y1, Z1, -4.6, 4.0, "plastic", bev=0.3)
emit(mounts, chassis_root, col_car)
rpins = Part("Rear Hinge Pins")
for s, _ in SIDES:
    rpins.cyl(M(rp0, s), M(rp1, s), 1.75, "steel", 12)
emit(rpins, chassis_root, col_car)

# [TV]: spur (78T 48P, 41.3 mm pitch dia) on the right at x +21..+27.6; motor across the car, x -32.4..+19.6,
# centre z -52.5; 25T pinion (13.2 mm) -> centre distance 27.25. Pass 27 (user: "the spur is placed too high"):
# [TV] grid zoom shows the slipper shaft end at z -80 (the teeth at z -65..-45 are the PINION, not the spur's front
# edge as read before), and [REAR3Q] p.19 puts the slipper hub ~45 px lower -> solving both: centre y ~45, z ~-80,
# i.e. at about motor-axis height, 27.5 behind it (= the pinion mesh). Spur kept 0.8 mm clear of the chassis plate.
DI = P("driveshaftInner")
MOT_C = Vector((0, TOP + 19.0, -52.5))
SPUR_C = Vector((21.0, TOP + 22.0, MOT_C.z - math.sqrt(27.25 ** 2 - (TOP + 22.0 - MOT_C.y) ** 2)))
IDLER = ((DI.z + SPUR_C.z) / 2 - 1.0, (DI.y + SPUR_C.y) / 2 + 2.0)   # between the diff and the top shaft
# 28th pass, p.12 Bag 6 Step 4 order outward: gearbox, guard, motor mount 92439, inner hub, pad, spur, pad, outer hub,
# screw. [TV] p.19: slipper stack x 20..30, screw head to 35.6; [REAR3Q] hub solves to x ~35 at z -80
MM_X1, SPUR_X = 24.0, 26.5                       # motor mount outer face, spur gear inner face

# gearbox (3-gear laydown, p.11-12): case side profile round the diff, idler and top shaft, drums for the bearings
gb = Part("Gearbox")
gprof = hull([((DI.z, DI.y), 14.5), (IDLER, 10.5), ((SPUR_C.z, SPUR_C.y), 8.0), ((-150.0, TOP + 2.0), 2.0), ((-96.0, TOP + 2.0), 2.0)])
gb.plate(gprof, [circle((DI.z, DI.y), 6.5, 24), circle(IDLER, 2.5, 16), circle((SPUR_C.z, SPUR_C.y), 2.6, 16)],
         Vector((0, 0, 0)), Z1, Y1, X1, -10.0, 10.0, "plastic", bev=0.8)
for s in (1, -1):
    gb.tube(Vector((s * 9.5, DI.y, DI.z)), Vector((s * 15.5, DI.y, DI.z)), 6.5, 12.5, "plastic", 36)
    gb.tube(Vector((s * 9.5, IDLER[1], IDLER[0])), Vector((s * 12.5, IDLER[1], IDLER[0])), 2.5, 8.0, "plastic", 28)
gb.tube(Vector((9.5, SPUR_C.y, SPUR_C.z)), Vector((17.5, SPUR_C.y, SPUR_C.z)), 2.6, 6.5, "plastic", 28)
# [RV] p.24 column scans: behind the outdrives the case's rear shows a bar across to |x| 28.1 (y 42.5..48, end caps
# r 2.7 at |x| 28.1..29.6, y 47) under a band to |x| 24.5 (y 48..52.5); nothing of the case shows above 52.5
GB_RZ = -147.0                                # rear face, behind the diff drum (case rear -145.6 at the diff height)
gb.box(Vector((-28.1 + RV_DX, 42.5, GB_RZ)), Vector((28.1 - RV_DX, 48.0, GB_RZ + 8.0)), "plastic")
gb.box(Vector((-24.5 + RV_DX, 48.0, GB_RZ)), Vector((24.5 - RV_DX, 52.5, GB_RZ + 8.0)), "plastic")
for s_ in (1, -1):
    gb.cyl(Vector((s_ * (28.1 - RV_DX), 47.0, GB_RZ + 4.0)), Vector((s_ * (29.6 - RV_DX), 47.0, GB_RZ + 4.0)), 2.7, "steel", 6)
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
           Vector((SPUR_X, SPUR_C.y, SPUR_C.z)), Z1, Y1, X1, 0.0, 3.0, "gear", bev=0.2)
_sc = lambda x: Vector((x, SPUR_C.y, SPUR_C.z))
spur.tube(_sc(MM_X1 + 0.2), _sc(SPUR_X - 1.0), 2.6, 13.0, "alu", 40)              # 91803 inner slipper hub
spur.tube(_sc(SPUR_X - 1.0), _sc(SPUR_X), 7.0, 14.0, "tire", 40)                    # slipper pad
spur.tube(_sc(SPUR_X + 3.0), _sc(SPUR_X + 4.0), 7.0, 14.0, "tire", 40)              # slipper pad
spur.tube(_sc(SPUR_X + 4.0), _sc(SPUR_X + 5.5), 3.0, 14.0, "alu", 40)              # 92451 outer slipper hub
spur.lathe(_sc(SPUR_X + 5.5), X1, [(0, 0), (4.5, 0), (4.5, 1.5), (3.0, 3.6), (0, 3.6)], "steel", 6)   # 92448 screw, spring
emit(spur, chassis_root, col_car, bevel=0)
# 92427 spur gear guard (p.12 Bag 6 Step 4): a curved shield over the spur's top and back, on the gearbox. [TV] p.19
# shows it as the band x 19.6..30.3 over z -102..-70 -> an arc r 22.3..24.8 about the top shaft from 66 deg (forward
# of the top) round to 200 deg (behind and below the shaft)
sg = Part("Spur Gear Guard")
_arc = [(SPUR_C.z + r * math.cos(math.radians(a)), SPUR_C.y + r * math.sin(math.radians(a)))
        for r, rng in ((24.8, range(66, 201, 6)), (22.3, range(200, 65, -6))) for a in rng]
sg.plate(fillet(_arc, 0.6), [], Vector((0, 0, 0)), Z1, Y1, X1, 21.0, 30.5, "plastic", bev=0.3)
emit(sg, chassis_root, col_car)

mot = Part("Motor")
mot.lathe(Vector((19.6, MOT_C.y, MOT_C.z)), -X1, [(0, 0), (15.5, 0), (17.0, 0.6), (17.0, 3.2), (18.0, 3.8), (18.0, 40.0),
                                                  (17.4, 40.5), (17.4, 42.0), (18.0, 42.5), (18.0, 48.2), (17.0, 49.5), (15.0, 52.0), (0, 52.0)], "motor", 48)
for k in range(3):                               # solder tabs
    zc_ = MOT_C.z - 6.0 + 6.0 * k
    mot.box(Vector((-35.4, MOT_C.y + 8.0, zc_ - 1.5)), Vector((-32.0, MOT_C.y + 11.0, zc_ + 1.5)), "steel")
mot.cyl(Vector((MM_X1, MOT_C.y, MOT_C.z)), Vector((SPUR_X + 3.3, MOT_C.y, MOT_C.z)), 6.6, "steel", 25)   # 25T pinion, in the spur's plane
# 92439 motor mount (p.12 Bag 6 Step 4): aluminium, between the gearbox side and the slipper stack, carries the motor
# (inboard) and the top shaft (screw slots for the mesh)
mprof = hull([((MOT_C.z, MOT_C.y), 17.0), ((SPUR_C.z, SPUR_C.y), 9.0), ((-74.0, TOP + 2.0), 2.0), ((-36.0, TOP + 2.0), 2.0)])
mholes = [circle((MOT_C.z, MOT_C.y), 4.0, 20), circle((SPUR_C.z, SPUR_C.y), 2.6, 16)]
mholes += [stadium((MOT_C.z + dz, MOT_C.y - 3.0), (MOT_C.z + dz, MOT_C.y + 3.0), 1.6) for dz in (-12.5, 12.5)]
emit(mot, chassis_root, col_car)
mmt = Part("Motor Mount")                       # its own part: REAR3Q p.19 shows it fitted with the motor exploded
mmt.plate(mprof, mholes, Vector((0, 0, 0)), Z1, Y1, X1, 19.6, MM_X1, "alu", bev=0.25)
emit(mmt, chassis_root, col_car)

# anti-roll bars (p.5: wire, two bushings, a moulded link per side popped on a ball on the arm). Both ends the same
# layout: the cross section runs across the car BEHIND the links, the levers come forward and outward to the links.
#   front: [FV] link eye 36.4 mm in from the outer pin (|x| 36.4), 3.0 mm above it, link down to the arm top (-2.5);
#          the wire leaves the eye inboard and dives under the ballstud mount. [SV] p.15: eye 6.7 mm ahead of the axle
#          along the kick, lever at 45 deg back-inboard, visible to |x| 16 (-13 along) -> cross at |x| 14, -15 along.
#   rear:  [RV] eye 48.5 mm in from the outer pin (|x| 47.3), 3.6 mm above it, wire level inboard to |x| ~24;
#          [TV] cross at z -154.8 (30 mm behind the axle, behind arm mount D), |x| <= 23; lever diagonal to the link.
ARB_WIRE = {"front": 1.1, "rear": 1.4}            # mm, the measured setup's antiRollBarFront / Rear
def fv_pt(x, along, h):                           # [FV]/[SV] sub-assembly coordinates -> chassis frame
    q = fO + FV_UP * h
    return Vector((x, 0, 0)) + Vector((0, q.y, q.z)) + FV_VIEW * (along - (q - P("frontWheelCenter")).dot(FV_VIEW))
_rLO = P("rearLowerOuter")
ARB = {"front": dict(eye=fv_pt(36.4, 6.7, 3.0), base=fv_pt(36.4, 6.7, -2.5), bend=fv_pt(14.0, -15.0, 0.3), eye_ax=FV_VIEW),
       "rear": dict(eye=Vector((47.3 - RV_DX, _rLO.y + 3.6, -123.8)), base=Vector((47.3 - RV_DX, _rLO.y - 1.5, -123.8)),
                    bend=Vector((23.0, _rLO.y + 3.3, -154.8)), eye_ax=Z1)}
for end, g_ in ARB.items():
    arb = Part(("Front" if end == "front" else "Rear") + " Sway Bar")
    rw = ARB_WIRE[end] / 2
    for s, _ in SIDES:
        e, b, k = M(g_["eye"], s), M(g_["base"], s), M(g_["bend"], s)
        arb.cyl(k, e, rw, "steel", 10)                                          # lever
        arb.cyl(e - g_["eye_ax"] * 2.0, e + g_["eye_ax"] * 2.0, rw, "steel", 10)  # end through the link eye
        arb.tube(e - g_["eye_ax"] * 1.25, e + g_["eye_ax"] * 1.25, 1.0, 3.25, "plastic", 20)   # link eye
        arb.bar(e, b, g_["eye_ax"], 2.5, 3.0, "plastic")                       # link body down to the arm
        arb.cyl(b - Y1 * 0.5, b + Y1 * 2.0, 2.4, "plastic", 16)                # link cup on the arm's ball
        bush = k + (M(g_["bend"], -s) - k).normalized() * 4.0                  # bushing just inside the bend
        arb.tube(bush - X1 * 1.5, bush + X1 * 1.5, rw, 3.0, "plastic", 16)
    arb.cyl(M(g_["bend"], 1), M(g_["bend"], -1), rw, "steel", 10)               # cross section (the torsion length)
    emit(arb, chassis_root, col_car)
    lev = g_["eye"] - g_["bend"]
    report[f"{end} anti-roll bar: twist length / lever (square to the bar, total) / link from inner pin as fraction of wheel (mm)"] = [
        round(2 * g_["bend"].x, 1), round(math.hypot(lev.y, lev.z), 1), round(lev.length, 1),
        round((g_["eye"].x - P(end + "LowerInner").x) / (P(end + "WheelCenter").x - P(end + "LowerInner").x), 3)]

# rear tower (p.13, p.24 rear view): a VERTICAL T-shaped carbon plate bolted to the front face of a post that rises
# from the diff box; wings out to 4 shock holes per side. [TV] p.19 shows it edge-on as a straight bar across the car
# at z -110..-116. The rear camber links' inner balls stand on bosses on the diff box (p.13 Bag 9).
rST = P("rearShockTop")
rUI = P("rearUpperInner")
STUD_SH = 9.0                                 # shock eyelet centre in front of the tower face (FT shock bushing, p.13)
RT_F = rST.z - STUD_SH                        # tower front face z
RT_T = 4.0
RT_BOT = 62.0                                 # tower foot, sitting on the diff box
RT_POST_TOP = 77.5                            # [RV] the tower window (y 77.8..87.5) shows white: the post stops under it
WMP_T = 2.5                                   # wing-mount upper plate on the tower's back face
mnt = Part("Rear Tower Mount")
mnt.plate(fillet([(RT_F - RT_T - 8.0, 46.0), (RT_F - RT_T, 46.0), (RT_F - RT_T, RT_POST_TOP), (RT_F - RT_T - 8.0, RT_POST_TOP)], [0, 0, 2.5, 2.5]), [],
          Vector((0, 0, 0)), Z1, Y1, X1, -11.0, 11.0, "plastic")
# 53rd pass: the camber-link plate of p.12 Bag 6 (obj 00481: a flat plate, 3 holes at each end, the ball studs on two
# spacers each); its ends traced on [RC] p.15 (exact top view): a lobe round the ball, two holes beside it. Inboard of
# |x| 13.6 it runs under the gearbox (hidden there): joined across the centre
CL_T, CL_TOP = 3.5, rUI.y - 3.4 - 2 * 1.75          # plate under two 1.75 mm spacers
CL_END = [(13.6, -132.9), (19.8, -132.6), (22.3, -135.8), (21.8, -138.6), (18.2, -143.4), (13.6, -141.6)]
cl_half = [(x, -(rUI.z + z + 136.25)) for x, z in CL_END]     # (x, -z): the plate's V is -Z
cl_out = [(-x, z) for x, z in reversed(cl_half)] + cl_half
cl_holes = [circle((s * x, -(rUI.z + z + 136.25)), 1.2, 12) for s in (1, -1) for x, z in ((15.3, -137.7), (21.0, -137.4))]
mnt.plate(fillet(cl_out, [1.5, 1.5, 2.0, 2.0, 1.5, 0.0, 0.0, 1.5, 2.0, 2.0, 1.5, 1.5]), cl_holes, Vector((0, 0, 0)), X1, -Z1, Y1,
          CL_TOP - CL_T, CL_TOP, "carbon", bev=0.4)
for s, _ in SIDES:
    u = M(rUI, s)
    for k in range(2):                                                                         # the two spacers
        mnt.tube(Vector((u.x, CL_TOP + 1.75 * k, u.z)), Vector((u.x, CL_TOP + 1.75 * (k + 1) - 0.1, u.z)), 1.6, 2.9, "plastic", 20)
    mnt.ballstud(u, -Y1, 6.0)
emit(mnt, chassis_root, col_car)

rt = Part("Rear Shock Tower")
XS, YS = rST.x, rST.y
# outline traced on [RV] in mm from shock hole 2 (counted from the inner end; |x| outward, up): a blade carrying the
# 4-hole slot out to |x| 43.7, a top edge falling inward to the hole's height, the body narrowing to |x| 16 above
# the gearbox, a centre window
RT = [(0, 0.0), (12.0, 0.3), (20.4, 2.8), (30.0, 5.5), (36.4, 7.8), (39.7, 8.2), (42.7, 6.6), (43.7, 3.4), (42.9, 0.4),
      (40.5, -2.2), (37.7, -3.4), (30.9, -8.9), (29.8, -9.4), (22.4, -13.4), (18.4, -17.3), (17.3, -20.2), (16.7, -24.7)]
RT_TIP_DX = 1.2                                   # 50th pass: tower measured 85 mm tip to tip (user) -> tip |x| 42.5 (was 41.3); holes stay
# 52nd pass, the exploded tower of p.19 Bag 10 flattened onto the plate (Match\partfit.py + rectify.py): below the
# body, two legs |x| 2.9..13.3 ending round on their lower screw, a notch between them up to y 73.4
RT_LEG = [(13.3, 65.5), (10.4, 58.4), (7.8, 57.4), (5.4, 58.2), (3.6, 60.5), (3.0, 63.0), (2.9, 72.2), (1.5, 73.4), (0, 73.4)]
RT_LEG_HOLES = [(7.8, 61.7), (7.8, 74.3)]             # through both legs and the wing mount's lower plate
rt_half = [(XS - 32.9 + x + RT_TIP_DX * max(0.0, (x - 30.0) / 13.7) if u > -5.0 and x > 12.0 else (x - RV_DX if x > 12.0 else x), YS + u) for x, u in RT] + RT_LEG
RT_STEP = Vector((2.4, 1.25))
rt_holes = [circle((s * (XS + k * RT_STEP.x), YS + k * RT_STEP.y), 1.6, 16) for s in (1, -1) for k in (-1, 0, 1, 2)]
rt_holes += [circle((s * x, y), 1.6, 16) for s in (1, -1) for x, y in RT_LEG_HOLES]
rt_holes += [circle((s * 10.3, YS - 7.7), 1.6, 16) for s in (1, -1)]                                   # beside the window
rt_holes.append(fillet([(-5.2, YS - 4.9), (5.2, YS - 4.9), (5.2, YS - 14.1), (-5.2, YS - 14.1)], 3.2))      # centre window
rt.plate(fillet(mirror_x(rt_half), 0.8), rt_holes, Vector((0, 0, 0)), X1, Y1, Z1, RT_F - RT_T, RT_F, "carbon", bev=0.3)
report["rear tower rake from vertical (deg)"] = 0.0
emit(rt, chassis_root, col_car)
rth = Part("Rear Tower Hardware")
for s, _ in SIDES:
    t = M(rST, s)
    face = Vector((t.x, t.y, RT_F))
    # 37th pass [RC] p.15 (4x crop): the screw ends 6.1 mm ahead of the eyelet centre, a hex nut 6.8 across runs
    # from the tower face 5.3 mm forward (no bushing cone: p.15 is before the shocks)
    rth.cyl(face - Z1 * (RT_T + WMP_T + 3.5), t + Z1 * 6.1, 1.5, "steel", 12)
    rth.cyl(face - Z1 * (RT_T + WMP_T + 3.0), face - Z1 * (RT_T + WMP_T), 3.2, "steel", 6)    # nut behind the wing-mount plate
    rth.cyl(face, face + Z1 * 5.3, 3.4, "steel", 6)
    for x, y in RT_LEG_HOLES:                                                               # tower screws into the post
        rth.lathe(Vector((s * x, y, RT_F)), Z1, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 16)
emit(rth, chassis_root, col_car)

# wing mount (p.19 Bag 10, p.24 [RV]): a moulded plastic piece on the back of the rear tower. [RV] p.24 renders the
# carbon tower dark and the plastic light: the light UPPER PLATE covers the tower's back from the blade tips down to an
# edge from |x| 31.3 / y 85.9 (on the tower's lower edge) rising inward to |x| 19 / y 92, then level to the centre; the
# carbon shows only as a wedge under it. The shock studs pass through it (nuts behind it; REAR3Q p.19 shows its rim
# round the tower's ends). A LOWER PLATE x +-15.5, top y 76.7, 2 screws a side (|x| 12.1, y 63.3 / 73.3), open
# centre |x| < 7.4 / y 52.5..71.8, sits on the back of the tower post; curved stems join the two (from under the stalk root down-inboard to |x| 8.5 on the lower
# plate's top), with a screw boss r 3 at |x| 15.3 / y 83.5. Stalks sweep back to the pads: [TV] p.19 pads x +-5..17,
# 19 mm long, ending 42 mm behind the axle, button holes x +-11 / 31 mm behind it (REAR3Q p.19 agrees; [RV] draws the
# buttons 3.75 mm further out -- 3.16 of it was [RV]'s camera centre, fixed in the 38th pass).
_wz0 = RT_F - RT_T - 8.0                     # back face of the tower post
_wzp = RT_F - RT_T - WMP_T                   # back face of the upper plate
_ax = P("rearWheelCenter").z
WM_PAD_Y, WM_HOLE_Z, WMP_Y = 92.0, _ax - 31.0, 92.0
wm = Part("Wing Mount")
_cut = lambda x: WMP_Y - 0.5 * (x - 19.0 + RV_DX)
(_x0, _y0), (_x1, _y1) = rt_half[10], rt_half[11]      # tower lower edge (37.7, -3.4) -> (30.9, -8.9)
_t = (_y0 - _cut(_x0)) / ((_y0 - _y1) + 0.5 * (_x0 - _x1))
wmp_half = list(rt_half[:11]) + [(_x0 + (_x1 - _x0) * _t, _y0 + (_y1 - _y0) * _t), (19.0 - RV_DX, WMP_Y), (0.0, WMP_Y)]
# 52nd pass, p.19 Bag 10 exploded: one slot over the tower's 4 shock holes (the stud goes in any of them)
wm_slots = [stadium((s * (XS - RT_STEP.x), YS - RT_STEP.y), (s * (XS + 2 * RT_STEP.x), YS + 2 * RT_STEP.y), 1.8) for s in (1, -1)]
wm.plate(fillet(mirror_x(wmp_half), 0.8), wm_slots, Vector((0, 0, 0)), X1, Y1, Z1, _wzp, RT_F - RT_T, "plastic", bev=0.3)
# 30th pass [RV] p.24 grid zoom: the lower plate is a U open at the top (inner edges |x| 7 run up to the top edge), its
# inner corners below y 60 pocketed down to a thin floor (pocket edge (11, 60) -> (13.3, 57.5) -> (14.2, 52.5))
_wmu = [(-15.5, 50.0), (15.5, 50.0), (15.5, 76.7), (7.0, 76.7), (7.0, 60.0), (11.0, 60.0), (13.3, 57.5), (14.2, 52.5),
        (-14.2, 52.5), (-13.3, 57.5), (-11.0, 60.0), (-7.0, 60.0), (-7.0, 76.7), (-15.5, 76.7)]
_wmu = [(rvs(x), y) for x, y in _wmu]
wm.plate(fillet(_wmu, [2.5, 2.5, 2.5, 1.5, 0.8, 1.5, 1.0, 1.0, 1.0, 1.0, 1.5, 0.8, 1.5, 2.5]),
         [circle((s * (12.1 - RV_DX), y), 1.6, 12) for s in (1, -1) for y in (63.3, 73.3)],
         Vector((0, 0, _wz0 - 3.5)), X1, Y1, Z1, 0.0, 3.5, "plastic", bev=0.4)
for s in (1, -1):
    wm.plate([(s * (6.9 - RV_DX), 52.0), (s * (14.6 - RV_DX), 52.0), (s * (14.6 - RV_DX), 60.6), (s * (6.9 - RV_DX), 60.6)][::s], [],
             Vector((0, 0, _wz0 - 3.5)), X1, Y1, Z1, 2.4, 3.5, "plastic", bev=0.2)
for s in (1, -1):
    zc = (_wz0 - 3.0 + _wzp) / 2                       # stems span the lower plate's depth up to the upper plate
    p0, p1, p2 = Vector((s * (13.5 - RV_DX), 91.0, zc)), Vector((s * (12.0 - RV_DX), 85.0, zc)), Vector((s * (8.5 - RV_DX), 76.0, zc))
    wm.bar(p0, p1, Z1, 3.5, _wzp - _wz0 + 3.0, "plastic")
    wm.bar(p1, p2, Z1, 3.5, _wzp - _wz0 + 3.0, "plastic")
    wm.cyl(Vector((s * (15.3 - RV_DX), 83.5, _wzp - 2.0)), Vector((s * (15.3 - RV_DX), 83.5, _wzp)), 3.0, "plastic", 20)
    root = Vector((s * 12.0, 90.0, _wzp - 1.5))
    knee = Vector((s * 11.0, 91.0, _ax - 18.0))
    wm.bar(root, knee, X1, 6.0, 5.0, "plastic")
    wm.bar(knee, Vector((s * 11.0, WM_PAD_Y + 1.5, _ax - 25.0)), X1, 6.0, 4.0, "plastic")
    wm.plate(stadium((s * 11.0, _ax - 23.5), (s * 11.0, _ax - 36.0), 6.0), [circle((s * 11.0, WM_HOLE_Z), 1.6, 12)],
             Vector((0, 0, 0)), X1, Z1, Y1, WM_PAD_Y, WM_PAD_Y + 3.0, "plastic", bev=0.4)
    wm.lathe(Vector((s * 11.0, WM_PAD_Y + 3.0, WM_HOLE_Z)), Y1, [(1.6, 0), (4.5, 0), (4.5, 1.5), (3.2, 3.5), (1.6, 3.5)], "plastic", 24, loop=True)
emit(wm, chassis_root, col_car)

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
# rear (eighth pass, user + 4x [RV] zoom): the kink is 26 mm in from the outer pin (was 35), the inboard run ramps up to
# the inner pin; silhouette 8.8 mm tall mid-span (top -1.3, bottom -10.2 from the outer pin)
# fifteenth pass, scorer column scans of [RV] p.24 (outer pin y 34.9): mid-span the arm is 9.8 mm deep with its
# centre 1.5 mm under the old model's, and its underside stays flat at y 22.3..22.9 all the way in (the old bend
# ramped it up 3 mm toward the inner pin)
RIN_R, HUB_IN = 8.5, 0.0                      # inner tube rear inset from the D mount, hub faces in (32nd pass tried HUB_IN 1.75: the hub strut then hides inside the housing in [RV])
REAR_ARM_BEND = lambda ov: [(0.0, -1.5), (ov - 20.0, -5.5), (ov - 5.0, 0.0)]   # kink ov-26 -> ov-20 (30th pass [RV]: drops faster inside the hub)

def rear_planform(ov, uc):
    """Photo outline + windows -> arm (u, v) mm: v from the inner pin toward the outer pin, u along the pin (backward,
    the photo's +x), the clevis centred on uc. Returns (outline, holes, mm-per-px)."""
    th = math.atan(RA_SLOPE); c_, s_ = math.cos(th), math.sin(th)
    rot = lambda p: (p[0] * c_ + p[1] * s_, -p[0] * s_ + p[1] * c_)
    yi, yo = rot(RA_IN)[1], rot(RA_OUT)[1]
    k = ov / (yi - yo)
    xc = rot((RA_CX, (RA_IN[1] + RA_OUT[1]) / 2))[0]
    tf = lambda p: (uc + (rot(p)[0] - xc) * k, (yi - rot(p)[1]) * k)
    return [tf(p) for p in _ra["outline"]], [[tf(p) for p in h] for h in _ra["holes"]], k

RA_T = 3.0                                    # half thickness the plate is built with, then re-shaped by RA_DEPTH
# 37th pass (user: "bend + studs"): the arm's depth along its length, read on [RV] p.24 (rear view, k 8.8 confirmed by
# its kit dims and the model's edges; 2026-12-08 grid zoom + column scans): top / bottom of the silhouette in mm
# relative to the line through the two pin axes, at v = mm out from the inner pin axis (pin-to-pin 78.7). The arm sits
# up to ~10 mm under the pin line in the middle (a skid under the web) and rises into the outer clevis.
RA_DEPTH = [(0.0, 3.8, -3.8), (9.0, 3.6, -7.8), (23.0, 2.5, -8.8), (38.0, 1.0, -9.5), (48.0, -0.1, -9.7), (55.0, -0.4, -9.7),
            (58.0, 0.1, -9.2), (63.0, 1.2, -7.8), (67.0, 2.1, -6.8), (69.0, 2.6, -6.2), (78.7, 3.5, -3.5)]
def ra_depth(v, ov):
    v = v * 78.7 / ov
    for (v0, t0, b0), (v1, t1, b1) in zip(RA_DEPTH, RA_DEPTH[1:]):
        if v <= v1 or (v1, t1, b1) == RA_DEPTH[-1]:
            f = min(1.0, max(0.0, (v - v0) / (v1 - v0)))
            return t0 + (t1 - t0) * f, b0 + (b1 - b0) * f
RA_TUBE_R, RA_BOSS_R = 24.0, 22.5            # photo px: inner tube radius (48 px across), outer ear bosses (y 30..75)

def rear_shock_mount(part, SB, U, V, N, inner0, ov):
    """37th pass: the shock's lower mount as [RC] p.15 draws it before the shock goes on (2026-12-08, 4x crop): along the
    pin axis, forward of the eyelet centre SB (mm): screw shank r 1.5 to +8.3, a barrel bushing r 3.0 from -4.7 to
    +3.3, a washer r 3.6, a hex nut 6.8 across from -6.4 to -10.0, on a round dropper boss 15 mm across (-10.0 ..
    -12.9) standing on the arm. U points backward along the pin."""
    F = -U                                                   # forward
    part.cyl(SB - F * 10.0, SB + F * 8.3, 1.5, "steel", 12)
    part.lathe(SB - F * 4.7, F, [(0, 0), (2.4, 0), (3.0, 1.6), (3.0, 6.4), (2.4, 8.0), (0, 8.0)], "alu", 20)
    part.cyl(SB - F * 5.2, SB - F * 4.7, 3.6, "steel", 20)
    part.cyl(SB - F * 10.0, SB - F * 6.4, 3.4, "steel", 6)
    d = SB - inner0
    top, bot = ra_depth(d.dot(V), ov)
    boss_lo = min(d.dot(N) - 3.0, bot)                       # from under the eyelet up into the web
    c0 = inner0 + U * d.dot(U) + V * d.dot(V)
    part.plate(circle((0.0, d.dot(N)), 6.0, 40), [circle((0.0, d.dot(N)), 1.6, 16)], c0, V, N, U, 10.0, 12.9, "plastic", bev=0.5)

def clean_poly(poly, tol=0.35, it=2):
    """38th pass: the photo trace is a pixel-noisy polyline -- simplify it (Douglas-Peucker, tol mm), then round it with
    Chaikin corner cutting so the arm's edges read as moulded, not as a wobble."""
    def dp(pts):
        if len(pts) < 3:
            return pts
        (ax_, ay), (bx, by) = pts[0], pts[-1]
        L = math.hypot(bx - ax_, by - ay) or 1e-9
        ds = [abs((bx - ax_) * (ay - y) - (ax_ - x) * (by - ay)) / L for x, y in pts[1:-1]]
        i = max(range(len(ds)), key=ds.__getitem__)
        if ds[i] <= tol:
            return [pts[0], pts[-1]]
        return dp(pts[:i + 2])[:-1] + dp(pts[i + 1:])
    n = len(poly)
    far = max(range(n), key=lambda i: math.hypot(poly[i][0] - poly[0][0], poly[i][1] - poly[0][1]))
    q = dp(poly[:far + 1])[:-1] + dp(poly[far:] + [poly[0]])[:-1]
    for _ in range(it):
        q = [pt for a_, b_ in zip(q, q[1:] + q[:1]) for pt in ((0.75 * a_[0] + 0.25 * b_[0], 0.75 * a_[1] + 0.25 * b_[1]),
                                                             (0.25 * a_[0] + 0.75 * b_[0], 0.25 * a_[1] + 0.75 * b_[1]))]
    return q

def rear_arm_photo(name, inner0, inner1, outer0, outer1, ax, shock=None):
    """35th pass (user): the rear arm modelled from the top-view photo ONLY -- flat web = the traced outline with its
    four windows, between the inner pin axis and the outer pin axis; a round tube on the inner pin and a round boss
    on each outer ear, sized from the photo. No bend, no chamfers, no shock hardware (the dropper is its own part)."""
    part = Part(name)
    U = ax.normalized()
    V = outer0 - inner0; V = (V - U * V.dot(U)).normalized()
    N = U.cross(V)
    if N.y < 0:
        N = -N
    ov = (outer0 - inner0).dot(V)
    ou0, ou1 = (outer0 - inner0).dot(U), (outer1 - inner0).dot(U)
    outline, holes, k = rear_planform(ov, (ou0 + ou1) / 2)
    outline, holes = clean_poly(outline), [clean_poly(h_, 0.6, 3) for h_ in holes]
    th = math.atan(RA_SLOPE); c_, s_ = math.cos(th), math.sin(th)
    rot = lambda q: (q[0] * c_ + q[1] * s_, -q[0] * s_ + q[1] * c_)
    xc = rot((RA_CX, (RA_IN[1] + RA_OUT[1]) / 2))[0]
    u_of = lambda x, y: (ou0 + ou1) / 2 + (rot((x, y))[0] - xc) * k
    # 39th pass (user: still "awful" -- a deformed block reads lumpy): modelled the classic way for a moulded part,
    # as the INTERSECTION of two views. The top-view planform (photo outline + its four windows) is extruded tall;
    # the [RV] p.24 side silhouette (RA_DEPTH top / bottom along v) is cut into it by two exact-boolean prisms
    # running across the arm. Every face is then planar or follows one smooth curve; emit's bevel rounds the edges.
    web_o = clip_v(outline, 0.0, ov)
    part.plate(web_o, [clip_v(h_, 0.0, ov) for h_ in holes], inner0, U, V, N, -14.0, 8.0, "plastic", bev=0.0)
    vs = [ov * i / 96 for i in range(97)]
    sm = lambda f, v: sum(f(min(ov, max(0.0, v + d)), ov) for d in (-1.5, -0.75, 0.0, 0.75, 1.5)) / 5   # soften the table's corners
    top = [(v, sm(lambda v_, o: ra_depth(v_, o)[0], v)) for v in vs]
    bot = [(v, sm(lambda v_, o: ra_depth(v_, o)[1], v)) for v in vs]
    u_lo, u_hi = min(q[0] for q in web_o) - 5.0, max(q[0] for q in web_o) + 5.0
    upper = [(-6.0, 30.0), (-6.0, top[0][1])] + top + [(ov + 6.0, top[-1][1]), (ov + 6.0, 30.0)]
    lower = [(-6.0, -30.0), (ov + 6.0, -30.0), (ov + 6.0, bot[-1][1])] + bot[::-1] + [(-6.0, bot[0][1])]
    hand = U.cross(V).dot(N) > 0
    for poly in (upper, lower):
        part.cut().prism(poly if hand else list(reversed(poly)), inner0, V, N, U, u_lo, u_hi, "plastic")
    tu0, tu1 = u_of(RA_TUBE_PX[0], RA_TUBE_PX[2]), u_of(RA_TUBE_PX[1], RA_TUBE_PX[2])
    part.tube(inner0 + U * tu0, inner0 + U * tu1, 1.6, RA_TUBE_R * k, "plastic", 32)
    for x0_, x1_ in ((RA_CX - RA_CLEVIS_PX / 2, RA_CX - RA_CLEVIS_PX / 2 + RA_EAR_PX), (RA_CX + RA_CLEVIS_PX / 2 - RA_EAR_PX, RA_CX + RA_CLEVIS_PX / 2)):
        ua, ub = u_of(x0_, RA_OUT[1]), u_of(x1_, RA_OUT[1])
        part.tube(inner0 + U * ua + V * ov, inner0 + U * ub + V * ov, 1.6, RA_BOSS_R * k, "plastic", 32)
    if shock is not None:
        rear_shock_mount(part, shock, U, V, N, inner0, ov)
    DEBUG[name] = {"photo arm: tube u, ears u, ov, mm/px": [round(tu0, 2), round(tu1, 2), round(ou0, 2), round(ou1, 2), round(ov, 2), round(k, 4)],
                   "frame inner0 U V N": [[round(c, 4) for c in inner0], [round(c, 6) for c in U], [round(c, 6) for c in V], [round(c, 6) for c in N]]}
    return part


REAR_ARM_CAD = os.path.join(os.path.dirname(B5_FBX), "B71_rear_arm.npz")   # 56th pass: cad_rear_arm.py (OpenCASCADE)


def rear_arm_cad(name, inner0, inner1, outer0, outer1, ax, shock=None):
    """56th pass (user: "try a new way"): the arm as a feature-based B-rep solid from cad_rear_arm.py -- a sketch of
    lines and filleted corners extruded, intersected with the [RV] profile, bosses fused, edges rounded by the CAD
    kernel -- placed in the pin frame: u along the pin with the clevis centred between the outer pin's ends."""
    import numpy as np
    d = np.load(REAR_ARM_CAD)
    part = Part(name)
    U = ax.normalized()
    V = outer0 - inner0; V = (V - U * V.dot(U)).normalized()
    N = U.cross(V)
    if N.y < 0:
        N = -N
    ov = (outer0 - inner0).dot(V)
    uc = ((outer0 - inner0).dot(U) + (outer1 - inner0).dot(U)) / 2
    sv = ov / float(d["ov"])
    verts = [inner0 + U * (uc + float(u) - float(d["u_clevis"])) + V * (float(v) * sv) + N * float(n) for u, v, n in d["v"]]
    faces = [tuple(int(i) for i in f) for f in d["f"]]
    if U.cross(V).dot(N) < 0:
        faces = [f[::-1] for f in faces]
    part.mesh(verts, faces, "plastic")
    if shock is not None:
        rear_shock_mount(part, shock, U, V, N, inner0, ov)
    DEBUG[name] = {"CAD arm: clevis u, ov, v scale": [round(uc, 2), round(ov, 2), round(sv, 4)]}
    return part


def clip_v(poly, lo, hi):
    """Sutherland-Hodgman clip of a (u, v) polygon to lo <= v <= hi."""
    for sgn, lim in ((1, lo), (-1, hi)):
        out = []
        for i, p in enumerate(poly):
            q = poly[i - 1]
            pin, qin = sgn * (p[1] - lim) >= 0, sgn * (q[1] - lim) >= 0
            if pin != qin:
                f = (lim - q[1]) / (p[1] - q[1]); out.append((q[0] + (p[0] - q[0]) * f, lim))
            if pin:
                out.append(p)
        poly = out
    return poly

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
    TK_O = 0.52                                     # rear arm thickness scale next to the clevis (30th pass [RV])
    T, RIB = (3.0 if front else 4.6), 2.8           # half thickness: [FV] / [RV] arm sections (rear was 2.7, then 4.0)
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
    ph_holes = []
    if not front:   # 34th pass: planform from the part photo (see rear_planform), clipped from the tube axis to 2 mm
        #             past the outer pin -- the tube and the round outer ears are their own solids below
        ph_web, ph_holes, k_ph = rear_planform(ov, (ou0 + ou1) / 2)
        web = clip_v(ph_web, 0.0, ov + 2.0)     # through the ear zone like the old web: [RV] reads the ears' thinned depth
        ph_holes = [clip_v(h_, 0.0, ov + 2.0) for h_ in ph_holes]
        ET_O = RA_EAR_PX * k_ph                     # photo: 6.8 mm ears along the pin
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
        holes += [h_ for h_ in ph_holes if len(h_) >= 3]   # the photo's four windows
    part.plate(web, holes, inner0, U, V, N, -T, T, "plastic", bev=0.6)
    # the arm is not flat: seen from the front/rear (p.18 Bag 9 Steps 7-8, p.24) it drops from the outer pin to a
    # kink, then runs below the pin-to-pin line to the inner pin. Slice the frame across and bend it by h(v).
    bk_ = bend(ov)
    def tk(v_):                                     # thickness scale along the arm (rear: thin just inside the clevis)
        d_ = ov - v_
        if front or d_ >= 22.0:
            return 1.0
        f_ = 0.0 if d_ <= 14.0 else (d_ - 14.0) / 8.0
        return TK_O + (1.0 - TK_O) * f_ * f_ * (3 - 2 * f_)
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
    if not front:
        # 30th pass [RV] p.24: the rear face ends ~2.8 mm above the arm's lowest line (an edge at y 26 over x -75..-27,
        # the underside seen as a sloped band below it) -- chamfer the rear lower edge over the side bar
        CH_H, CH_W, cv0, cv1 = 2.8, 4.0, 8.0, ov - NOTCH_O - 4.0
        for vert in part.bm.verts:
            q_ = vert.co - inner0
            u_, v_, n_ = q_.dot(U), q_.dot(V), q_.dot(N)
            if n_ > -T + 0.8 or not (cv0 - 3.0 < v_ < cv1 + 3.0):      # the bottom face and its 0.6 bevel row
                continue
            lo_, hi_ = span_at(min(max(v_, 0.5), ov - 0.5))
            d_ = (hi_ - u_) if U.z < 0 else (u_ - lo_)      # the rear edge (U runs backward on the rear arms)
            if d_ >= CH_W:
                continue
            e_ = min(1.0, (v_ - cv0 + 3.0) / 3.0, (cv1 + 3.0 - v_) / 3.0)
            vert.co += N * (CH_H * (1.0 - d_ / CH_W) * e_)
        # [RV] p.24 grid zoom: 6..14 mm in from the outer pin the arm is 4.7 mm deep (round ear r ~5 on the pin), back to
        # full depth by 22 mm -- scale the web's thickness, the outer ears follow (their hull ends at tk(ov - 17))
        for vert in part.bm.verts:
            q_ = vert.co - inner0
            vert.co -= N * (q_.dot(N) * (1.0 - tk(q_.dot(V))))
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
        part.plate(hull([((ov, 0.0), 4.2 if front else 5.0), ((ov - NOTCH_O - 4.0, h(ov - NOTCH_O - 4.0)), T * tk(ov - NOTCH_O - 4.0))]), [circle((ov, 0.0), 1.6, 16)],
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
        drop = fillet([(sv_ - 5.5, sn - 4.2), (sv_ + 5.5, sn - 4.2), (sv_ + 5.5, hv + T * tk(sv_) - 0.4), (sv_ - 5.5, hv + T * tk(sv_) - 0.4)], 1.6)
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
                   "outer u v": [round(ou0, 1), round(ou1, 1), round(ov, 1)],
                   "frame inner0 U V": [[round(c_, 4) for c_ in inner0], [round(c_, 6) for c_ in U], [round(c_, 6) for c_ in V]]}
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

    if ARMS_FROM_B5:
        fpart, U_, V_, N_, ov_ = b5_arm(pre + " Lower Arm", "front", side, i0, i1, q0, q1, a)
        fpart.cyl(SB - U_ * 8.2, SB + U_ * 8.2, 1.5, "steel", 12)                 # shock screw through the B5 lugs
        emit(fpart, None, col_car)
    else:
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
    sp_top = Vector((spine_x, 0, 0)) + Vector((0, UO.y, UO.z)) - SUB_UP * 7.6 - SUB_FWD * 6.0   # ends inside the link mount
    cb.bar(sp_bot, sp_top, Xs, 9.0, 4.5, "plastic")
    def sub(x, along, h):      # sub-assembly coordinates (|x|, mm along the kick from the axle, mm up from the outer pin)
        return M(fv_pt(x, along, h), s)
    # thirteenth pass, [FV] p.24: the top ear is 5 mm thick (21.6..26.6 over the outer pin, screw head on it), and
    # from it an arm sweeps down inboard behind the camber ballstud onto the link mount (top edge 26.4 -> 23.0 from
    # |x| 100 to 92, bottom edge 21.6 -> 18.0 from 100 to 93.4, reaching |x| ~86); [SV] p.15: a band -2.4..+8.8 mm
    # along the kick from the axle
    ear(KT, [(KT, 4.6)], [(KT, 1.6)], -2.4, 2.6)
    arm_fv = fillet([(102.0, 26.6), (99.0, 26.3), (92.0, 23.0), (87.5, 20.4), (85.5, 18.4), (85.5, 17.2), (94.0, 17.2),
                     (100.2, 21.6), (102.0, 21.6)], [0, 2.0, 3.0, 3.0, 1.5, 0.8, 1.0, 1.5, 0])
    cb.plate([(s * x_, h_) for x_, h_ in arm_fv], [], sub(0.0, 0.0, 0.0), X1, SUB_UP, SUB_FWD, -2.2, 8.6, "plastic")
    # caster block link mount 92467 (p.9 Bag 3 Step 2): block on the caster block carrying the camber ballstud on
    # washers, two M3x8 screws -- [FV] |x| 76.7..94.7, 7.2..14.2 mm under the ball; [SV] reaches 14..16 mm behind it.
    # Thirteenth pass, [FV] 8x zoom: the washers (1 + 2 mm, r 2.7) end 7.7 mm under the ball, and so does the mount's top (was 7.2)
    LM_TOP = 7.7
    UOo = Vector((0, UO.y, UO.z))
    # 24th pass, [FV] p.24 8x grid: the mount is a THIN dark plate (7.7..10.9 under the ball, |x| 79.3..96.3) on a
    # caster-block shelf (10.9..14.9 under, a screw-boss lobe down to 17.9 at |x| 79.5..84.5); screw dome at |x| 82.3
    LM_BOT = 10.9
    lm = hull([((UO.x - s * 9.0, -14.0), 2.0), ((UO.x + s * 1.9, -14.0), 2.0), ((UO.x + s * 1.9, 1.0), 2.0), ((UO.x - s * 9.0, 1.0), 2.0)])
    lm_scr = [(UO.x - s * 8.5, -7.5), (UO.x - s * 8.5, -12.5)]
    cb.plate(lm, [circle(p_, 1.6, 16) for p_ in lm_scr], UOo, X1, SUB_FWD, SUB_UP, -LM_BOT, -LM_TOP, "alu")
    shelf = fillet([(96.5, -LM_BOT), (79.5, -LM_BOT), (79.5, -17.9), (84.5, -17.9), (84.5, -14.9), (96.5, -14.9)], [0, 0.8, 2.2, 0.8, 0.8, 0])
    sh_pts = [(s * x_, h_) for x_, h_ in shelf]
    if s < 0:
        sh_pts = list(reversed(sh_pts))
    cb.plate(sh_pts, [], UOo - SUB_FWD * 14.0, X1, SUB_UP, SUB_FWD, -2.0, 15.0, "plastic")
    for x_, v_ in lm_scr:
        cb.lathe(UOo + X1 * x_ + SUB_FWD * v_ - SUB_UP * LM_TOP, SUB_UP, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.7), (0, 1.7)], "steel", 16)
    cb.tube(UO - SUB_UP * LM_TOP, UO - SUB_UP * HD_FLANGE, 1.6, 2.7, "alu", 20)  # ballstud washers 31382 + 31383 (1 + 2 mm)
    cb.ballstud(UO, -SUB_UP, 10.0, flange=HD_FLANGE)                    # 91049 HD, 10 mm
    cb.cyl(KB - k * 4.0, KT + k * 3.1, 1.5, "steel", 12)                 # kingpin screws
    for p, dk in ((KB - k * 3.5, -k), (KT + k * 2.6, k)):
        cb.lathe(p, dk, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.6), (0, 1.6)], "steel", 16)          # screw heads
    nm = B5_KNUCKLE_NAMES[side]
    kk = (KT + KB) / 2
    if "caster" in KNUCKLES_FROM_B5:
        strip_plastic(cb)
        rms = b5_body(cb, nm["caster"], [b5_line(nm["fpin"], a), b5_line(nm["king"], k)], [(qc, a.normalized()), (kk, k)])
        DEBUG[pre + " Caster Block"] = {"B5 91400.1 fit rms (mm)": round(rms, 2)}
    emit(cb, None, col_car)

    # steering block 92576 (p.8 Bag 3 Step 1, "3R, KPI 0"), thirteenth pass: [FV] p.24 bearing housing |x| 100.4..109.0,
    # r 6.75 (two 5x10x4 bearings), the kingpin boss r 3.0 between the caster block's ears; the arm reaches back
    # under the 71144 plate -- [SV] p.15 / [TV] p.19 screw holes at |x| 104.6, -11.7 / -19.35 mm along the kick from
    # the axle, its top face level with the axle
    sbk = Part(pre + " Steering Block")
    hc = WC - AX * 3.4
    sbk.lathe(hc, AX, [(0, -4.3), (5.95, -4.3), (6.75, -3.5), (6.75, 3.5), (5.95, 4.3), (0, 4.3)], "plastic", 40)
    for e_ in (-1, 1):
        sbk.tube(hc + AX * (4.2 * e_), hc + AX * (4.4 * e_), 2.6, 5.0, "steel", 32)    # 5x10x4 bearing faces (91560 x2)
    sbk.cyl(KB + k * 0.5, KT - k * 2.4, 3.0, "plastic", 24)                       # kingpin boss
    ax0 = sub(0.0, 0.0, FV_AXLE_UP)                                               # axle level, x 0, along 0
    H1, H2 = (s * 104.75, -11.7), (s * 104.5, -19.35)                             # the arm's two screw holes
    sbk.plate(hull([((s * 104.7, -3.0), 4.0), (H1, 4.0), (H2, 4.0)]), [], ax0, X1, SUB_FWD, SUB_UP,
              ST_ARM_TOP - 6.0, ST_ARM_TOP, "plastic")                            # the arm
    # 71144 steering block arm, +1mm, on the arm's TOP face (kit): an L -- the arm's footprint plus a leg inboard to
    # the ballstud ([SV] p.15 draws its outline at |x| 88..108.7, -14.6..-23.1 round the ball)
    tx = abs(TO.x)
    pl = fillet([(108.7, -23.1), (108.7, -7.7), (100.7, -7.7), (100.7, -14.6), (tx - 4.3, -14.6), (tx - 4.3, -23.1)],
                [4.0, 4.0, 4.0, 1.5, 4.0, 4.0])
    sbk.plate([(s * x_, a_) for x_, a_ in pl], [], ax0, X1, SUB_FWD, SUB_UP, ST_ARM_TOP, ST_ARM_TOP + ST_PLATE, "plastic")
    for h_ in (H1, H2):                                                           # 2x M3x8 BHCS 31532, from the top
        sbk.lathe(ax0 + X1 * h_[0] + SUB_FWD * h_[1] + SUB_UP * (ST_ARM_TOP + ST_PLATE), SUB_UP,
                  [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.6), (0, 1.6)], "steel", 16)
    bs0 = TO - SUB_UP * (HD_FLANGE + ST_WASHER + ST_BOSS)                         # plate top under the ball
    sbk.lathe(bs0, SUB_UP, [(1.6, 0), (3.4, 0), (3.4, ST_BOSS), (1.6, ST_BOSS)], "plastic", 24, loop=True)              # +1 mm boss
    sbk.lathe(bs0 + SUB_UP * ST_BOSS, SUB_UP, [(1.6, 0), (3.0, 0), (3.0, ST_WASHER), (1.6, ST_WASHER)], "alu", 24, loop=True)  # 31382 washer
    sbk.ballstud(TO, -SUB_UP, HD_FLANGE + 8.0, flange=HD_FLANGE)                 # 91048 HD, 8 mm: ball UP
    sbk.lathe(bs0 - SUB_UP * ST_PLATE, -SUB_UP, [(1.5, 0), (3.17, 0), (3.17, 2.9), (2.8, 4.0), (1.5, 4.0)], "steel", 6, loop=True)  # 25215 locknut
    # front axle 92462 (6.5 mm): through the bearings, a shoulder out to the hex flange ([FV]/[SV] |x| 113.3..115.3),
    # the stub to |x| ~121.5 ([TV]); inside, a spacer and the M3x6 BHCS 31531 ([FV] dome |x| 95.9..97.6)
    sbk.cyl(hc - AX * 4.4, WC + AX * 13.5, 2.5, "steel", 16)
    sbk.lathe(hc + AX * 4.4, AX, [(2.5, 0), (3.1, 0), (3.1, 3.4), (4.0, 4.2), (2.5, 4.2)], "steel", 24, loop=True)
    sbk.lathe(WC + AX * 5.2, AX, [(2.5, 0), (6.0, 0), (6.0, 2.1), (2.5, 2.1)], "steel", 6, loop=True)
    sbk.lathe(hc - AX * 4.4, -AX, [(0, 0), (3.35, 0), (3.35, 2.7), (0, 2.7)], "steel", 24)
    sbk.lathe(hc - AX * 7.1, -AX, [(0, 0), (2.8, 0), (2.8, 0.6), (2.2, 1.4), (0, 1.65)], "steel", 16)
    if "steer" in KNUCKLES_FROM_B5:
        strip_plastic(sbk)
        w5 = B5_WHEELS[pre]
        rms = b5_body(sbk, nm["steer"], [b5_line(nm["king"], k), (w5["centre"], w5["axis"])], [(kk, k), (WC, AX.normalized())])
        DEBUG[pre + " Steering Block"] = {"B5 91404.1 fit rms (mm)": round(rms, 2)}
    emit(sbk, None, col_car)

    wh = Part(pre + " Wheel")
    b5_wheel(wh, pre, WC, AX)                                                                      # B5 rim + tyre
    wh.cyl(WC + AX * 9.2, WC + AX * 12.5, 4.5, "alu", 6)                                           # nut
    wh_ob = emit(wh, None, col_car, bevel=0)
    # fifteenth pass: the hex is on the axle before the wheel goes on (the manual's sub-assembly views draw it), so
    # it is its own object, a CHILD of the wheel (SeeD's Load visual rides everything under the wheel node with it)
    wx = Part(pre + " Wheel Axle")
    wx.cyl(WC + AX * 5.2, WC + AX * 9.2, 6.93, "alu", 6)                                           # 12 mm hex, on the axle's flange
    emit(wx, wh_ob, col_car, bevel=0)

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
        # bump steer (thirteenth pass): toe-in change vs wheel-centre travel (+ = bump) -- the arm swung about its
        # inner pin, the caster block about the outer pin (camber link length kept), the steering block about the
        # kingpin (steering link length kept, rack fixed). This pass's tie-rod ball vs the twelfth pass's.
        def root(f, x=0.0, h=1e-4):                    # Newton from the design pose: the near root, not the far one
            for _ in range(40):
                d = (f(x + h) - f(x - h)) / (2 * h)
                dx = f(x) / d
                x -= dx
                if abs(dx) < 1e-10:
                    break
            return x
        def bump(TOb):
            Lc, Lt = (UO - UI).length, (TOb - TI).length
            def pose(th):
                LO1, UO1, KB1, KT1, TO1, WC1 = (rot_about(p, LI, a, th) for p in (LO, UO, KB, KT, TOb, WC))
                ph = root(lambda f: (rot_about(UO1, LO1, a, f) - UI).length - Lc)
                KB2, KT2, TO2, WC2 = (rot_about(p, LO1, a, ph) for p in (KB1, KT1, TO1, WC1))
                kd = (KT2 - KB2).normalized()
                ps = root(lambda f: (rot_about(TO2, KB2, kd, f) - TI).length - Lt)
                AX3 = Matrix.Rotation(ps, 3, kd) @ (Matrix.Rotation(th + ph, 3, a) @ AX)
                return rot_about(WC2, KB2, kd, ps).y - WC.y, math.degrees(math.atan2(AX3.z, AX3.x))
            toe0 = pose(0.0)[1]
            return {f"{tr:+.0f}": round(pose(root(lambda t_: pose(t_)[0] - tr))[1] - toe0, 3) for tr in (-10.0, -5.0, 5.0, 10.0)}
        report["front tie-rod ball over the outer pin (mm, hinge-axis up)"] = round(TO_UP, 2)
        report["front bump steer, toe-in change (deg) at wheel travel (mm): this ball / the twelfth pass's ball (under the arm), same hub"] = [bump(TO), bump(TO_PREV)]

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
    ov_ = ((LO - LI) - a.normalized() * (LO - LI).dot(a.normalized())).length
    ch_ = RA_CLEVIS_PX * ra_px_mm(ov_) / 2
    q0, q1 = LO + a * (so + RA_DU - ch_), LO + a * (so + RA_DU + ch_)   # 34th pass: arm clevis from the part photo (35.6 mm, 6.8 mm ears), 1.5 back
    i0, i1 = M(rp0, s) + a * 8.5, M(rp1, s) - a * RIN_R

    if os.path.exists(REAR_ARM_CAD):
        emit(rear_arm_cad(pre + " Lower Arm", i0, i1, q0, q1, a, SB), None, col_car)
    elif ARMS_FROM_B5:
        rpart, U_, V_, N_, ov_ = b5_arm(pre + " Lower Arm", "rear", side, i0, i1, q0, q1, a)
        rear_shock_mount(rpart, SB, U_, V_, N_, i0, ov_)
        emit(rpart, None, col_car)
    else:
        emit(rear_arm_photo(pre + " Lower Arm", i0, i1, q0, q1, a, SB), None, col_car)    # 35th pass: photo arm; 37th: [RV] depth, shock mount

    # rear hub (p.14, 0 deg / 2 deg toe): bearing housing, web down to the hinge-pin boss, link mount on top
    hub = Part(pre + " Hub Carrier")
    # [RV]: the bearing housing spans |x| 86.6..106.5 (17 mm tall) with the wheel hex outboard of it at 106.5..111.6,
    # i.e. it sits inside the deep-offset rear wheel, centred 0.8 mm inboard of the wheel plane
    hc = WC - AX * 0.8
    qc = (q0 + q1) / 2
    # sixth pass, p.14 Bag 7 (part views) + [RV]: the housing is 16.5 mm across with a bearing lip on the inboard end
    hub.lathe(hc, AX, [(0, -10.0), (8.8, -10.0), (8.8, -9.0), (8.25, -8.6), (8.25, 8.6), (7.4, 10.0), (0, 10.0)], "plastic", 44)
    hub.tube(hc + AX * 10.0, hc + AX * 10.4, 3.0, 6.0, "steel", 32)                # bearing face
    hub.tube(q0 + a * 7.0, q1 - a * 7.0, 1.6, 5.0, "plastic", 24)                 # lower ears + pin inserts ([RV]: r 4.9, was 4.6)
    # 33rd pass [RC p.15] exact top view: nut front face z -102, head end -146; 34th pass: the photo clevis is 1.8 mm
    # longer each side, so the screw ends sit 1.2 mm past it
    hub.cyl(q0 - a * 1.2, q1 + a * 1.2, 1.5, "steel", 12)                         # outer hinge pin (screw)
    hub.lathe(q1 + a * 1.2, a, [(0, 0), (3.0, 0), (3.0, 1.0), (2.3, 2.0), (0, 2.0)], "steel", 20)     # button head
    hub.cyl(q0 - a * 1.2, q0 - a * 3.6, 3.2, "steel", 6)                          # nut
    # frame: Fh along the hinge pin, Ah outward (axle, square to the pin), Uh up
    Fh = a.normalized()
    Ah = (AX - Fh * AX.dot(Fh)).normalized()
    Uh = Fh.cross(Ah)
    if Uh.y < 0:
        Uh = -Uh
    Op = LO + Fh * (qc - LO).dot(Fh)                                               # on the pin, mid-clevis
    l2 = lambda p: ((p - Op).dot(Ah), (p - Op).dot(Uh))
    # [RV] top: the ear pair sits 2..8 mm outboard of the pin, the link-mount plate stands on spacers inboard of
    # it, the camber ball 4.8 mm above the plate top, the screws 8.3 mm under the ball
    ear_u = (UO - Op).dot(Uh) - 8.95                 # sixteenth pass [RV] grid zoom: ear cylinders y 53..59.7 (0.65 lower)
    ear_a = (5.0, ear_u)                                                           # (outward, up) about the pin
    for sF in (1, -1):
        f0, f1 = sorted((sF * (7.0 - HUB_IN), sF * (10.2 - HUB_IN)))
        # face strut ([RV]: a ~7 mm band): lower ear round the pin, slanting up and outward to the upper ear
        # [RV] edges: from 2.5 mm inboard of the pin, 5.5 mm under the axle, up to 3 mm outboard / 7 mm over it
        hcu = l2(hc)[1]
        s_lo, s_hi = ((-2.1, hcu - 5.5), 2.8), ((1.6, hcu + 7.0), 2.7)   # 28th pass [RV]: top 1.8 mm inboard (was 3.4)     # sixteenth pass: web 5.5 mm wide ([RV]), was 6.5
        # 28th pass [RV] grid zoom: a boss on the lower ear outboard of the arm's eye, 3.5..7.2 mm out from the pin,
        # 1.9 mm under to 5.0 mm over it (the toe insert's seat)
        hub.plate(hull([((0.0, 0.0), 4.6), s_lo, ((5.2, 0.1), 2.0), ((5.2, 3.0), 2.0)]), [circle((0.0, 0.0), 1.6, 16)], Op, Ah, Uh, Fh, f0, f1, "plastic")
        hub.plate(hull([s_lo, s_hi]), [], Op, Ah, Uh, Fh, f0, f1, "plastic")
        hub.plate(hull([s_hi, (ear_a, 3.4)]), [], Op, Ah, Uh, Fh, f0, f1, "plastic")
    plate_x = (UO - Op).dot(Ah)                                                    # plate centred under the ball
    for sF in (1, -1):
        ec = Op + Fh * (sF * (8.6 - HUB_IN)) + Uh * ear_u
        hub.tube(ec + Ah * 2.0, ec + Ah * 8.0, 1.5, 3.4, "plastic", 20)           # upper ear, screw hole along the axle
        hub.tube(ec + Ah * (plate_x + 2.0), ec + Ah * 2.0, 1.5, 2.6, "alu", 16)   # spacer
        hub.cyl(ec + Ah * (plate_x - 2.0), ec + Ah * 7.5, 1.5, "steel", 12)       # screw
        hub.lathe(ec + Ah * (plate_x - 2.0), -Ah, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.6), (0, 1.6)], "steel", 16)
    top_u = (UO - Op).dot(Uh) - 4.8
    mp = [((8.6 - HUB_IN, ear_u - top_u), 3.4), ((-8.6 + HUB_IN, ear_u - top_u), 3.4), ((0.0, -1.5), 3.0), ((0.0, -4.0), 4.0)]
    po = Op + Ah * plate_x + Uh * top_u
    hub.plate(hull(mp), [circle(p_, 1.5, 16) for p_, _ in mp[:2]], po, Fh, Uh, Ah, -2.0, 2.0, "plastic")   # link mount
    hub.ballstud(UO, -Uh, 4.8 + 3.0)
    if "hub" in KNUCKLES_FROM_B5:
        nm = B5_KNUCKLE_NAMES[side]
        strip_plastic(hub)
        w5 = B5_WHEELS[pre]
        rms = b5_body(hub, nm["hub"], [b5_line(nm["rpin"], a), (w5["centre"], w5["axis"])], [(qc, a.normalized()), (WC, AX.normalized())])
        DEBUG[pre + " Hub Carrier"] = {"B5 91414.1 fit rms (mm)": round(rms, 2)}
    emit(hub, None, col_car)

    wh = Part(pre + " Wheel")
    b5_wheel(wh, pre, WC, AX)                                                                      # B5 rim + tyre
    wh.cyl(WC + AX * 14.7, WC + AX * 18.7, 4.5, "alu", 6)                                         # nut
    wh_ob = emit(wh, None, col_car, bevel=0)
    wx = Part(pre + " Wheel Axle")                     # CVA axle + hex: in place before the wheel ([RV] p.24), child of the wheel
    wx.cyl(WC + AX * 9.6, WC + AX * 14.7, 6.93, "alu", 6)                                         # 12 mm hex ([RV] |x| 106.5..111.6)
    # CVA axle: [RV] p.24 plain shank past the hex to |x| 114.5, then the M5 thread to |x| 123.1 (AX 17.2..25.8 from
    # the wheel centre; it stopped at 17.5)
    wx.cyl(hc - AX * 6.0, WC, 2.5, "steel", 16)
    thr = [(0, 0), (2.5, 0), (2.5, 17.2)]
    for i in range(int((25.4 - 17.4) / 0.8)):
        t0 = 17.4 + 0.8 * i
        thr += [(2.05, t0 + 0.2), (2.5, t0 + 0.6)]
    thr += [(2.2, 25.8), (0, 25.8)]
    wx.lathe(WC, AX, thr, "steel", 16)
    emit(wx, wh_ob, col_car, bevel=0)

    cl = Part(pre + " Camber Link")
    gap_r = cl.link(UI, UO)
    emit(cl, None, col_car)

    # 67 mm HD CVA (p.14)
    ds = Part(pre + " Driveshaft")
    # p.14 Bag 7 / [RV]: the CVA coupler sits inside the hub's big inner bearing, so the slim bone (~3 mm, [RV]) runs
    # straight into the housing; nothing shows on its inboard side
    hub_in = hc - AX * 7.0
    dd = hub_in - DIs
    dn = dd.normalized()
    ds.cyl(DIs + dn * 3.0, hub_in, 1.5, "steel", 16)
    ds.lathe(hub_in, -dn, [(0, -2.0), (5.0, -2.0), (5.0, 1.5), (3.0, 3.0), (0, 3.0)], "steel", 24)   # coupler (in the bearing)
    ds.sphere(DIs, 3.6, "steel")
    ds.cyl(DIs - Y1 * 4.5 + dn * 0.0, DIs + Y1 * 4.5, 1.0, "steel", 12)                        # cross pin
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

# ================================================================================================ BODY
# Twenty-fifth pass (your request): the polycarbonate body of p.20 Bag 10 / p.21 Bag 11, lofted from cross-sections.
# The B5's JConcepts body in B5WithShocks.fbx is a faceted rear-motor design 316 mm long; warped onto this car it
# would still read as a B5, so the B7.1's own smooth shape is built instead. Each section: a vertical side from
# YB up to a rounded shoulder (radius RS) at YS, then a crowned deck (DECK) with the cab bubble (half width C as a
# fraction of the deck) rising to YT on the centreline.
# Sources: the side photo you sent (scaled on the shock caps, not the wheels -- it is a perspective shot with the
# near wheels much closer than the body); p.20 / p.21 iso views (cab-forward window, shoulders, tail at the rear
# tower); ends fixed by the model: the nose stops at the front tower (z 145), the tail just ahead of the rear
# shocks (z -90; the shocks and their tower screws stand behind it). Widths/heights clear the rails, battery holders, servo, motor, spur gear and shocks (checked below).
BODY_Z  = [-90.0, -78.0, -76.0, -60.0, -40.0, -20.0, 0.0, 20.0, 40.0, 60.0, 80.0, 100.0, 115.0, 126.0, 135.0, 145.0, 147.5, 149.5]
BODY_W  = [42.0, 51.0, 54.5, 57.5, 58.6, 58.6, 58.6, 58.6, 58.2, 54.5, 47.5, 40.0, 35.0, 30.0, 25.5, 21.0, 17.0, 12.0]
BODY_YB = [27.0, 27.0, 27.0, 26.5, 26.5, 26.5, 26.5, 26.5, 26.5, 27.0, 27.0, 29.0, 36.0, 41.0, 44.0, 47.0, 49.0, 50.5]
BODY_YS = [73.0, 75.0, 76.5, 75.0, 68.0, 64.0, 62.0, 61.5, 61.0, 60.5, 60.0, 58.5, 57.5, 56.5, 56.0, 55.0, 54.0, 52.5]
BODY_YT = [84.0, 88.5, 89.0, 89.0, 88.0, 87.5, 88.5, 89.5, 87.5, 81.5, 75.0, 69.5, 66.0, 63.5, 61.5, 59.0, 57.5, 55.5]
BODY_C  = [1.00, 0.90, 0.90, 0.85, 0.62, 0.50, 0.48, 0.52, 0.58, 0.64, 0.75, 0.90, 1.00, 1.00, 1.00, 1.00, 1.00, 1.00]
BODY_RS, BODY_DECK, BODY_T = 7.0, 4.0, 1.0
PANEL_Z0, PANEL_Z1, PANEL_D = -40.0, 62.0, 3.0           # recessed side panels (p.20)
SHOULDER_R, SHOULDER_R_REAR = 2.0, 3.0                   # shoulder ridge height, extra at the rear corners
WIN_Z0, WIN_Z1, WIN_K0, WIN_K1, WIN_RIM = 40.0, 80.0, 0.78, 0.62, 0.9   # window (cab front slope) and its frame
def body_tab(tab, z):
    """Monotone cubic (Fritsch-Carlson) through the table: smooth, no overshoot, no flat spots at the rows."""
    n = len(BODY_Z)
    if z <= BODY_Z[0]:
        return tab[0]
    if z >= BODY_Z[-1]:
        return tab[-1]
    d = [(tab[k + 1] - tab[k]) / (BODY_Z[k + 1] - BODY_Z[k]) for k in range(n - 1)]
    m = [d[0]] + [0.0 if d[k - 1] * d[k] <= 0 else 2.0 / (1.0 / d[k - 1] + 1.0 / d[k]) for k in range(1, n - 1)] + [d[-1]]
    k = max(i for i in range(n - 1) if BODY_Z[i] <= z)
    h = BODY_Z[k + 1] - BODY_Z[k]
    s = (z - BODY_Z[k]) / h
    return (tab[k] * (2 * s ** 3 - 3 * s ** 2 + 1) + h * m[k] * (s ** 3 - 2 * s ** 2 + s)
            + tab[k + 1] * (-2 * s ** 3 + 3 * s ** 2) + h * m[k + 1] * (s ** 3 - s ** 2))
def body_top(x, z):
    """Body top surface height at (|x|, z) inside the shoulders (the clearance check uses it too)."""
    W, YS, YT, C = body_tab(BODY_W, z), body_tab(BODY_YS, z), body_tab(BODY_YT, z), body_tab(BODY_C, z)
    rs = min(BODY_RS, W * 0.3)
    wt = W - rs
    deck = min(BODY_DECK, max(0.0, YT - YS))
    u = min(1.0, abs(x) / wt)
    cu = min(1.0, abs(x) / (wt * C))
    bump = max(0.0, 1.0 - cu ** 2.4) ** 1.2              # a broad cab / rear deck, rounding into the deck
    y = YS + deck * (1.0 - u * u) + max(0.0, YT - YS - deck) * bump
    ax = abs(x)
    sstep = lambda a, b, v: 0.0 if v <= a else 1.0 if v >= b else ((v - a) / (b - a)) ** 2 * (3 - 2 * (v - a) / (b - a))
    # p.20: a recessed panel each side of the cab ridge, from beside the window (blunt end, z 62) back to a point
    # (z -40), between the ridge (0.42 wt) and the shoulder ridge (0.86 wt); 3 mm deep, flat floor, soft edges
    taper = sstep(PANEL_Z0, PANEL_Z0 + 50.0, z) * (1.0 - sstep(PANEL_Z1 - 6.0, PANEL_Z1, z))
    if taper > 0.0:
        xc, hw = wt * 0.64, wt * 0.22 * taper ** 0.6
        y -= PANEL_D * min(1.0, taper * 3.0) * (1.0 - sstep(hw - 3.0, hw, abs(ax - xc)))
    # shoulder ridges along the outer edges, rising into the rear corners
    rr = SHOULDER_R + SHOULDER_R_REAR * (1.0 - sstep(-60.0, -10.0, z))
    rr *= 1.0 - sstep(95.0, 125.0, z)                   # fading out along the nose
    y += rr * math.exp(-((ax - wt * 0.93) / (wt * 0.07)) ** 2)
    # a raised frame round the window
    if WIN_Z0 - 4.0 < z < WIN_Z1 + 4.0:
        tw = (z - WIN_Z0) / (WIN_Z1 - WIN_Z0)
        half = (WIN_K0 + (WIN_K1 - WIN_K0) * min(1.0, max(0.0, tw))) * C * wt
        d_side = ax - half                               # > 0 outside the window's side edge
        d_end = max(WIN_Z0 - z, z - WIN_Z1)              # > 0 beyond its top / bottom edge
        d = max(d_side, d_end)
        if -1.0 < d < 5.0 and ax < half + 5.0:
            y += WIN_RIM * math.sin(math.pi * (d + 1.0) / 6.0)
    return y
def body_section(z, n_side=6, n_sh=6, n_top=56):
    """Half profile (x >= 0) from the bottom of the side to the centreline, as (x, y)."""
    W, YB, YS = body_tab(BODY_W, z), body_tab(BODY_YB, z), body_tab(BODY_YS, z)
    rs = min(BODY_RS, W * 0.3, (YS - YB) * 0.8)
    pts = [(W, YB + (YS - rs - YB) * i / n_side) for i in range(n_side)]
    for i in range(n_sh):
        a = math.pi / 2 * i / n_sh
        pts.append((W - rs + rs * math.cos(a), YS - rs + rs * math.sin(a)))
    wt = W - rs
    for i in range(n_top + 1):
        x = wt * (1.0 - i / n_top) ** 1.15                # a little denser toward the centre (the cab)
        pts.append((x, body_top(x, z)))
    return pts
zs_b = []
z_ = BODY_Z[0]
while z_ < BODY_Z[-1] - 1e-6:
    zs_b.append(z_)
    z_ += 2.0 if z_ > 130.0 else 1.5 if WIN_Z0 - 6.0 < z_ < WIN_Z1 + 6.0 else 3.0
zs_b.append(BODY_Z[-1])
sections = [body_section(z) for z in zs_b]
npt = len(sections[0])                                  # points per half; full ring = right half + mirrored left half
ring_n = 2 * npt - 1
b_verts = []
for z, sec in zip(zs_b, sections):
    full = sec + [(-x, y) for x, y in reversed(sec[:-1])]
    b_verts += [Vector((x, y, z)) for x, y in full]
def b_vi(i, j):
    return i * ring_n + j
body_faces, window_faces = [], []
for i in range(len(zs_b) - 1):
    for j in range(ring_n - 1):
        f = (b_vi(i, j), b_vi(i, j + 1), b_vi(i + 1, j + 1), b_vi(i + 1, j))
        c = sum((b_verts[k] for k in f), Vector()) / 4
        # p.20 / p.21: the window is the cab's front slope -- z 38..80, the bubble's upper part
        body_faces.append(f)
last = len(zs_b) - 1
nose_cap = tuple(b_vi(last, j) for j in range(ring_n))[::-1]
body = Part("Body")
body.mesh(b_verts, body_faces + [nose_cap], "body")
bmesh.ops.remove_doubles(body.bm, verts=body.bm.verts, dist=WELD_MM)
bmesh.ops.recalc_face_normals(body.bm, faces=body.bm.faces)
bmesh.ops.solidify(body.bm, geom=list(body.bm.faces), thickness=BODY_T)
# the window (p.20 / p.21): a trapezoid on the cab's front slope, laid 0.3 mm over the shell -- z 40 (top) .. 80
# (bottom), half width 0.78 .. 0.62 of the cab bubble, corners rounded by the sampling
nwz, nwx = 24, 16
w_verts, w_faces = [], []
for i in range(nwz + 1):
    z = WIN_Z0 + 1.2 + (WIN_Z1 - WIN_Z0 - 2.4) * i / nwz
    half = (WIN_K0 + (WIN_K1 - WIN_K0) * (z - WIN_Z0) / (WIN_Z1 - WIN_Z0)) * body_tab(BODY_C, z) * (body_tab(BODY_W, z) - BODY_RS) - 1.2
    for j in range(nwx + 1):
        x = half * (2.0 * j / nwx - 1.0)
        w_verts.append(Vector((x, body_top(x, z) + 0.4, z)))
for i in range(nwz):
    for j in range(nwx):
        a = i * (nwx + 1) + j
        w_faces.append((a, a + nwx + 1, a + nwx + 2, a + 1))
win = Part("Body Window")
win.mesh(w_verts, w_faces, "window")
bmesh.ops.remove_doubles(win.bm, verts=win.bm.verts, dist=WELD_MM)
bmesh.ops.solidify(win.bm, geom=list(win.bm.faces), thickness=0.3)
col_body = bpy.data.collections.new("Body")                # its own collection: hidden in every parts view
bpy.context.scene.collection.children.link(col_body)

# ---- twenty-seventh pass: YOUR body, scanned (RealityScan, B7.1_Photogrammetry\model.glb + its texture). When the
# scan is there it replaces the loft above (kept as the fallback). The scan comes in an arbitrary frame, on a base
# that is not flat (your note), about 4% small; all of it is worked out from the scan itself:
#   frame   -- a plane through the scan's outer border (the base) gives "up"; the body's long axis in that plane
#              gives "forward"; the nose is the lower end (34 vs 50 mm tall at the ends)
#   base    -- a smooth cubic surface fitted to the base around the body (0.4 mm residual) is cut away at 3 mm
#   scale   -- the walls' widest point (117.0 mm in the scan) -> your measurement, 122 mm
#   trim    -- base lumps outside the walls, the sliver under the nose and the flaps under the tail; light smoothing
#   place   -- centred; a sweep over fore-aft x height for the fewest parts crossing the shell put the tail at
#              z -105.6 (4 mm ahead of the rear tower), the nose at z 181.9 (the bumper's front is 184) and the lower
#              edge 2 mm over the chassis plate. p.20: the kit body has no posts, it sits on hook-and-loop tape.
#   front   -- (user) the nose sits on the V top plate, its tab slots in a hole under the front tower: no cut
BODY_SCAN = os.path.join(os.path.dirname(B5_FBX), "B7.1_Photogrammetry", "model.glb")
SCAN_WIDTH, SCAN_CUT, SCAN_DZ, SCAN_DY = 122.0, 3.0, 31.0, 25.0
SCAN_DENOISE, SCAN_SHELL, SCAN_VOXEL, SCAN_QUADS, SCAN_RIM_IT = 15, 8.0, 1.0, 16000, 12   # retopo (see below)
# seat: pitched nose-down about the tail rim until the nose rests on the V top plate (1.1 deg touches it); dz: the
# user asked 8-9 mm back for room at the front, the tail rim then sits in the rear tower -> 3 mm back, tail clear
SCAN_PITCH, SCAN_PIVOT = 1.0, (80.0, -110.0)                            # deg nose-down; pivot (y, z) car mm
# user fit in Blender (2026-12-18, "a little too big and too forward"): the finished shell scaled about the car
# origin, then moved back (car mm)
SCAN_FIT_SCALE, SCAN_FIT_DZ = 0.97611, -9.25
def scan_loops(bm):
    """Boundary edge loops, longest first (the first is the body's rim)."""
    be = {e for e in bm.edges if e.is_boundary}
    loops = []
    while be:
        e = be.pop(); loop = [e]; st = [e]
        while st:
            x = st.pop()
            for v in x.verts:
                for e2 in v.link_edges:
                    if e2 in be:
                        be.remove(e2); st.append(e2); loop.append(e2)
        loops.append(loop)
    loops.sort(key=lambda l: sum(e.calc_length() for e in l), reverse=True)
    return loops
def scan_fill_holes(bm):
    """Every boundary loop but the rim: filled, subdivided, relaxed into a membrane."""
    n = 0
    for loop in scan_loops(bm)[1:]:
        ring = {v for e in loop for v in e.verts}
        nf = bmesh.ops.holes_fill(bm, edges=loop, sides=len(loop) + 1)["faces"]
        if not nf:
            continue
        n += 1
        tri = bmesh.ops.triangulate(bm, faces=nf)["faces"]
        sub = bmesh.ops.subdivide_edges(bm, edges=list({e for f in tri for e in f.edges}), cuts=2, use_grid_fill=True)
        patch = {v for f in tri if f.is_valid for v in f.verts}
        patch |= {g for g in sub["geom"] if isinstance(g, bmesh.types.BMVert)}
        inner = [v for v in patch if v.is_valid and v not in ring]
        for _ in range(40):
            bmesh.ops.smooth_vert(bm, verts=inner, factor=0.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    return n
def scan_biggest(bm):
    """Keep the biggest face-connected piece."""
    seen, comps = set(), []
    for f in bm.faces:
        if f in seen:
            continue
        st = [f]; seen.add(f); comp = [f]
        while st:
            x = st.pop()
            for e in x.edges:
                for g in e.link_faces:
                    if g not in seen:
                        seen.add(g); st.append(g); comp.append(g)
        comps.append(comp)
    comps.sort(key=len, reverse=True)
    bmesh.ops.delete(bm, geom=[f for c in comps[1:] for f in c], context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
def load_body_scan():
    import numpy as np
    objs0, meshes0, mats0 = set(bpy.data.objects), set(bpy.data.meshes), set(bpy.data.materials)
    bpy.ops.import_scene.gltf(filepath=BODY_SCAN)
    new_objs = [o for o in bpy.data.objects if o not in objs0]
    src = next(o for o in new_objs if o.type == "MESH")
    bm = bmesh.new(); bm.from_mesh(src.data)
    bm.transform(Matrix.Scale(1000.0, 4) @ src.matrix_world)            # mm
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)            # glTF splits vertices at UV seams
    P = np.array([tuple(v.co) for v in bm.verts])
    # base plane through the scan's border (RANSAC, then least squares on its inliers)
    B = np.array([tuple(v.co) for v in bm.verts if any(e.is_boundary for e in v.link_edges)])
    rng = np.random.default_rng(1)
    best = (0, None)
    for _ in range(3000):
        a, b, c = B[rng.choice(len(B), 3, replace=False)]
        nn = np.cross(b - a, c - a)
        if np.linalg.norm(nn) < 1e-9:
            continue
        nn /= np.linalg.norm(nn)
        k = int((np.abs((B - a) @ nn) < 2.0).sum())
        if k > best[0]:
            best = (k, (a, nn))
    a, nn = best[1]
    Q = B[np.abs((B - a) @ nn) < 2.0]
    c0 = Q.mean(0); nn = np.linalg.svd(Q - c0)[2][2]
    h = (P - c0) @ nn
    if np.median(h) < 0:
        nn, h = -nn, -h
    q = (P - c0) - np.outer(h, nn)
    tallq = q[h > 4.0]; cc = tallq.mean(0)
    Lx = np.linalg.eigh(np.cov((tallq - cc).T))[1][:, 2]
    u = (q - cc) @ Lx
    hi = h > 4.0
    if h[hi & (u > 80)].max() > h[hi & (u < -80)].max():               # the nose is the low end: make it +z
        Lx = -Lx
    Wx = np.cross(nn, Lx)                                               # +x = up x forward, as the build frame
    S = np.stack([(q - cc) @ Wx, h, (q - cc) @ Lx], 1)
    # the base is not flat: fit a cubic surface to it outside the body's footprint, measure heights from it
    tall = S[S[:, 1] > 15.0]
    cell = lambda P_: set(zip(np.floor(P_[:, 0] / 3.0).astype(int), np.floor(P_[:, 2] / 3.0).astype(int)))
    foot = {(i + di, j + dj) for i, j in cell(tall) for di in range(-2, 3) for dj in range(-2, 3)}
    ci, cj = np.floor(S[:, 0] / 3.0).astype(int), np.floor(S[:, 2] / 3.0).astype(int)
    basem = np.array([(i, j) not in foot for i, j in zip(ci, cj)]) & (S[:, 1] < 12.0)
    def design(P_):
        x_, z_ = P_[:, 0] / 100.0, P_[:, 2] / 100.0
        return np.stack([x_ ** i * z_ ** j for i in range(4) for j in range(4) if i + j <= 3], 1)
    base = S[basem]; keep = np.ones(len(base), bool)
    for _ in range(4):
        coef = np.linalg.lstsq(design(base[keep]), base[keep, 1], rcond=None)[0]
        r = base[:, 1] - design(base) @ coef
        keep = np.abs(r) < max(1.0, 2.5 * np.std(r[keep]))
    S[:, 1] -= design(S) @ coef
    # width / centre from the walls (10..30 mm up) over the middle stations, then scale to the measured width
    wid, ctr = [], []
    for uu in np.arange(-60, 40, 4):
        s = S[(np.abs(S[:, 2] - uu) < 2) & (S[:, 1] > 10) & (S[:, 1] < 30)]
        if len(s) > 50:
            lo, hi_ = np.percentile(s[:, 0], [0.5, 99.5]); wid.append(hi_ - lo); ctr.append((lo + hi_) / 2)
    K = SCAN_WIDTH / max(wid)
    S[:, 0] -= float(np.median(ctr))
    S *= K
    for v, p in zip(bm.verts, S):
        v.co = Vector(p)
    # the walls' half width per 4 mm station (the cleaner side), for the lump trim
    half = {}
    for uu in np.arange(np.floor(S[:, 2].min() / 4) * 4, S[:, 2].max() + 4, 4):
        s = S[(np.abs(S[:, 2] - uu) < 2) & (S[:, 1] > 10) & (S[:, 1] < 30)]
        if len(s) > 30:
            lo, hi_ = np.percentile(s[:, 0], [1.0, 99.0]); half[int(uu // 4)] = min(-lo, hi_)
    zmin, zmax = S[:, 2].min(), S[:, 2].max()
    def junk(p):
        if p.y < SCAN_CUT:
            return True                                                 # the base
        hw = half.get(int(p.z // 4))
        if hw is not None and abs(p.x) > hw + 3.0 and p.y < 14.0:
            return True                                                 # base lumps stuck to the walls
        if p.z > zmax - 28.0 and p.y < 22.0:
            return True                                                 # the dark sliver under the nose
        if p.z < zmin + 18.0 and p.y < 24.0:
            return True                                                 # the flaps under the tail
        return False
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if junk(v.co)], context="VERTS")
    # under the tail roof the scan carries a sheet bridging the roof's rear edge down to the base (the mesher closing
    # the cavity no camera saw), and the same "chin" under the nose from its tip down to the base: behind the cab tub
    # (car z < -30) and ahead of it (car z > 90), anything with shell above it goes
    from mathutils.bvhtree import BVHTree
    bm.faces.ensure_lookup_table()
    tree = BVHTree.FromBMesh(bm)
    bm.normal_update()
    up = Vector((0.0, 1.0, 0.0))
    def under_roof(v):
        p = v.co
        if -30.0 - SCAN_DZ < p.z < 90.0 - SCAN_DZ:
            return False                                                # the cab tub: its walls stand under the roof
        if abs(p.x) > 20.0 and abs(v.normal.x) > 0.6:
            return False                                                # a side wall (tucked under the shoulder)
        return tree.ray_cast(p + up * 5.0, up, 200.0)[0] is not None
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if under_roof(v)], context="VERTS")
    # keep the biggest connected piece
    seen, pieces = set(), []
    for v in bm.verts:
        if v in seen:
            continue
        st, pc = [v], [v]; seen.add(v)
        while st:
            x_ = st.pop()
            for e in x_.link_edges:
                w_ = e.other_vert(x_)
                if w_ not in seen:
                    seen.add(w_); st.append(w_); pc.append(w_)
        pieces.append(pc)
    pieces.sort(key=len, reverse=True)
    bmesh.ops.delete(bm, geom=[v for pc in pieces[1:] for v in pc], context="VERTS")
    # onto the car
    bm.transform(Matrix.Translation((0.0, SCAN_DY, SCAN_DZ)))
    _pv = Vector((0.0, SCAN_PIVOT[0], SCAN_PIVOT[1]))
    bm.transform(Matrix.Translation(_pv) @ Matrix.Rotation(math.radians(SCAN_PITCH), 4, 'X') @ Matrix.Translation(-_pv))
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.normal_update(); bm.faces.ensure_lookup_table()
    _fy = np.array([f.calc_center_median().y for f in bm.faces]); _ny = np.array([f.normal.y for f in bm.faces])
    if _ny[_fy > np.percentile(_fy, 85)].mean() < 0:                    # outward: the roof faces up
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    # ---- retopology (28th pass, user: "a smooth mesh from the scan, a retopo"; "holes on the bottom"):
    #   1. holes in the scan (all boundary loops but the rim) filled with smoothed membranes
    #   2. the scan denoised (rim pinned) -> the shape reference
    #   3. a closed shell grown 8 mm inward from it, voxel remeshed (1 mm), QuadriFlow lays even quads over it
    #   4. the outer skin kept (faces on the reference, facing out), its pinholes filled, snapped onto the reference;
    #      the rim smoothed along itself, interior relaxed, snapped again
    #   5. UVs (your paint) transferred from the scan, 1 mm thick
    _orig = bm.faces.layers.int.new("orig")                           # the scan's own faces (they carry its UVs)
    for f in bm.faces:
        f[_orig] = 1
    n_holes = scan_fill_holes(bm)
    _inner = [v for v in bm.verts if not v.is_boundary]
    for _ in range(SCAN_DENOISE):
        bmesh.ops.smooth_vert(bm, verts=_inner, factor=0.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    bm.normal_update(); bm.faces.ensure_lookup_table()
    ref_tree = BVHTree.FromBMesh(bm)
    if os.environ.get("B71_SCAN_DUMP"):                                 # retopo prototyping: the cleaned surface
        _bd = bm.copy(); _bd.transform(CONV); _md = bpy.data.meshes.new("Body Raw"); _bd.to_mesh(_md); _bd.free()
        col_body.objects.link(bpy.data.objects.new("Body Raw", _md))
    th = bm.copy()
    bmesh.ops.solidify(th, geom=list(th.faces), thickness=SCAN_SHELL)  # + = against the (outward) normals
    tme = bpy.data.meshes.new("scan_thick"); th.to_mesh(tme); th.free()
    tob = bpy.data.objects.new("scan_thick", tme); bpy.context.scene.collection.objects.link(tob)
    vm = tob.modifiers.new("vox", "REMESH"); vm.mode = "VOXEL"; vm.voxel_size = SCAN_VOXEL
    dg = bpy.context.evaluated_depsgraph_get()
    vme = bpy.data.meshes.new_from_object(tob.evaluated_get(dg)); tob.modifiers.clear(); tob.data = vme
    vb = bmesh.new(); vb.from_mesh(vme)
    scan_biggest(vb)                                                    # voxel crumbs make QuadriFlow refuse
    bmesh.ops.remove_doubles(vb, verts=vb.verts, dist=1e-4)             # so does a coincident vertex pair
    bmesh.ops.recalc_face_normals(vb, faces=vb.faces)
    vb.to_mesh(vme); vb.free()
    for o_ in bpy.context.view_layer.objects:
        o_.select_set(False)
    tob.select_set(True); bpy.context.view_layer.objects.active = tob
    r_ = bpy.ops.object.quadriflow_remesh(target_faces=SCAN_QUADS, use_mesh_symmetry=False, use_preserve_sharp=False,
                                          use_preserve_boundary=False, seed=0, mode="FACES")
    if "FINISHED" not in r_:
        raise RuntimeError("QuadriFlow refused the body shell")
    qb = bmesh.new(); qb.from_mesh(tob.data); qb.normal_update()
    bpy.data.objects.remove(tob)
    kill = []
    for f in qb.faces:
        loc, nrm, _i, d = ref_tree.find_nearest(f.calc_center_median())
        if loc is None or d > SCAN_SHELL * 0.4 or f.normal.dot(nrm) < 0.3:
            kill.append(f)                                              # the inner side and the rim band
    bmesh.ops.delete(qb, geom=kill, context="FACES")
    bmesh.ops.delete(qb, geom=[v for v in qb.verts if not v.link_faces], context="VERTS")
    scan_biggest(qb)
    n_holes2 = scan_fill_holes(qb)
    def snap(vs):
        for v in vs:
            loc = ref_tree.find_nearest(v.co)[0]
            if loc is not None:
                v.co = loc
    snap(qb.verts)
    for _ in range(SCAN_RIM_IT):
        newco = {}
        for v in qb.verts:
            if v.is_boundary:
                nb = [e.other_vert(v) for e in v.link_edges if e.is_boundary]
                if len(nb) == 2:
                    newco[v] = v.co * 0.5 + (nb[0].co + nb[1].co) * 0.25
        for v, c in newco.items():
            v.co = c
        bmesh.ops.smooth_vert(qb, verts=[v for v in qb.verts if not v.is_boundary], factor=0.5,
                              use_axis_x=True, use_axis_y=True, use_axis_z=True)
        snap(qb.verts)
    bmesh.ops.dissolve_degenerate(qb, edges=qb.edges, dist=0.05)
    n_quads = sum(1 for f in qb.faces if len(f.verts) == 4)
    n_loops = len(scan_loops(qb))
    # UVs (your paint). Each corner takes the UV of its nearest ORIGINAL scan triangle (fill patches have none),
    # clamped onto that triangle; if a face's corners land on different islands of the texture atlas, the odd
    # corners are re-projected onto the nearest triangle of the face's majority island (no face straddles a seam)
    from mathutils.geometry import barycentric_transform, closest_point_on_tri
    ruv = bm.loops.layers.uv.active
    suv = qb.loops.layers.uv.new("UVMap")
    tris = [f for f in bm.faces if f[_orig] and len(f.verts) == 3]
    bm.verts.index_update()
    parent = list(range(len(tris)))                                    # islands: UV-connected original triangles
    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]; i = parent[i]
        return i
    tix = {f: i for i, f in enumerate(tris)}
    for e in bm.edges:
        fs = [f for f in e.link_faces if f in tix]
        if len(fs) == 2:
            def uvs(f):
                return {l_.vert: l_[ruv].uv.copy() for l_ in f.loops}
            u0, u1 = uvs(fs[0]), uvs(fs[1])
            if all((u0[v] - u1[v]).length < 1e-5 for v in e.verts):
                parent[root(tix[fs[0]])] = root(tix[fs[1]])
    island = [root(i) for i in range(len(tris))]
    _vco = [v.co.copy() for v in bm.verts]
    gtree = BVHTree.FromPolygons(_vco, [[v.index for v in f.verts] for f in tris])
    itrees = {}
    def island_tree(k):
        if k not in itrees:
            ids = [i for i in range(len(tris)) if island[i] == k]
            itrees[k] = (BVHTree.FromPolygons(_vco, [[v.index for v in tris[i].verts] for i in ids]), ids)
        return itrees[k]
    def uv_at(p, i):
        A, B_, C = (l_.vert.co for l_ in tris[i].loops)
        UA, UB, UC = (Vector((l_[ruv].uv.x, l_[ruv].uv.y, 0.0)) for l_ in tris[i].loops)
        u = barycentric_transform(closest_point_on_tri(p, A, B_, C), A, B_, C, UA, UB, UC)
        return (u.x, u.y)
    n_moved = 0
    if ruv is not None:
        for f in qb.faces:
            hits = [gtree.find_nearest(l_.vert.co)[2] for l_ in f.loops]
            isl = [island[i] for i in hits]
            maj = max(set(isl), key=isl.count)
            for l_, i, k in zip(f.loops, hits, isl):
                if k != maj:
                    tr, ids = island_tree(maj)
                    i = ids[tr.find_nearest(l_.vert.co)[2]]; n_moved += 1
                l_[suv].uv = uv_at(l_.vert.co, i)
    report["body scan: texture islands / corners re-projected onto their face's island"] = [len(set(island)), n_moved]
    bm.free()
    sme = bpy.data.meshes.new("scan_skin"); qb.to_mesh(sme); qb.free()
    sob = bpy.data.objects.new("scan_skin", sme); bpy.context.scene.collection.objects.link(sob)
    sd = sob.modifiers.new("t", "SOLIDIFY"); sd.thickness = 1.0; sd.offset = -1.0   # 1 mm polycarbonate, inward
    dg = bpy.context.evaluated_depsgraph_get()
    ume = bpy.data.meshes.new_from_object(sob.evaluated_get(dg))
    bpy.data.objects.remove(sob)
    bm = bmesh.new(); bm.from_mesh(ume)
    bm.transform(Matrix.Translation((0.0, 0.0, SCAN_FIT_DZ)) @ Matrix.Scale(SCAN_FIT_SCALE, 4))
    bm.transform(CONV)
    if CONV.determinant() < 0:                                          # CONV mirrors: flip the winding back so the
        bmesh.ops.reverse_faces(bm, faces=bm.faces)                     # normals face out (SeeD culls back faces)
    me = bpy.data.meshes.new("Body")
    bm.to_mesh(me); bm.free()
    # material: your paint from the scan's texture (base colour for anything that ignores textures)
    mat = bpy.data.materials.new("body_scan")
    mat.diffuse_color = (0.15, 0.45, 0.30, 1)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(os.path.join(os.path.dirname(BODY_SCAN), "tex_u0_v0_diffuse.jpg"), check_existing=True)
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.25
    me.materials.clear()
    me.materials.append(mat)
    for poly in me.polygons:
        poly.material_index = 0
        poly.use_smooth = True
    ob = bpy.data.objects.new("Body", me)
    col_body.objects.link(ob)
    ob.parent = chassis_root
    for o in new_objs:
        bpy.data.objects.remove(o)
    for m in [m for m in bpy.data.meshes if m not in meshes0 and m is not ob.data and m.name != "Body Raw"]:
        bpy.data.meshes.remove(m)
    for m in [m for m in bpy.data.materials if m not in mats0 and m is not mat]:
        bpy.data.materials.remove(m)
    report["body scan: scale to 122 mm / holes filled scan, skin / skin quads, rim loops / faces (1 mm thick)"] = [
        round(float(K), 4), [n_holes, n_holes2], [n_quads, n_loops], len(ob.data.polygons)]
    return ob

if os.path.exists(BODY_SCAN):
    body.bm.free(); win.bm.free()
    body_ob = load_body_scan()
else:
    body_ob = emit(body, chassis_root, col_body, bevel=0)
    emit(win, chassis_root, col_body, bevel=0)
# ---- wing (p.21 Bag 11): the AE-style polycarbonate wing on the wing mount's buttons. Not the B5's Pro-Line
# Trifecta (deep moulded humps); p.21 draws a near-flat plane with a raised centre panel between two fold lines, a
# kicked-up rear half and folded-down endplates, held by a dog-bone button plate and two screws. Span 166 (endplates
# at |x| 83), chord 105 from just behind the rear tower (your photo, corrected for perspective: the wing sits about
# centred over the rear axle); the front half climbs 6 deg, the rear 16 deg; endplates 20 -> 38 mm deep, arched clear of the rear tyres (8 mm over the tread).
WING_HX, WING_LE, WING_CH = 83.0, RT_F - RT_T - WMP_T - 6.0, 105.0     # LE just behind the tower's shock nuts
WING_A1, WING_A2, WING_KINK = math.radians(6.0), math.radians(16.0), 0.45
WING_CP, WING_CP_X, WING_T = 3.0, 40.0, 1.0            # centre panel rise, half width
WING_Y0 = WM_PAD_Y + 3.0 + 3.5 + WING_T / 2             # mid-surface on the button tops (pad 3 + button 3.5)
_rwc, _rtr = P("rearWheelCenter"), B5_WHEELS["Rear Right"]["radius"]
def wing_y(x, z):
    """Wing mid-surface rise at (x, z): climbs from the leading edge, kinks up at WING_KINK, raised centre panel."""
    v = max(0.0, WING_LE - z)                           # mm behind the leading edge
    k = WING_KINK * WING_CH
    y = v * math.tan(WING_A1) if v < k else k * math.tan(WING_A1) + (v - k) * math.tan(WING_A2)
    t = min(1.0, max(0.0, (abs(x) - WING_CP_X) / 6.0))
    return y + WING_CP * (1.0 - t * t * (3 - 2 * t))
_wy_hole = wing_y(11.0, WM_HOLE_Z)
def wing_top(x, z):
    return WING_Y0 + wing_y(x, z) - _wy_hole
w_rows = []
nchord, nspan = 36, 70
for i in range(nchord + 1):
    z = WING_LE - WING_CH * i / nchord
    v = i / nchord
    yt_edge = wing_top(WING_HX, z)
    tyre = 0.0
    if abs(z - _rwc.z) < _rtr:
        tyre = _rwc.y + math.sqrt(_rtr ** 2 - (z - _rwc.z) ** 2) + 8.0
    yb = min(yt_edge - 3.0, max(yt_edge - (20.0 + 18.0 * v), tyre))
    row = [(-WING_HX, yb), (-WING_HX, yt_edge - 3.0), (-WING_HX + 0.9, yt_edge - 0.9)]
    for j in range(nspan + 1):
        x = -(WING_HX - 3.0) + 2.0 * (WING_HX - 3.0) * j / nspan
        row.append((x, wing_top(x, z)))
    row += [(WING_HX - 0.9, yt_edge - 0.9), (WING_HX, yt_edge - 3.0), (WING_HX, yb)]
    w_rows.append([Vector((x, y, z)) for x, y in row])
wn = len(w_rows[0])
wg_verts = [p for r in w_rows for p in r]
wg_faces = [(i * wn + j, i * wn + j + 1, (i + 1) * wn + j + 1, (i + 1) * wn + j) for i in range(nchord) for j in range(wn - 1)]
wing = Part("Wing")
WING_FWD = 12.0                                         # B5 wing slid forward on the buttons (user, side view)
if B5_WING.get("wing"):
    # 28th pass (user: "copy paste the one from the B5, it should not be too far off"): the B5's Pro-Line Trifecta as
    # its CAD has it, moved so the B5 mount's button tops land on ours (x kept: B5 buttons |x| 11.5, ours 11)
    _mv = [p for vs, fs in B5_WING["mount"] for p in vs]
    _ytop = max(p.y for p in _mv)
    _top = [p for p in _mv if p.y > _ytop - 0.5]
    WING_D = Vector((0.0, WM_PAD_Y + 3.0 + 3.5 - _ytop, WM_HOLE_Z - sum(p.z for p in _top) / len(_top)))
    # the B5 mount's highest points are posts through the wing: seat the wing's UNDERSIDE at the buttons on ours
    # (the B5 mount only gives the fore-aft reference; the height comes from rays at the buttons below)
    WING_D.z += WING_FWD                                                # user: 10-15 mm too far back on the buttons
    from mathutils.bvhtree import BVHTree as _BVH
    _pv, _pf = [], []
    for vs, fs in B5_WING["wing"]:
        _pf += [tuple(i + len(_pv) for i in f) for f in fs]; _pv += [p + WING_D for p in vs]
    _wt = _BVH.FromPolygons(_pv, _pf)
    def _wing_hits(x):
        """Underside / top of the wing over a button (rays up from below and down from above)."""
        up_ = _wt.ray_cast(Vector((x, 0.0, WM_HOLE_Z)), Vector((0, 1, 0)), 400.0)[0]
        dn_ = _wt.ray_cast(Vector((x, 400.0, WM_HOLE_Z)), Vector((0, -1, 0)), 400.0)[0]
        return up_.y, dn_.y
    _h = [_wing_hits(s * 11.0) for s in (1, -1)]
    WING_D.y += WM_PAD_Y + 3.0 + 3.5 - min(h[0] for h in _h)            # seated on the higher button contact
    _wv = []
    for vs, fs in B5_WING["wing"]:
        wing.mesh([p + WING_D for p in vs], fs, "wing")
        _wv += [p + WING_D for p in vs]
    _bp_y = max(h[1] for h in _h) + (WM_PAD_Y + 3.0 + 3.5 - min(h[0] for h in _h))
    report["B5 wing: moved by (mm, build frame) / wing thickness at the buttons"] = [[round(c, 1) for c in WING_D], round(_h[0][1] - _h[0][0], 2)]
    WING_HX = max(abs(p.x) for p in _wv); WING_LE = max(p.z for p in _wv); WING_CH = WING_LE - min(p.z for p in _wv)
else:
    wing.mesh(wg_verts, wg_faces, "wing")
    bmesh.ops.remove_doubles(wing.bm, verts=wing.bm.verts, dist=WELD_MM)
    bmesh.ops.recalc_face_normals(wing.bm, faces=wing.bm.faces)
    bmesh.ops.solidify(wing.bm, geom=list(wing.bm.faces), thickness=WING_T)
    _bp_y = wing_top(11.0, WM_HOLE_Z) + WING_T / 2
# dog-bone button plate on top (p.21) and two M3 BHCS through it, the wing and the mount's buttons
wing.plate(fillet(hull([((-11.0, WM_HOLE_Z), 5.5), ((11.0, WM_HOLE_Z), 5.5)]), 2.0), [], Vector((0, 0, 0)), X1, Z1, Y1,
           _bp_y, _bp_y + 2.5, "plastic", bev=0.4)
for s in (1, -1):
    wing.lathe(Vector((s * 11.0, _bp_y + 2.5, WM_HOLE_Z)), Y1, [(0, 0), (2.8, 0), (2.8, 1.0), (2.2, 1.6), (0, 1.6)], "steel", 16)
wing_ob = emit(wing, chassis_root, col_body, bevel=0)
from mathutils.bvhtree import BVHTree
def _bvh(o):
    bm_ = bmesh.new(); bm_.from_mesh(o.data); bm_.transform(o.matrix_world); t_ = BVHTree.FromBMesh(bm_); bm_.free(); return t_
_wt = _bvh(wing_ob)
# the wing touches only the wing mount's buttons (it sits on them)
DEBUG["wing overlaps (part: triangle pairs; Wing Mount = its buttons, expected)"] = {
    o.name: len(h) for o in col_car.objects if o.type == "MESH" for h in [_wt.overlap(_bvh(o))] if h}
report["wing: span / chord / leading-edge z / top y at the buttons (mm)"] = [round(2 * WING_HX, 1), round(WING_CH, 1), round(WING_LE, 1), round(_bp_y, 1)]
# clearance: every chassis-side vertex under the body's footprint must sit below its inner surface (loft); for
# the scanned body, an exact test: the parts whose triangles meet the body's (triangle pairs, and where)
_clash = {}
if os.path.exists(BODY_SCAN):
    _bt = _bvh(body_ob)
    _bm_b = bmesh.new(); _bm_b.from_mesh(body_ob.data); _bm_b.faces.ensure_lookup_table()
    for o in col_car.objects:
        if o.type != "MESH":
            continue
        hits = _bt.overlap(_bvh(o))
        if hits:
            ps = [CONV.inverted() @ v.co for i_, j_ in hits for v in _bm_b.faces[i_].verts]
            _clash[o.name] = [len(hits), [round(min(p.x for p in ps), 1), round(max(p.x for p in ps), 1)],
                              [round(min(p.y for p in ps), 1), round(max(p.y for p in ps), 1)],
                              [round(min(p.z for p in ps), 1), round(max(p.z for p in ps), 1)]]
    _bm_b.free()
for o in (col_car.objects if not os.path.exists(BODY_SCAN) else []):
    if o.type != "MESH":
        continue
    xf = CONV.inverted() @ o.matrix_world
    worst = None
    for v in o.data.vertices:
        p = xf @ v.co
        if not (BODY_Z[0] + 2.0 < p.z < BODY_Z[-3]) or abs(p.x) > body_tab(BODY_W, p.z) - BODY_T:
            continue
        if p.y < body_tab(BODY_YB, p.z):
            continue
        rs = min(BODY_RS, body_tab(BODY_W, p.z) * 0.3)
        lim = body_top(min(abs(p.x), body_tab(BODY_W, p.z) - rs), p.z) - BODY_T
        if lim < p.y < lim + BODY_T + 3.0 and (worst is None or p.y - lim > worst[0]):     # in or just over the shell
            worst = (p.y - lim, round(p.x, 1), round(p.y, 1), round(p.z, 1))
    if worst:
        _clash[o.name] = [round(worst[0], 1)] + list(worst[1:])
DEBUG["body clearance: parts poking through (loft: mm over the inner surface at x y z; scan: triangle pairs, body x/y/z ranges)"] = _clash
report["body: length / max width / top over the plate (mm)"] = [round(BODY_Z[-1] - BODY_Z[0], 1), round(2 * max(BODY_W), 1), round(max(BODY_YT) - TOP, 1)]

print("B71DEBUG " + str(DEBUG))

report["manual overrides (old -> new, mm)"] = {k: [[round(c, 1) for c in o], [round(c, 1) for c in n], note] for k, (o, n, note) in MANUAL.items()}
report["front minus rear wheel centre height (mm)"] = round(P("frontWheelCenter").y - P("rearWheelCenter").y, 1)
report["wheelbase (mm)"] =round(P("frontWheelCenter").z - P("rearWheelCenter").z, 1)
report["front track (mm, wheel centres)"] = round(2 * P("frontWheelCenter").x, 1)
report["rear track (mm, wheel centres)"] = round(2 * P("rearWheelCenter").x, 1)

# parts hang under the chassis root too? No: Load visual wants one node per part at the top level.
# ------------------------------------------------------------------------------------------------ hardpoints
# "HP <key> R/L": the hardpoints this model is built on, exported with it. SeeD's "Load visual" re-fits the
# parts FROM these (not from the B5M reference) to the car's own geometry -- identity when the car carries the
# kit setup written below. An axis key is an empty 10 mm along the axis from its base point (AXIS_BASE).
AXIS_BASE = {"frontLowerAxis": "frontLowerInner", "rearLowerAxis": "rearLowerInner", "frontAxle": "frontWheelCenter",
             "rearAxle": "rearWheelCenter", "frontBellcrankAxis": "frontBellcrankPivot"}
for key, v in sorted(G.items()):
    if len(v) != 3:
        continue
    is_axis = "Axis" in key or "Axle" in key
    if is_axis and key not in AXIS_BASE:
        continue
    for s, side in SIDES:
        e = bpy.data.objects.new(f"HP {key} {side[0]}", None)
        if is_axis:
            e.empty_display_type = "PLAIN_AXES"
            e.empty_display_size = 0.0012
            q = P(AXIS_BASE[key]) + D(key) * 10.0
            e["axis_of"] = AXIS_BASE[key]
        else:
            e.empty_display_type = "SPHERE"
            e.empty_display_size = 0.0018
            q = Vector(v) * 1000.0
        e.location = CONV @ M(q, s)
        col_hp.objects.link(e)
col_hp.hide_render = True

# ---- the kit setup (env B71_SETUP_OUT): the geometry this model is built on, all of it -- every hardpoint and axis,
# the chassis bottom, the B5 tyres' size as the model tire -- so the car and the model match key for key
SETUP_OUT = os.environ.get("B71_SETUP_OUT")
if SETUP_OUT:
    def fmt(v):
        return " ".join(repr(float(f"{c:.7g}")) for c in v)
    base_order = [k for (sec, k) in parse(BASE) if sec == "RCBuggyGeometry"]
    keys = [k for k in base_order if k in G and len(G[k]) == 3] + sorted(k for k in G if len(G[k]) == 3 and k not in base_order)
    fw, rw = B5_WHEELS["Front Right"], B5_WHEELS["Rear Right"]
    with open(SETUP_OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("# SeeD RC buggy setup -- [section] then key = value, '#' comments.\n")
        f.write("# Loading is partial: keys left out keep the car's current values.\n")
        f.write("# B7.1 kit geometry, the one B7.1_model.blend / .fbx is built on: '" + os.path.basename(BASE) + "' + '" + os.path.basename(OVER) + "'\n")
        f.write("# + measurements on the kit manual's CAD renders (Tools\\B71Model\\B7.1_model_report.md in the SeeD repo, written by\n")
        f.write("# B7.1_build.py). Every hardpoint and axis, the chassis bottom and the model tire (the B5 wheels the model carries).\n")
        f.write("# Geometry only: no collider, skids or constraints.\n")
        for k, (o, n, note) in MANUAL.items():
            f.write(f"# {k}: {note}\n")
        for k, (o, n, note) in AXES.items():
            f.write(f"# {k}: {note}\n")
        f.write("\n[RCBuggyGeometry]\n")
        f.write(f"chassisBottom = {fmt(G['chassisBottom'])}\n")
        f.write(f"wheelRadiusFront = {fmt([fw['setup_radius'] / 1000.0])}\n")
        f.write(f"wheelWidthFront = {fmt([fw['setup_width'] / 1000.0])}\n")
        f.write(f"wheelRadiusRear = {fmt([rw['setup_radius'] / 1000.0])}\n")
        f.write(f"wheelWidthRear = {fmt([rw['setup_width'] / 1000.0])}\n")
        for k in keys:
            f.write(f"{k} = {fmt(G[k])}\n")
    print("B71SETUP " + SETUP_OUT)

# ------------------------------------------------------------------------------------------------ save + render
bpy.context.scene.unit_settings.system = "METRIC"
bpy.context.scene.unit_settings.length_unit = "MILLIMETERS"
os.makedirs(os.path.dirname(OUT_BLEND), exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)
# the engine's copy, next to the .blend: meshes + the HP empties, Blender's default FBX axes (what "Load visual"
# expects). Every mesh went through clean_bm: welded, triangulated, each shell facing out.
OUT_FBX = os.path.splitext(OUT_BLEND)[0] + ".fbx"
bpy.ops.export_scene.fbx(filepath=OUT_FBX, object_types={"EMPTY", "MESH"}, use_custom_props=False, add_leaf_bones=False)
print("B71FBX " + OUT_FBX)

import json
print("B71REPORT " + json.dumps(report))

if RENDER_DIR:
    os.makedirs(RENDER_DIR, exist_ok=True)
    sc_ = bpy.context.scene
    col_r = bpy.data.collections.new("Render")
    sc_.collection.children.link(col_r)
    gy = min(P("frontWheelCenter").y - B5_WHEELS["Front Right"]["setup_radius"], P("rearWheelCenter").y - B5_WHEELS["Rear Right"]["setup_radius"]) * 0.001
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
    sh.show_shadows = False                      # the manual's CAD renders have no cast shadows (user, 2026-12-07)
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
    body_obs = list(col_body.objects)                       # the parts renders and the matched views show no body
    for o in body_obs:
        o.hide_render = True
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
    # the body on its own renders (twenty-fifth pass): the manual's look as on p.21, then in colour with the wheels
    for o in body_obs:
        o.hide_render = False
    for name, loc, tgt, lens in [("manual_body_3q", (-0.30, -0.44, 0.30), (0.0, -0.02, 0.03), 38),
                                 ("manual_body_side", (-1.0, 0.015, 0.05), (0.0, 0.015, 0.05), 0)]:
        sc_.render.resolution_x, sc_.render.resolution_y = 1600, 1000
        look(loc, tgt, None if lens else 0.50, lens or 50)            # wide enough for the wing
        sc_.render.filepath = os.path.join(RENDER_DIR, name + ".png")
        bpy.ops.render.render(write_still=True)
    sh.color_type = "TEXTURE"                   # the body's scanned paint (textureless parts fall back to their colour)
    sh.show_object_outline = False
    sc_.world.color = (0.55, 0.57, 0.6)
    for wobj in wheels:
        wobj.hide_render = False
    ground.hide_render = False
    for name, loc, tgt, ortho, lens in [("body_persp_front_left", (0.42, -0.48, 0.30), (0.0, -0.01, 0.04), None, 50),
                                        ("body_side_right", (-1.0, 0.015, 0.05), (0.0, 0.015, 0.05), 0.50, 0)]:
        look(loc, tgt, ortho, lens or 50)
        sc_.render.filepath = os.path.join(RENDER_DIR, name + ".png")
        bpy.ops.render.render(write_still=True)
    for o in body_obs:
        o.hide_render = True
    for wobj in wheels:
        wobj.hide_render = True
    ground.hide_render = True
    sh.color_type = "SINGLE"
    sh.show_object_outline = True
    sc_.world.color = (1.0, 1.0, 1.0)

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
                "FV_p24": ("Shock Body", "Shock Shaft", "Camber Link", "Steering Link", "Tower Cover", "Side Rails", "Side Rail Posts"),
                "RV_p24": ("Shock Body", "Shock Shaft", "Camber Link", "Motor", "Side Rails", "Side Rail Posts"),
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
    for o in body_obs:
        o.hide_render = False
    # keep the render setup out of the saved model
