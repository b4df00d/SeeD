"""Studio renders, framed like the manufacturer's photos so both can be compared."""
import math
import os

import bpy
from mathutils import Vector

from geometry import DETAILED


def _area(name, location, target, size, power):
    light = bpy.data.lights.new(name, 'AREA')
    light.size = size
    light.energy = power
    obj = bpy.data.objects.new(name, light)
    obj.location = location
    obj.rotation_euler = (Vector(target) - Vector(location)).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.scene.collection.objects.link(obj)


def _studio():
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    preferences = bpy.context.preferences.addons['cycles'].preferences
    for backend in ('OPTIX', 'CUDA'):
        try:
            preferences.compute_device_type = backend
            preferences.get_devices()
            for d in preferences.devices:
                d.use = d.type != 'CPU'
            scene.cycles.device = 'GPU'
            break
        except TypeError:
            continue
    scene.cycles.samples = 160
    scene.cycles.use_denoising = True
    scene.cycles.transparent_max_bounces = 16
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.exposure = -0.15
    world = bpy.data.worlds.new("Studio")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.42
    scene.world = world
    _area("Key", (0.9, -0.9, 1.3), (0, 0, 0), 0.9, 26)
    _area("Fill", (-1.2, -0.3, 0.8), (0, 0, 0), 1.0, 9)
    _area("Rim", (0.2, 1.3, 1.0), (0, 0, 0), 0.8, 16)
    mesh = bpy.data.meshes.new("Floor")
    mesh.from_pydata([(-9, -9, 0), (9, -9, 0), (9, 9, 0), (-9, 9, 0)], [], [(0, 1, 2, 3)])
    floor = bpy.data.objects.new("Floor", mesh)
    material = bpy.data.materials.new("Floor")
    material.use_nodes = True
    bsdf = material.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (0.8, 0.8, 0.8, 1)
    bsdf.inputs["Roughness"].default_value = 0.6
    mesh.materials.append(material)
    scene.collection.objects.link(floor)


def render_all(folder, views, names=None):
    """views: name -> (camera position mm, target mm, focal length mm, (width, height), hidden groups)"""
    os.makedirs(folder, exist_ok=True)
    _studio()
    scene = bpy.context.scene
    camera = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    camera.data.clip_start = 0.01
    scene.collection.objects.link(camera)
    scene.camera = camera
    for name, (position, target, lens, size, hidden) in views.items():
        if names and name not in names:
            continue
        for obj in bpy.data.objects:
            if obj.type == 'MESH':
                replaced = obj.name + DETAILED in bpy.data.objects
                obj.hide_render = replaced or any(h in obj.name.split("_")[0] for h in hidden)
        position, target = Vector(position) * 0.001, Vector(target) * 0.001
        camera.location = position
        camera.rotation_euler = (target - position).to_track_quat('-Z', 'Y').to_euler()
        camera.data.lens = lens
        scene.render.resolution_x, scene.render.resolution_y = size
        scene.render.filepath = os.path.join(folder, name + ".png")
        bpy.ops.render.render(write_still=True)
