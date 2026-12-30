"""A car as SeeD's Cars window loads it: a glTF whose nodes carry the part names of RCBuggyPartName
(SeeD/src/RCBuggy.h), and a setup file with the hardpoints the model is built on."""
import math
import os

import bpy
from mathutils import Matrix, Vector

from geometry import DETAILED

NODES = {
    "FrontWheel": "Front {} Wheel", "FrontArm": "Front {} Lower Arm", "FrontHub": "Front {} Caster Block",
    "FrontKnuckle": "Front {} Steering Block", "FrontCamberLink": "Front {} Camber Link",
    "SteeringLink": "Front {} Steering Link", "Bellcrank": "Front {} Bellcrank", "FrontShock": "Front {} Shock Body",
    "RearWheel": "Rear {} Wheel", "RearArm": "Rear {} Lower Arm", "RearHub": "Rear {} Hub Carrier",
    "RearCamberLink": "Rear {} Camber Link", "RearShock": "Rear {} Shock Body",
    "FrontRocker": "Front {} Rocker", "FrontPushrod": "Front {} Pushrod",
    "RearRocker": "Rear {} Rocker", "RearPushrod": "Rear {} Pushrod",
}
PART_NODES = {("FrontKnuckle", "DriveShaft"): "Front {} Driveshaft", ("RearHub", "DriveShaft"): "Rear {} Driveshaft"}
SHAFT_PARTS = ("Shaft", "Eyelet", "EyeletPin", "SpringCup", "Limiter")


def node_name(obj, shockInverted):
    """SeeD's shock body hangs from the top eyelet, its shaft rides the bottom one."""
    group, _, side = obj.parent.name.rpartition("_")
    part = obj.name[len(obj.parent.name) + 1:]
    name = PART_NODES.get((group, part)) or NODES.get(group)
    if group in shockInverted and (part in SHAFT_PARTS) != shockInverted[group]:
        name = name.replace("Body", "Shaft")
    return name.format({"L": "Left", "R": "Right"}[side]) if name else "Chassis"


AXES = {"frontLowerAxis": "frontLowerInner", "rearLowerAxis": "rearLowerInner", "frontAxle": "frontWheelCenter",
        "rearAxle": "rearWheelCenter", "frontBellcrankAxis": "frontBellcrankPivot",
        "frontRockerAxis": "frontRockerPivot", "rearRockerAxis": "rearRockerPivot"}
NO_ROCKER = {"frontRockerAxis": Vector(), "rearRockerAxis": Vector()}  # what a car without rockers loads


def write_setup(car, folder):
    """SeeD's frame is x = right, y = up, z = forward, metres; hardpoints are the right side's."""
    with open(os.path.join(os.path.dirname(os.path.abspath(car.__file__)), "sheet.rcsetup")) as f:
        header, sheet = f.read().split("\n\n", 1)
    lines = [header, f"# visual: Source\\RC\\{car.NAME}\\{car.NAME}.gltf", "", sheet.rstrip(),
             f"chassisBottom = {car.RIDE_HEIGHT / 1000:g}",
             f"wheelRadiusFront = {car.FRONT_TIRE_R / 1000:g}", f"wheelWidthFront = {car.FRONT_TIRE_W / 1000:g}",
             f"wheelRadiusRear = {car.REAR_TIRE_R / 1000:g}", f"wheelWidthRear = {car.REAR_TIRE_W / 1000:g}"]
    for key, p in (NO_ROCKER | car.hardpoints()).items():
        x, y, z = p.normalized() if key in AXES else p / 1000
        lines.append(f"{key} = {x:.7g} {z:.7g} {-y:.7g}")
    with open(os.path.join(folder, car.NAME + ".rcsetup"), "w") as f:
        f.write("\n".join(lines) + "\n")


def new_empty(name, location=(0, 0, 0)):
    empty = bpy.data.objects.new(name, None)
    empty.location = location
    bpy.context.scene.collection.objects.link(empty)
    return empty


def version(obj):
    """SeeD swaps the light and detailed versions of a wheel, by the names of their meshes."""
    if obj.name.endswith(DETAILED):
        return " Detailed"
    return " Light" if obj.name + DETAILED in bpy.data.objects else ""


def regroup(shockInverted):
    """One joined mesh per SeeD part (and version of it), in place, under an empty of that part's name."""
    meshes = {}
    for obj in [o for o in bpy.data.objects if o.type == 'MESH']:
        meshes.setdefault((node_name(obj, shockInverted), version(obj)), []).append(obj)
    objects = [o for members in meshes.values() for o in members]
    for obj in objects:
        obj.hide_viewport = False
    bpy.context.view_layer.update()  # hidden objects have no up to date matrix_world
    for obj in objects:
        world = obj.matrix_world.copy()
        obj.parent = None
        obj.data.transform(world)
        obj.matrix_world = Matrix.Identity(4)
    for empty in [o for o in bpy.data.objects if o.type == 'EMPTY']:
        bpy.data.objects.remove(empty)
    nodes = {name: new_empty(name) for name in dict.fromkeys(name for name, _ in meshes)}
    for (name, suffix), members in meshes.items():
        with bpy.context.temp_override(active_object=members[0], object=members[0], selected_editable_objects=members):
            bpy.ops.object.join()
        members[0].name = members[0].data.name = name + suffix + " mesh"
        members[0].parent = nodes[name]
        members[0].modifiers.new("Triangulate", "TRIANGULATE").min_vertices = 5  # tangents need triangles or quads
    return nodes


def export(car, out):
    folder = os.path.join(out, "seed")
    os.makedirs(folder, exist_ok=True)
    nodes = regroup(car.SHOCK_INVERTED)
    points = car.hardpoints()
    for key, p in points.items():
        if key in AXES:  # marked by a point 10 mm along the axis
            p = points[AXES[key]] + p.normalized() * 10
        new_empty(f"HP {key} R", (-p.x / 1000, p.y / 1000, p.z / 1000))
    # SeeD has no alpha blending: the clear wing is a thin transmissive sheet there.
    lexan = bpy.data.materials["LexanClear"].node_tree.nodes["Principled BSDF"].inputs
    lexan["Alpha"].default_value = 1
    lexan["Transmission Weight"].default_value = 1
    bpy.ops.export_scene.gltf(filepath=os.path.join(folder, car.NAME + ".gltf"), export_format='GLTF_SEPARATE',
                              export_yup=True, export_apply=True, export_tangents=True)
    write_setup(car, folder)
    print(f"[{car.NAME}] SeeD: {len(nodes)} part nodes, {len(points)} hardpoints in {folder}")
