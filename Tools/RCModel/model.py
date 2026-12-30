"""Turns a car module and its shell into a scene, exports and renders."""
import os
import sys

import bpy

import geometry
import materials
import render
import seed
import weigh


def export(path):
    bpy.ops.export_scene.gltf(filepath=path + ".glb", export_format='GLB', export_yup=True, export_apply=True, use_visible=True)
    bpy.ops.export_scene.fbx(filepath=path + ".fbx", path_mode='COPY', embed_textures=True, mesh_smooth_type='EDGE',
                             object_types={'EMPTY', 'MESH'}, use_visible=True, apply_scale_options='FBX_SCALE_UNITS')
    bpy.ops.wm.usd_export(filepath=path + ".usdc", export_materials=True, generate_preview_surface=True,
                          export_textures_mode='NEW', relative_paths=True)
    bpy.ops.wm.usd_export(filepath=path + ".usdz", export_materials=True, generate_preview_surface=True,
                          export_textures_mode='NEW')


def build(car, shell, views):
    """Builds the car next to its own files. Options: [--render] [--views a,b] [--no-export] [--seed]
    or --weigh [--write] <setup files>: only prints the car's weight and centre of mass, and writes the latter in the files."""
    out = os.path.join(os.path.dirname(os.path.abspath(car.__file__)), "out")
    textures = os.path.join(out, "textures")
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.length_unit = 'MILLIMETERS'
    os.makedirs(textures, exist_ok=True)

    materials.create(textures, car.FINISHES)
    weighing = "--weigh" in args
    if not weighing:
        shell.paint(textures)
    car.build()
    with geometry.group("Body"):
        shell.build()
    if weighing:
        return weigh.run(car, [a for a in args if not a.startswith("--")], "--write" in args)

    root = bpy.data.objects.new(car.NAME.replace(".", "_"), None)
    root.empty_display_size = 0.05
    bpy.context.scene.collection.objects.link(root)
    geometry.build_objects(root, car.pivots())

    bpy.context.view_layer.update()
    meshes = [o for o in bpy.data.objects if o.type == 'MESH' and not o.hide_viewport]
    corners = [o.matrix_world @ v.co for o in meshes for v in o.data.vertices]
    size = [(max(c[i] for c in corners) - min(c[i] for c in corners)) * 1000 for i in range(3)]
    low = min(c.z for c in corners) * 1000
    triangles = sum(len(p.vertices) - 2 for o in meshes for p in o.data.polygons)
    print(f"[{car.NAME}] {len(meshes)} meshes, {triangles} triangles, "
          f"W {size[0]:.1f} L {size[1]:.1f} H {size[2]:.1f} mm, lowest point {low:.2f} mm")

    if "--no-export" not in args:
        export(os.path.join(out, car.NAME))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, car.NAME + ".blend"), compress=True)
    if "--render" in args:
        names = args[args.index("--views") + 1].split(",") if "--views" in args else None
        render.render_all(os.path.join(out, "renders"), views, names)
    if "--seed" in args:
        seed.export(car, out)
