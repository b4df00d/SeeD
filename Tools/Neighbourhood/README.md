# Cricket Hollow

An American neighbourhood on a hill, at sunset, raced by 1/10 RC cars (30-40 km/h).
An original track, drawn from photos of real places: they are in `References/`, with their authors and
licences in `CREDITS.md`.

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\5.3\python\bin\python.exe" .\Tools\Neighbourhood\build.py   # the scene; any Python with numpy
.\Tools\Neighbourhood\run.ps1 -Views car,garden                                                                # out\<view>.png, all the views without -Views
```

After a build, delete the `Cache` of this folder: `neighbourhood.seedproj` would keep the previous meshes.

To drive: open any project in SeeD, press Play, then Main menu > Street level. It clears the
world, loads the scene with its colliders, puts the project's RC10B7.1 (the bare chassis when there is
none) behind the starting line and plays. `SeeD.exe <project> -cricketHollow` does the same from the command line.
The import is done once per build: after it the scene comes back from two `.seed` files in the project's `Generated` folder.
`neighbourhood.seedproj` opens the scene alone.

The reset button puts the car back on its wheels where it stands (`resetInPlace` of the `StartLine`).

## The lap

One lap of 455 m on a hill, 6 m from the lowest point to the highest: 60 s for a clean one. `layout.py`
prints the length, the ideal time and the slopes when run, and `map.py` draws the plan.

1. **Start**, then a slalom between rows of cones that leave open only the side of the line.
2. **Climb**, with a car trailer at the kerb to jump from, then a hairpin around a small park and
   pallets on the way up. The footpath through the park is a short cut of some 3 s, over a humped bridge. It
   has the same checkpoints as the street it cuts, so either way counts; a car reset there goes back to the street.
3. **Pool jump**: the street is closed for works, the only way on is through a front garden and over
   the paddling pool, on a level wooden deck. A checkpoint stands above the water.
4. **Down the hill** over a skateboard kicker.
5. **Garden**: the street ends, a wide gravel path crosses a garden with a sandbox to jump or to go around and a club ramp,
   and brings the cars back to the street.
6. **Last straight**: over plywood on bricks to the finish line.

There is a checkpoint every 10 m. `racing.py` also writes the racing line and its jumps (`COURSE` in `layout.py`) as
`RacingPoint` nodes: that is what the AI drivers follow, as there is no Track here.

On the ground, all in children's chalk (`chalk.py`): lines at the borders, arrows, chevrons before the
corners, SLOW and JUMP before what they announce, and a few drawings. Red and white kerbs and chevron
boards mark the corners.

## Colliders

Street level makes them, from two scenes:

- `CricketHollow.gltf`: what is under `Solid` is hit as it is seen (lawns, houses, cars). `Foliage` (grass, asphalt, kerbs,
  leaves, trunks, chalk, wires, water) is only seen, and so is `Detail`, whose stand-ins are in the other scene.
- `CricketHollowColliders.gltf`, never drawn: the road, its kerbs and sidewalks without their cracks, jumps, cones, rocks,
  driveways and paths without steps, their edges sunk in the ground (`colliders.py`).
- `Loose`: balls, cones and toys are dynamic bodies, asleep until something touches them.
- Leaves carry a `Leaf` component (`Leaves.h`): the wake of a car lifts them, and some fall from the trees.

The ground is built twice: a detailed one to see, a smoother one to drive on. How much of the roughness of gravel, broken
concrete and cracks the tires feel is one setting, `FELT` in `layout.py`: 8 mm, never more than 10. Tree roots are not
roughness but relief: they are hit at their real height, with sides a car can roll over.

Cracks, joints and potholes are geometry (`cracks.py`). They are opened first, each with its walls, and then `cracks.cut`
takes them out of every mesh that lies there: asphalt, slabs, driveways, chalk. The wheels feel none of it but the potholes,
a dip of a centimetre. What spills over an edge (earth, sand, gravel) is a `paving.lip`.

A node's components are written as in a .seed file, in its `seed_components` extra.
What lies paper-thin on the ground (chalk, paint, stains, tyre marks, earth) is a `decal` in `materials.py`: drawn, but left out
of ray tracing and of the micromap bake, through the `seed_no_ray_tracing` extra of the root node.
What glows (`glow` in `materials.py`) is geometry of its own in one even colour, never a texture: see `lit_pane` in `houses.py`.

`python bumps.py` profiles the ground along the lines cars take and lists every step a tire would hit. The kerbs
are meant to be there; the ways over them are the lowered kerbs and the small ramps (`KERB_RAMPS` in `layout.py`).

`python slopes.py` lists the driveways, paths, sidewalks and lanes that are steeper, more tilted or more kinked than one
would build them. `python grounding.py 4` lists the objects that float or sink by more than 4 cm.

`python polycount.py` lists the heaviest meshes and what stands around the car every 20 m. What costs frame time is the
number of objects and the size of the meshes more than triangles: grass patches have one material, and what covers the
whole neighbourhood goes through `Scene.spread`, which cuts it in 20 m pieces that can be culled. A small thing repeated in one place is stamped
in a mesh (`Mesh.stamp`) instead of being one more object.

## Files

| file | content |
|---|---|
| `layout.py`, `map.py` | the lap, the racing line, `LANES` (what is driven off the street), the jumps, the height of the ground; its plan |
| `build.py` | the order everything is placed in, the light |
| `world.py` | the scene being built: free ground, how to put things on it |
| `road.py` | the street, its kerbs and its paint |
| `racing.py` | gates, jumps, boards, balloons, cones, balls, toys, leaves |
| `cracks.py` | cracks, joints, tar, potholes, and the holes they leave in what lies above |
| `roots.py`, `paving.py` | the roots and what they lift; sidewalk, aprons, driveways, what spills over their edges, brick edging |
| `clutter.py` | the small things: leaves, stones, ruts, grass over the edges, garden tools, animals |
| `park.py` | the park in the hairpin: pond, brook, bridge, footpath |
| `yards.py`, `town.py` | houses with their gardens, planting beds, worn lawns; trees, lamps, wires, parked cars, woods |
| `houses.py`, `vehicles.py`, `props.py`, `plants.py` | the models |
| `materials.py` | the textures, all procedural |
| `colliders.py` | what the cars hit |
| `bumps.py`, `slopes.py`, `grounding.py`, `polycount.py` | the checks: steps on the ground, slopes, floating objects, polygon cost |
| `gltf.py` | meshes and the glTF writer |
| `view.py`, `to_png.py`, `run.ps1` | the captures |
| `picker.html`, `Picker/` | the page the references were chosen with |
