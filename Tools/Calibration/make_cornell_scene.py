# Builds the "cornell" calibration scene and saves it as a .blend.
#
#   blender -b -P make_cornell_scene.py -- [--panel] [out.blend]
#
# A room-sized Cornell box lit only by a household bulb, so the full entry is
# dominated by interreflection rather than by the sky. With --panel the bulb is
# replaced by an emissive ceiling panel (cornell_panel.blend): the same room lit
# through SeeD's emissive triangles instead of an analytic light. Same material rules as
# make_falloff_scene.py (metallic 0, roughness 1, IOR 1.5, GGX, Lambertian
# diffuse) so the two renderers can agree.
#
# The front wall is left out for the camera; the world stays black, so light
# leaving through the opening is simply lost on both sides.
import bpy, sys, math, os

RES_X, RES_Y = 1280, 720
CAMERA_FOV = 45.0                         # degrees, vertical

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, "cornell.blend")
DEFAULT_PANEL_OUT = os.path.join(HERE, "cornell_panel.blend")

WIDTH, DEPTH, HEIGHT = 4.4, 3.5, 2.5      # m, interior (16:9 opening); the opening is at y = 0
BULB_LUMENS = 1600.0                      # a common 100 W-equivalent household bulb
BULB_WATTS = BULB_LUMENS / 683.0          # Blender / glTF SPEC convention (render_reference.WATTS_TO_LUMENS)
BULB_RADIUS = 0.03
BULB_DROP = 0.4                           # below the ceiling
PANEL_SIZE = (1.2, 0.6)                   # m, centred under the ceiling
PANEL_DROP = 0.3                          # below the ceiling: its back face lights the ceiling
PANEL_STRENGTH = 5.0                      # Principled Emission Strength, white

WHITE = (0.75, 0.75, 0.75)
RED = (0.63, 0.065, 0.05)
GREEN = (0.14, 0.45, 0.091)


def diffuse_material(name, rgb):
    """Same as make_falloff_scene.py's (not imported: that script builds its scene on import)."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    b = mat.node_tree.nodes["Principled BSDF"]
    b.distribution = 'GGX'
    b.inputs["Base Color"].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
    b.inputs["Metallic"].default_value = 0.0
    b.inputs["Roughness"].default_value = 1.0
    b.inputs["Diffuse Roughness"].default_value = 0.0
    b.inputs["IOR"].default_value = 1.5
    b.inputs["Specular IOR Level"].default_value = 0.5
    b.inputs["Emission Strength"].default_value = 0.0
    return mat


def quad(name, verts, rgb, index):
    """A single-sided wall; verts counter-clockwise seen from inside the room."""
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], [(0, 1, 2, 3)])
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(diffuse_material("Mat_" + name, rgb))
    obj.pass_index = index
    return obj


def emissive_quad(name, verts, strength, index):
    """A white diffuse quad that also emits, from both sides as Cycles' mesh emission does."""
    obj = quad(name, verts, WHITE, index)
    b = obj.data.materials[0].node_tree.nodes["Principled BSDF"]
    b.inputs["Emission Color"].default_value = (1.0, 1.0, 1.0, 1.0)
    b.inputs["Emission Strength"].default_value = strength
    return obj


def block(name, size, location, yaw_deg, rgb, index):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=location)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = size
    obj.rotation_euler = (0.0, 0.0, math.radians(yaw_deg))
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(diffuse_material("Mat_" + name, rgb))
    obj.pass_index = index
    return obj


def start_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 1.0
    sc.render.engine = 'CYCLES'
    sc.render.resolution_x = RES_X
    sc.render.resolution_y = RES_Y
    sc.render.resolution_percentage = 100
    return sc


def add_camera(sc, location, pitch_deg):
    """A 45 degree camera facing +Y, pitched up from the horizontal."""
    data = bpy.data.cameras.new("CalibCam")
    data.sensor_fit = 'VERTICAL'
    data.angle_y = math.radians(CAMERA_FOV)
    data.clip_start = 0.02
    data.clip_end = 100.0
    cam = bpy.data.objects.new("CalibCam", data)
    sc.collection.objects.link(cam)
    cam.location = location
    cam.rotation_euler = (math.radians(90.0 + pitch_deg), 0.0, 0.0)
    sc.camera = cam


def save_scene(sc, out):
    """In a black world, whose light all comes from the scene."""
    world = bpy.data.worlds.new("CalibWorld")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0, 0, 0, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.0
    sc.world = world

    os.makedirs(os.path.dirname(out), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=out)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    panel = "--panel" in argv
    argv = [a for a in argv if not a.startswith("--")]
    out = os.path.abspath(argv[0]) if argv else (DEFAULT_PANEL_OUT if panel else DEFAULT_OUT)

    sc = start_scene()

    x0, x1, y1, z1 = -WIDTH / 2, WIDTH / 2, DEPTH, HEIGHT
    quad("Floor",     [(x0, 0, 0), (x1, 0, 0), (x1, y1, 0), (x0, y1, 0)], WHITE, 1)
    quad("Ceiling",   [(x0, 0, z1), (x0, y1, z1), (x1, y1, z1), (x1, 0, z1)], WHITE, 2)
    quad("BackWall",  [(x0, y1, 0), (x1, y1, 0), (x1, y1, z1), (x0, y1, z1)], WHITE, 3)
    quad("LeftWall",  [(x0, 0, 0), (x0, y1, 0), (x0, y1, z1), (x0, 0, z1)], RED, 4)
    quad("RightWall", [(x1, 0, 0), (x1, 0, z1), (x1, y1, z1), (x1, y1, 0)], GREEN, 5)

    # Flat faces on purpose: they score per face without the open curved-geometry question
    block("TallBlock",  (0.8, 0.8, 1.5), (-0.9, 2.4, 0.75), 20.0, WHITE, 6)
    block("ShortBlock", (0.8, 0.8, 0.8), (1.0, 1.6, 0.4), -18.0, WHITE, 7)

    if panel:
        px, py, pz, cy = PANEL_SIZE[0] / 2, PANEL_SIZE[1] / 2, HEIGHT - PANEL_DROP, DEPTH * 0.5
        emissive_quad("LightPanel", [(-px, cy - py, pz), (-px, cy + py, pz), (px, cy + py, pz), (px, cy - py, pz)],
                      PANEL_STRENGTH, 8)
    else:
        bulb_data = bpy.data.lights.new("Bulb", type='POINT')
        bulb_data.energy = BULB_WATTS
        bulb_data.shadow_soft_size = BULB_RADIUS
        bulb_data.use_soft_falloff = False
        bulb = bpy.data.objects.new("Bulb", bulb_data)
        sc.collection.objects.link(bulb)
        bulb.location = (0.0, DEPTH * 0.5, HEIGHT - BULB_DROP)

    # Outside the opening, far enough back that the opening just fills the frame (classic Cornell view)
    distance = (HEIGHT * 0.5) / math.tan(math.radians(CAMERA_FOV) * 0.5) * 1.04
    add_camera(sc, (0.0, -distance, HEIGHT * 0.5), 0.0)
    save_scene(sc, out)


if __name__ == "__main__":
    main()
