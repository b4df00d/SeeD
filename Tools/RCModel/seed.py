"""A car as SeeD's Cars window loads it: a glTF whose nodes carry the part names of RCBuggyPartName
(SeeD/src/RCBuggy.h), and a setup file with the hardpoints the model is built on."""
import math
import os

import bpy
from mathutils import Matrix, Vector

NODES = {
    "FrontWheel": "Front {} Wheel", "FrontArm": "Front {} Lower Arm", "FrontHub": "Front {} Caster Block",
    "FrontKnuckle": "Front {} Steering Block", "FrontCamberLink": "Front {} Camber Link",
    "SteeringLink": "Front {} Steering Link", "Bellcrank": "Front {} Bellcrank", "FrontShock": "Front {} Shock Body",
    "RearWheel": "Rear {} Wheel", "RearArm": "Rear {} Lower Arm", "RearHub": "Rear {} Hub Carrier",
    "RearCamberLink": "Rear {} Camber Link", "RearShock": "Rear {} Shock Body",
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
        "rearAxle": "rearWheelCenter", "frontBellcrankAxis": "frontBellcrankPivot"}


def write_setup(car, folder):
    """SeeD's frame is x = right, y = up, z = forward, metres; hardpoints are the right side's."""
    with open(os.path.join(os.path.dirname(os.path.abspath(car.__file__)), "sheet.rcsetup")) as f:
        header, sheet = f.read().split("\n\n", 1)
    lines = [header, f"# visual: Source\\RC\\{car.NAME}\\{car.NAME}.gltf", "", sheet.rstrip(),
             f"chassisBottom = {car.RIDE_HEIGHT / 1000:g}",
             f"wheelRadiusFront = {car.FRONT_TIRE_R / 1000:g}", f"wheelWidthFront = {car.FRONT_TIRE_W / 1000:g}",
             f"wheelRadiusRear = {car.REAR_TIRE_R / 1000:g}", f"wheelWidthRear = {car.REAR_TIRE_W / 1000:g}"]
    for key, p in car.hardpoints().items():
        x, y, z = p.normalized() if key in AXES else p / 1000
        lines.append(f"{key} = {x:.7g} {z:.7g} {-y:.7g}")
    with open(os.path.join(folder, car.NAME + ".rcsetup"), "w") as f:
        f.write("\n".join(lines) + "\n")


def new_empty(name, location=(0, 0, 0)):
    empty = bpy.data.objects.new(name, None)
    empty.location = location
    bpy.context.scene.collection.objects.link(empty)
    return empty


def regroup(shockInverted):
    """One joined mesh per SeeD part, in place, under an empty of that part's name."""
    nodes = {}
    for obj in [o for o in bpy.data.objects if o.type == 'MESH']:
        nodes.setdefault(node_name(obj, shockInverted), []).append(obj)
    for obj in [o for members in nodes.values() for o in members]:
        world = obj.matrix_world.copy()
        obj.parent = None
        obj.data.transform(world)
        obj.matrix_world = Matrix.Identity(4)
    for empty in [o for o in bpy.data.objects if o.type == 'EMPTY']:
        bpy.data.objects.remove(empty)
    for name, members in nodes.items():
        with bpy.context.temp_override(active_object=members[0], object=members[0], selected_editable_objects=members):
            bpy.ops.object.join()
        members[0].name = members[0].data.name = name + " mesh"
        members[0].parent = new_empty(name)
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
                              export_yup=True, export_tangents=False)
    write_setup(car, folder)
    print(f"[{car.NAME}] SeeD: {len(nodes)} part nodes, {len(points)} hardpoints in {folder}")
