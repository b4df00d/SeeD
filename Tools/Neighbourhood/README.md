# Cricket Hollow

An American neighbourhood on a hill, at sunset, raced by 1/10 RC cars (30-40 km/h).
An original track, drawn from photos of real places: they are in `References/`, with their authors and
licences in `CREDITS.md`.

```powershell
& "<Blender>\<version>\python\bin\python.exe" .\Tools\Neighbourhood\build.py   # the scene; any Python with numpy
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

One lap of 505 m on a hill, 226 m of it in the gardens: under 60 s for a clean one, some two thirds of it flat out. `layout.py`
prints the length, the ideal time and the slopes when run, and `map.py` draws the plan.

1. **Start**, then a chicane of straw bales, two pairs of rows that reach past the middle of the street.
2. **Yard sale**: a couch, a dresser and a mattress close the street from kerb to kerb. The way round is the horseshoe drive
   of the house, between the tables: a fence and drums close the way straight on, arrows on the outside of both bends face who comes.
   Three more rows of bales wait after it.
3. **Climb**: a hairpin around a small park, then pallets on the way up. The footpath through the park is a short cut of some
   3 s, over a humped bridge. It has the same checkpoints as the street it cuts, so either way counts; a car reset there goes
   back to the street.
4. **Trailer**: the street is closed for works, a car trailer is the ramp over the kerb and into the gardens, through a gate.
5. **Pool jump** (`pool.py`): the garden is in two levels. The upper one ends on a retaining wall of timber, 0.9 m high; below it a deck on
   posts stands over the slope and carries an inflatable pool, its rim a little under the terrace. The lane goes down to it and the pool is wider than its ramp, so the water is seen
   from the gate on. A car at 31 km/h clears it by 12 cm on paper, and up to 45 km/h the car still lands on the long ramp that goes down to the lower lawn. A checkpoint stands behind the pool, none in the run-up.
6. **Gardens**: over the lawn, through a second gate and under the laundry, along flower banks. The gravel path of the gardens goes from
   sidewalk to sidewalk (`walkway`, `way_home` in `layout.py`), and the lap joins it (`JOIN`) for a hairpin around the maple, a skateboard kicker
   and **the stairs** (`garden_stairs.py`) after the western hairpin: five steps of 16 cm across the lane, best entered at 20 km/h.
   Then a sandbox to jump from a heap of its own sand, or to go around.
7. **Playground**: the lap leaves the gravel again (`FORK`) for a loop on the lawn around the swings, and over a trampoline to land on, or
   under it, between its feet. It is back on the gravel at `REJOIN`. `LAWNS` are its two stretches on the grass.
8. **Last straight**: over plywood on bricks to the finish line.

There is a checkpoint every 10 m. `racing.py` also writes the racing line and its jumps (`COURSE` in `layout.py`) as
`RacingPoint` nodes: that is what the AI drivers follow, as there is no Track here.

On the ground, all in children's chalk (`chalk.py`): lines at the borders, arrows, chevrons before the
corners, SLOW and JUMP before what they announce, and a few drawings. Red and white kerbs mark the corners.

What is jumped over is always wider than its ramp, or stands above it: a driver has to see it from behind the car. The `see_*`
views of `view.py` are taken from there.

## Colliders

Street level makes them, from two scenes:

- `CricketHollow.gltf`: what is under `Solid` is hit as it is seen (lawns, houses, cars). `Foliage` (grass, asphalt, kerbs,
  leaves, trunks, chalk, wires, water) is only seen, and so is `Detail`, whose stand-ins are in the other scene.
- `CricketHollowColliders.gltf`, never drawn: the road, its kerbs and sidewalks without their cracks, jumps, cones, rocks,
  driveways and paths without steps, their edges sunk in the ground (`colliders.py`).
- `Loose`: balls, cones and toys are dynamic bodies, asleep until something touches them. What is large
  (pots, bins, road drums) stands still, under `Solid`.
- Leaves carry a `Leaf` component (`Leaves.h`): the wake of a car lifts them, and some fall from the trees.

The ground is built twice: a detailed one to see, a smoother one to drive on. How much of the roughness of gravel, broken
concrete and cracks the tires feel is one setting, `FELT` in `layout.py`: 8 mm, never more than 10. Tree roots are not
roughness but relief: they are hit at their real height, with sides a car can roll over.

Cracks, joints and potholes are geometry (`cracks.py`). They are opened first, each with its walls, and then `cracks.cut`
takes them out of every mesh that lies there: asphalt, slabs, driveways, chalk. The wheels feel none of it but the potholes,
a dip of a centimetre. What spills over an edge (earth, sand, gravel) is a `paving.lip`.

A node's components are written as in a .seed file, in its `seed_components` extra.
What lies paper-thin on the ground (chalk, paint, stains, tyre marks, earth) is a `decal` in `materials.py`: drawn, but left out
of ray tracing and of the micromap bake, through the `seed_no_ray_tracing` extra of the root node. In the same way
`seed_haze_layers` puts the haze over the lawns and the gravel (`haze` in `materials.py`); `HAZE` in `build.py` sets its looks.
What glows (`glow` in `materials.py`) is geometry of its own in one even colour, never a texture: see `lit_pane` in `houses.py`.

`python bumps.py` profiles the ground along the lines cars take and lists every step a tire would hit. The kerbs
are meant to be there; the ways over them are the lowered kerbs.

`python slopes.py` lists the driveways, paths, sidewalks and lanes that are steeper, more tilted or more kinked than one
would build them. `python grounding.py 4` lists the objects that float or sink by more than 4 cm.

`python polycount.py` lists the heaviest meshes and what stands around the car every 20 m. What costs frame time is the
number of objects and the size of the meshes more than triangles: grass patches have one material, and what covers the
whole neighbourhood goes through `Scene.spread`, which cuts it in 20 m pieces that can be culled. A small thing repeated in one place is stamped
in a mesh (`Mesh.stamp`) instead of being one more object.

## Another scene with the same props

What is made through `world.shared` is a prop: the same in every scene. Its mesh is named `shared:Neighbourhood/<prop>` in the
glTF, and SeeD keeps one cached mesh for that name, whichever file it comes from. So a second scene adds only the meshes of
its own (ground, houses, wires), and a prop refined in one is refined in the other. The textures are shared when both
glTFs are in the same folder. A prop that gains or loses a material needs both scenes to be built again.

## Scanned props

`scans.py` converts props of Quixel Megascans, from the archives as they are downloaded, into the folder `Scans`:

```powershell
& "<Blender>\blender.exe" -b --factory-startup -P .\Tools\Neighbourhood\scans.py -- <folder of the .zip files>
```

One line in its `SOURCES` per prop. Every one named `rocks_...` is used on the banks. git ignores `Scans`, their licence does not let us hand
them out; without them `build.py` uses the modelled ones of `props.py`. Build with the textures after a conversion.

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
| `pool.py` | the pool jump: retaining wall, deck, pool, fences and gates of the raced garden |
| `garden_stairs.py` | the stairs of the raced garden |
| `sale.py` | the furniture of the yard sale, and what shows the way through it |
| `park.py` | the park in the hairpin: pond, brook, bridge, footpath |
| `yards.py`, `town.py` | houses with their gardens, planting beds, worn lawns; trees, lamps, wires, parked cars, woods |
| `houses.py`, `vehicles.py`, `props.py`, `plants.py` | the models |
| `materials.py` | the textures, all procedural but those of the scans |
| `scans.py` | the scanned props: their conversion, their materials |
| `colliders.py` | what the cars hit |
| `bumps.py`, `slopes.py`, `grounding.py`, `polycount.py` | the checks: steps on the ground, slopes, floating objects, polygon cost |
| `gltf.py` | meshes and the glTF writer |
| `view.py`, `to_png.py`, `run.ps1` | the captures |
| `picker.html`, `Picker/` | the page the references were chosen with |
