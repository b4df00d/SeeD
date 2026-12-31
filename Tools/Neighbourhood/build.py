# Generates Cricket Hollow: an American neighbourhood on a hill at sunset, raced by 1/10 RC cars.
#
#   "<Blender>\<version>\python\bin\python.exe" Tools\Neighbourhood\build.py
#
# Any Python with numpy does; the one inside Blender has it. Always the same output, in Source\CricketHollow.
import argparse, math, multiprocessing, os
import clutter, cracks, layout, park, paving, pool, racing, road, sale, town, yards
from materials import GROUND_HAZE, write_textures
from world import eased, scene, unseen

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Source", "CricketHollow")
SUN_HEIGHT, SUN_FROM = 16.0, 20.0           # degrees above the horizon, and from +X towards -Z: along the straights, a little across

SUNSET = {                                  # RenderSettingsVolume: the bit that overrides a setting, the setting
    0: "fogScattering = 0.0025 0.0022 0.0018", 5: "noiseThresholdLow = -1", 6: "noiseThresholdHigh = -0.5", 8: "expoMul = 2.3", 16: "tonemapper = 2",
    21: "mieScattering = 0.018 0.021 0.024", 27: "fogAnisotropy = 0.7", 28: "fogHeight = 8", 29: "fogDensity = 1", 30: "skyLuminanceFactor = 2.4 1.7 2.05"}

HAZE = ["color = 1 0.95 0.88", "density = 0.25", "height = 0.1", "anisotropy = 0.7", "wind = 0.15 0 0.08", "noiseFrequency = 0.35", "noiseThresholdLow = 0.2", "noiseThresholdHigh = 0.9", "upThreshold = 0.5", "resolution = 1024", "blurRadius = 1"]     # over the lawns and the gravel


def light():
    h, a = math.radians(SUN_HEIGHT), math.radians(SUN_FROM)
    scene.sun((-math.cos(h) * math.cos(a), -math.sin(h), math.cos(h) * math.sin(a)), 16.0, [1.0, 0.74, 0.45])
    overrides = sum(1 << bit for bit in SUNSET)
    scene.node(scene.nodes[0]["children"], "Ground haze", "[HazeLayer]\nlayer = %d\n%s" % (GROUND_HAZE, "\n".join(HAZE)))
    scene.node(scene.nodes[0]["children"], "Sunset", "[RenderSettingsVolume]\nshape = 2\noverrides = %d\n%s" % (overrides, "\n".join(SUNSET.values())))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-textures", action="store_true", help="keep the textures already there")
    options = parser.parse_args()
    textures = multiprocessing.Process(target=write_textures, args=(OUT,))
    if not options.no_textures:
        textures.start()
    layout.report()
    plots = sale.plots = yards.plan()
    for plot in plots:
        yards.build(plot)
    road.lower_kerbs_of_lanes()
    racing.jumps()
    town.avenue()
    park.trees()
    yards.walls()
    yards.raced_garden()
    yards.horseshoe_drive()
    pool.build()
    yards.rockery()
    park.build()
    road.street_mesh()
    racing.lap()
    racing.roadworks()
    sale.on_the_road()
    sale.along_the_drive()
    sale.ways()
    racing.signs()
    racing.chicane()
    racing.cones()
    racing.toys()
    racing.balls()
    town.left_out()
    town.verge()
    town.wires()
    town.woods()
    racing.leaves(town.trees + yards.TREES)
    yards.litter(town.trees + yards.TREES)
    clutter.gutters()
    clutter.stains()
    clutter.weeds(town.trees + yards.TREES)
    clutter.junctions()
    clutter.lanes()
    clutter.driveways()
    paving.brick_edging(yards.front_paths)
    scene.spread("Foliage", cracks.lining)
    clutter.doorsteps(plots, yards.around)
    clutter.animals()
    scene.spread("Foliage", cracks.cut(yards.drives))
    unseen.add("Colliders", eased)
    paving.wheels()
    yards.lawn()
    yards.bare_ground(town.trees + yards.TREES + park.TREES)
    yards.grass()
    light()
    scene.write(OUT)
    unseen.write(OUT)
    if not options.no_textures:
        textures.join()
        if textures.exitcode:
            raise SystemExit("the textures failed, see above")
    print("%d objects, %d meshes, %.1f M triangles placed, %.0f MB" % (len(scene.nodes), len(scene.meshes), scene.triangles / 1e6, len(scene.bin) / 1e6))


if __name__ == "__main__":
    main()
