"""blender -b B7.1_model.blend --python render_views.py -- [VIEW ...]
Renders each fitted view of views.json in the manual's look (one grey, outlines, cavity, white, no shadows)
to work/<view>_model.png at the manual picture's exact size and camera."""
import bpy, sys, os, json
from mathutils import Vector, Matrix
HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
views = json.load(open(os.path.join(HERE, "views.json")))
REF = os.path.join(HERE, "..", "B7.1_manual_refs")
sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"
sh = sc.display.shading
sh.light = "STUDIO"; sh.color_type = "SINGLE"; sh.single_color = (0.80, 0.80, 0.82)
sh.show_shadows = False; sh.show_cavity = True; sh.cavity_type = "BOTH"
sh.show_object_outline = True; sh.object_outline_color = (0.05, 0.05, 0.05)
sc.render.film_transparent = False
sc.world = sc.world or bpy.data.worlds.new("World"); sc.world.color = (1, 1, 1)
sc.view_settings.view_transform = "Standard"
cd = bpy.data.cameras.new("FitCam"); cam = bpy.data.objects.new("FitCam", cd); sc.collection.objects.link(cam); sc.camera = cam
to_b = lambda v: Vector((-v[0], -v[2], v[1]))
def matches(n, toks): return any(n == t or n.endswith(" " + t) for t in toks)
for name, v in views.items():
    if (args and name not in args) or not v.get("cam"):
        continue
    img = bpy.data.images.load(os.path.join(REF, v["ref"])); W, H = img.size; bpy.data.images.remove(img)
    c = v["cam"]; rt, up, fv = (Vector(r) for r in c["R"]); k = c["k"]
    C = rt * ((W / 2 - c["c"][0]) / k) + up * ((c["c"][1] - H / 2) / k)
    cam.matrix_world = Matrix.Translation(to_b(C + fv * 1000.0) * 0.001) @ Matrix((to_b(rt), to_b(up), to_b(fv))).transposed().to_4x4()
    cd.type = "ORTHO"; cd.ortho_scale = max(W, H) / k * 0.001; cd.clip_start, cd.clip_end = 0.001, 10
    hid = []
    for o in bpy.data.objects:
        if o.type != "MESH":
            continue
        zs = [-(o.matrix_world @ Vector(q)).y * 1000 for q in o.bound_box]          # build z = -Blender y
        h = (matches(o.name, v.get("hide", ())) or (o.name in ("Ground", "Wing") or o.name.startswith("Body"))             # no manual view has the body
             or ("hide_zmin_below" in v and min(zs) < v["hide_zmin_below"])
             or ("hide_zmax_above" in v and max(zs) > v["hide_zmax_above"]))
        if h and not o.hide_render:
            o.hide_render = True; hid.append(o)
    sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = W, H, 100
    sc.render.filepath = os.path.join(HERE, "work", name + "_model.png")
    bpy.ops.render.render(write_still=True)
    for o in hid:
        o.hide_render = False
    print("RENDERED", name, W, H)
