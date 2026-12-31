# Scanned props (Quixel Megascans): converted once from their archives, then used by name like the modelled ones.
#
#   "<Blender>\blender.exe" -b --factory-startup -P Tools\Neighbourhood\scans.py -- <folder of the .zip files>
#
# They go to Scans, which git ignores: their licence lets us use them, not hand them out. Without them, build.py uses the
# shapes of props.py instead.
import os, shutil, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SCANS = os.path.join(HERE, "Scans")

SOURCES = {                                 # name -> (archive, mesh, size of its textures)
    "rocks_medium": ("nordic_forest_cluster_medium_xisgcic_high", "xisgcic", 2048), "rocks_small": ("nordic_forest_cluster_rock_small_xjijdiz_high", "xjijdiz", 2048),
    **{name: ("roadside_construction_low", mesh, 1024) for name, mesh in {
        "drum": "viysfij", "folding_barricade": "vgkxdhk", "tall_cone": "vgkxcf3", "jersey_barrier": "tlwtahufa", "rubble": "tgdtfg0da", "cable_reel": "uldhdhdva",
        "wheelbarrow": "xf3qdjy", "cement_bags": "xgxhfg0", "toolbox": "vhvpado", "warning_lamp": "vgledic", "rubble_bucket": "xjhteio"}.items()}}


def path(name, end):
    return os.path.join(SCANS, name + end)


def names():
    return [name for name in SOURCES if os.path.exists(path(name, ".npz"))]


def materials():
    """The rocks were scanned wet, in a dark forest: here they are dry."""
    return {"scan_" + name: dict(map="scan_" + name, bump="scan_" + name, rough=float(np.load(path(name, ".npz"))["rough"]), color=[2.1 if name.startswith("rocks_") else 1.0] * 3) for name in names()}


def copy_textures(folder):
    for name in names():
        for end in (".png", "_n.png"):
            shutil.copyfile(path(name, end), os.path.join(folder, "scan_" + name + end))


def model(name):
    """In metres, standing on its origin."""
    from gltf import Mesh
    m, data = Mesh("scan_" + name), np.load(path(name, ".npz"))
    m.parts["scan_" + name] = [list(data[key]) for key in ("positions", "normals", "tangents", "uvs", "indices")]
    return m


def scanned(name, otherwise=None, *args):
    """The scan if it was converted. If not, what is modelled in its place, if anything."""
    from world import shared
    if name in names():
        return shared(lambda _: model(name), "scan_" + name)
    return otherwise and shared(otherwise, *args)


# ---------------------------------------------------------------- the conversion, in Blender

def convert(name, folder):
    import bpy, tempfile, zipfile
    archive, wanted, size = SOURCES[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    with tempfile.TemporaryDirectory() as temp, zipfile.ZipFile(os.path.join(folder, archive + ".zip")) as files:
        inside = [f for f in files.namelist() if wanted.lower() in f.lower()]
        find = lambda *ends: files.extract(next(f for f in inside if f.lower().endswith(ends)), temp)
        bpy.ops.import_scene.fbx(filepath=find(".fbx"))
        mesh = joined([o for o in bpy.data.objects if o.type == "MESH"])
        rough = pixels(find("roughness.jpg"), 64)[..., 0].mean()
        np.savez_compressed(path(name, ".npz"), rough=rough, **vertices(mesh))
        for end, source in ((".png", "basecolor.jpg"), ("_n.png", "normal.jpg")):
            write(find(source), size, path(name, end))
    print("CONVERTED %-18s roughness %.2f" % (name, rough))


def joined(objects):
    import bpy
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    if len(objects) > 1:
        bpy.ops.object.join()
    bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return bpy.context.view_layer.objects.active.data


def vertices(mesh):
    """One vertex per corner that differs. Blender's Z up to Y up, V downwards."""
    mesh.calc_tangents()
    mesh.calc_loop_triangles()
    read = lambda items, field, n, kind=np.float32: (lambda a: (items.foreach_get(field, a), a.reshape(-1, n))[1])(np.zeros(len(items) * n, kind))
    corner = read(mesh.loops, "vertex_index", 1, np.int32)[:, 0]
    turn = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1)
    position = turn(read(mesh.vertices, "co", 3))[corner]
    position -= [(position[:, 0].min() + position[:, 0].max()) / 2, position[:, 1].min(), (position[:, 2].min() + position[:, 2].max()) / 2]
    uv = read(mesh.uv_layers.active.data, "uv", 2)
    tangent = np.hstack([turn(read(mesh.loops, "tangent", 3)), read(mesh.loops, "bitangent_sign", 1)])
    rows = np.hstack([position, turn(read(mesh.loops, "normal", 3)), tangent, uv[:, :1], 1 - uv[:, 1:]])
    unique, index = np.unique(np.round(rows, 5), axis=0, return_inverse=True)
    triangles = read(mesh.loop_triangles, "loops", 3, np.int32)
    return dict(positions=unique[:, :3], normals=unique[:, 3:6], tangents=unique[:, 6:10], uvs=unique[:, 10:], indices=index.ravel()[triangles].ravel())


def load(file, size):
    import bpy
    image = bpy.data.images.load(file)
    image.colorspace_settings.name = "Non-Color"        # kept as they are
    if image.size[0] > size:
        image.scale(size, size * image.size[1] // image.size[0])
    return image


def pixels(file, size):
    image = load(file, size)
    return np.array(image.pixels[:]).reshape(image.size[1], image.size[0], 4)


def write(file, size, target):
    image = load(file, size)
    image.filepath_raw, image.file_format = target, "PNG"
    image.save()


if __name__ == "__main__":
    os.makedirs(SCANS, exist_ok=True)
    for each in SOURCES:
        convert(each, sys.argv[sys.argv.index("--") + 1])
