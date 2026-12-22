"""Re-imports one exported file into an empty scene and checks it.

    blender -b --factory-startup -P check.py -- <file> <length in mm, tires included>
"""
import os
import sys

import bpy

IMPORTERS = {
    ".glb": lambda p: bpy.ops.import_scene.gltf(filepath=p),
    ".fbx": lambda p: bpy.ops.import_scene.fbx(filepath=p),
    ".usdc": lambda p: bpy.ops.wm.usd_import(filepath=p),
    ".usdz": lambda p: bpy.ops.wm.usd_import(filepath=p),
}

path = os.path.abspath(sys.argv[-2])
expectedLength = float(sys.argv[-1]) / 1000
extension = os.path.splitext(path)[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
IMPORTERS[extension](path)
bpy.context.view_layer.update()

meshes = [o for o in bpy.data.objects if o.type == 'MESH']
corners = [o.matrix_world @ v.co for o in meshes for v in o.data.vertices]
low, high = ([f(c[i] for c in corners) for i in range(3)] for f in (min, max))
size = [h - l for l, h in zip(low, high)]
wheel = next(o for o in bpy.data.objects if o.name.startswith("FrontWheel_L") and o.type != 'MESH')
used = [m for m in bpy.data.materials if m.users]
images = [i for i in bpy.data.images if i.size[0] and i.users]
livery = any(i.size[0] == 4096 for i in images)
problems = [text for bad, text in (
    (abs(size[1] - expectedLength) > 0.003, "wrong scale or axis"),
    (abs(low[2]) > 0.001, "not standing on the ground"),
    (wheel.matrix_world.translation.y > -0.14, "front does not face -Y, or the wheel pivot is lost"),
    (not livery, "livery texture missing"),
    (len(images) < 4, "textures missing"),
    (any(not o.data.uv_layers for o in meshes), "UVs missing"),
    (any(not o.data.materials for o in meshes), "materials missing"),
) if bad]
print(f"[check] {extension} {os.path.getsize(path) / 1e6:.1f} MB, {len(meshes)} meshes, "
      f"{sum(len(p.vertices) - 2 for o in meshes for p in o.data.polygons)} triangles, {len(used)} materials, "
      f"{len(images)} images, size {[round(s * 1000, 1) for s in size]} mm: {', '.join(problems) or 'OK'}")
