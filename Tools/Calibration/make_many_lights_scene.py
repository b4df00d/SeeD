# Builds the "many_lights" calibration scene and saves it as a .blend.
#
#   blender -b -P make_many_lights_scene.py -- [out.blend]
#
# A hall with six alcoves on each side, each lit by its own small coloured lamps, and
# behind the back wall a sealed room holding most of the lights and of the power. What
# lights a surface is the few lamps of its alcove: a sampler that only knows the power
# and the distance of a light spends its samples on the sealed room, so the noise of
# this scene measures how well the lights are chosen.
#
# Half of the lamps are analytic lights, half emissive quads, each its own object. Walls
# are solid blocks: nothing leaks, whichever side of a face a renderer culls.
import bpy, sys, os, colorsys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_cornell_scene import (WHITE, add_camera, block, diffuse_material, save_scene, start_scene)

DEFAULT_OUT = os.path.join(HERE, "many_lights.blend")

HALL_WIDTH, HEIGHT = 8.0, 3.0             # m, interior; the hall opens on the camera at y = 0
ALCOVES = 6                               # per side
ALCOVE_DEPTH = 2.0                        # m along y, partition to partition
AISLE_HALF_WIDTH = 1.8
SEALED_DEPTH = 6.0
WALL = 0.1

QUAD_SIZE = 0.12                          # m, emissive quads
QUAD_STRENGTH = 20.0                      # Principled Emission Strength
QUADS_PER_ALCOVE = (4, 2)                 # x, y
POINT_WATTS = 4.0
POINT_RADIUS = 0.03
POINTS_PER_ALCOVE = 8
SEALED_QUADS = (20, 20)
SEALED_POINTS = (20, 20)
SEALED_GAIN = 2.25                        # strength of a sealed lamp over an alcove's: 9x the power for 4x the lamps

HALL_DEPTH = ALCOVES * ALCOVE_DEPTH


def group(obj, name):
    """Objects of a group share an id, and report together (render_reference.py)."""
    obj["calib_group"] = name
    return obj


def wall(name, group_name, index, x, y, z):
    """The block spanning the given (min, max) ranges."""
    size = tuple(hi - lo for lo, hi in (x, y, z))
    centre = tuple((lo + hi) / 2 for lo, hi in (x, y, z))
    return group(block(name, size, centre, 0.0, WHITE, index), group_name)


def lamp_mesh(name, colour, strength):
    """A horizontal quad emitting from both sides, shared by every lamp of a colour."""
    mat = diffuse_material("Mat_" + name, WHITE)
    b = mat.node_tree.nodes["Principled BSDF"]
    b.inputs["Emission Color"].default_value = (colour[0], colour[1], colour[2], 1.0)
    b.inputs["Emission Strength"].default_value = strength
    h = QUAD_SIZE / 2
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(-h, -h, 0), (-h, h, 0), (h, h, 0), (h, -h, 0)], [], [(0, 1, 2, 3)])
    mesh.materials.append(mat)
    return mesh


def spread(lo, hi, count):
    """count points evenly inside [lo, hi], half a step from both ends."""
    return [lo + (hi - lo) * (i + 0.5) / count for i in range(count)]


def add_quads(sc, mesh, index, xs, ys, z):
    for i, (x, y) in enumerate((x, y) for y in ys for x in xs):
        obj = group(bpy.data.objects.new("%s_Quad%d" % (mesh.name, i), mesh), "Lamps")
        obj.location = (x, y, z)
        obj.pass_index = index
        sc.collection.objects.link(obj)


def add_points(sc, name, colour, watts, xs, ys, z):
    for i, (x, y) in enumerate((x, y) for y in ys for x in xs):
        data = bpy.data.lights.new("%s_Point%d" % (name, i), type='POINT')
        data.energy = watts
        data.color = colour
        data.shadow_soft_size = POINT_RADIUS
        data.use_soft_falloff = False
        obj = bpy.data.objects.new(data.name, data)
        obj.location = (x, y, z)
        sc.collection.objects.link(obj)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    out = os.path.abspath(argv[0]) if argv else DEFAULT_OUT
    sc = start_scene()

    half = HALL_WIDTH / 2
    sealed_end = HALL_DEPTH + WALL + SEALED_DEPTH
    outer_x, outer_y = (-half - WALL, half + WALL), (0.0, sealed_end + WALL)
    wall("Floor",      "Floor",      1, outer_x, outer_y, (-WALL, 0.0))
    wall("Ceiling",    "Ceiling",    2, outer_x, outer_y, (HEIGHT, HEIGHT + WALL))
    wall("LeftWall",   "LeftWall",   3, (-half - WALL, -half), outer_y, (0.0, HEIGHT))
    wall("RightWall",  "RightWall",  4, (half, half + WALL), outer_y, (0.0, HEIGHT))
    wall("BackWall",   "BackWall",   5, (-half, half), (HALL_DEPTH, HALL_DEPTH + WALL), (0.0, HEIGHT))
    wall("SealedWall", "SealedWall", 6, (-half, half), (sealed_end, sealed_end + WALL), (0.0, HEIGHT))

    lamps = 7
    for side, sign in (("L", -1.0), ("R", 1.0)):
        x_range = tuple(sorted((sign * AISLE_HALF_WIDTH, sign * half)))
        for a in range(ALCOVES):
            name = "Alcove%s%d" % (side, a)
            y0, y1 = a * ALCOVE_DEPTH, (a + 1) * ALCOVE_DEPTH
            if a + 1 < ALCOVES: # the last alcove ends on the back wall
                index = 10 + a + (0 if sign < 0.0 else ALCOVES)
                wall("Partition%s%d" % (side, a), "Partition%s%d" % (side, a), index,
                     x_range, (y1 - WALL, y1), (0.0, HEIGHT))
            hue = (a * 2 + (sign > 0.0)) / (2.0 * ALCOVES)
            colour = colorsys.hsv_to_rgb(hue, 0.6, 1.0)
            ys = (y0, y1 - WALL)
            add_quads(sc, lamp_mesh(name, colour, QUAD_STRENGTH), lamps,
                      spread(*x_range, QUADS_PER_ALCOVE[0]), spread(*ys, QUADS_PER_ALCOVE[1]), HEIGHT - 0.3)
            add_points(sc, name, colour, POINT_WATTS, spread(*x_range, POINTS_PER_ALCOVE // 2), spread(*ys, 2), 0.5)

    sealed_y = (HALL_DEPTH + WALL, sealed_end)
    add_quads(sc, lamp_mesh("Sealed", (1.0, 1.0, 1.0), QUAD_STRENGTH * SEALED_GAIN), lamps,
              spread(-half, half, SEALED_QUADS[0]), spread(*sealed_y, SEALED_QUADS[1]), HEIGHT - 0.3)
    add_points(sc, "Sealed", (1.0, 1.0, 1.0), POINT_WATTS * SEALED_GAIN,
               spread(-half, half, SEALED_POINTS[0]), spread(*sealed_y, SEALED_POINTS[1]), 0.5)

    block("NearBlock", (0.6, 0.6, 1.0), (-0.6, 3.0, 0.5), 20.0, WHITE, 8)
    block("FarBlock", (0.6, 0.6, 1.6), (0.7, 7.0, 0.8), -18.0, WHITE, 9)

    add_camera(sc, (0.0, -2.0, 1.8), -4.0)
    save_scene(sc, out)


if __name__ == "__main__":
    main()
