# Rendering calibration

Scores SeeD's render against a Blender Cycles reference of the same scene, so
lighting changes can be checked against something trustworthy instead of by eye.

The scene is authored and rendered in Blender, exported to glTF and to USD,
imported into SeeD from each, captured as linear HDR, and compared per object.
Both formats score against the same reference, so a gap between them is an
importer's, not the renderer's.

## Unit contract

**SeeD uses Blender's convention, so the expected ratio is 1.0.**

| | Blender | SeeD |
|---|---|---|
| Sun | Strength = irradiance W/m² | `color.w` = W/m², used directly |
| Point | Strength = radiant power W | `color.w` = W, irradiance `P/(4π·d²)` |

glTF is exported in `SPEC` mode, and the importer converts back with the two
constants Blender's own importer uses: sun `lux/683`, point `cd/683·4π`.
USD is exported with MaterialX on, which writes each Principled BSDF as an
OpenPBR shader (every lobe, fuzz included) next to its UsdPreviewSurface; the
importer undoes Blender's USD light factors: sun `intensity·4`, point
`intensity·π`.

## Running it

Score the current build against the existing reference:

```powershell
.\Tools\Calibration\run.ps1 Tools\Calibration\calibration.seedproj
```

That runs SeeD (the project's `[calibration]` section makes it render each entry
and exit by itself), then `compare.py`. Add `-SkipCapture` to re-score images
already in `out\` without re-rendering.

The project holds six scenes, each with a `direct` and a `full` entry per
format (`<scene>_direct` from the glTF, `<scene>_usd_direct` from the USD):

- `falloff`: spheres on a ground plane under Blender's default sky and sun,
  plus a point light. `full` is dominated by the sky.
- `cornell`: a room-sized Cornell box lit only by a 1600 lm bulb (2.34 W),
  black world. `full` is dominated by interreflection, at indoor light levels
  about 1000x darker than the falloff scene.
- `cornell_panel`: the same box lit only by a white emissive panel hung 0.3 m
  under the ceiling (`make_cornell_scene.py --panel`), so all of its light goes
  through SeeD's emissive triangles: light-list sampling, MIS with bounce rays,
  and two-sided emission (the ceiling sees only the panel's back face).
- `materials`: the falloff lighting with one Standard Shader Ball per OpenPBR
  lobe (glossy, rough and black dielectrics, two metals, coat, fuzz, smooth and
  rough glass), carried through glTF's KHR material extensions. Its reference
  needs **Blender 5.4+**, where the Principled BSDF is OpenPBR. Known misses:
  - smooth lobes (black dielectric, coat, smooth glass) under the small sun
    and point light: Blender puts most of their energy in a few pixel-sized
    glints, which SeeD's lower render resolution + DLSS-RR smear and lose
  - coat: per the OpenPBR spec the base reflects against the coat's IOR (none
    at all for a 1.5 coat over a 1.5 base) and is roughened by it; Blender
    5.4 keeps the base reflecting against air
  - the `Neutral_*` cores seen through the balls' openings are small,
    edge-dominated masks: read them with the compare image, not the table

  Geometry: the [Standard Shader Ball](https://github.com/usd-wg/assets/tree/main/full_assets/StandardShaderBall)
  (CC BY 4.0, usd-wg/assets, after Thomas Anagnostou's Simball), not in git.
  `make_materials_scene.py` reads it from `Tools\Calibration\Source\StandardShaderBall\`:
  `LICENCE`, `layers\shaderball.usda` and `material_surface_geo\triangulated.usda`
  from that folder of the repository.
- `classroom`: Blender's Classroom demo (Christophe Seux, CC0), a furnished
  interior lit by the sky and sun through its windows, ceiling lamps and a
  window fill light: many objects, mostly indirect light. `make_classroom_scene.py`
  converts it to what glTF and USD carry, so Cycles renders the scene SeeD gets:
  every material becomes a Principled BSDF on textures baked from its original
  graph (`Source\classroom\baked\`, constants where a bake is uniform), area
  lights become sphere lights, assets and modifiers are made real. The scores
  are per material (an object counts under its first). Source, not in git: the
  demo unpacked to `Tools\Calibration\Source\classroom\` (`classroom.blend`,
  `assets\`, `textures\`).
- `many_lights`: a hall with twelve alcoves, each lit by its own 8 emissive quads
  and 8 point lights, and behind the back wall a sealed room with 800 more lamps
  and 90% of the power. Nothing in the image is lit by them, so the noise tells how
  well the light sampler finds the few lamps that matter.

Each `full` entry also writes `out\<name>_display.exr` (SeeD's tonemapped
frame), compared against `reference\<scene>\full_agx.exr` (Blender's AgX view).
That comparison is reported in 8-bit codes and never fails the run.

Needs `python` on PATH. numpy is used if present but is not required.

## Re-rendering the reference

Only when the `.blend` changes — it is a manual step, and re-running it *is* the
workflow (there is no freshness tracking):

```powershell
blender -b Tools\Calibration\falloff.blend -P Tools\Calibration\render_reference.py -- Tools\Calibration
blender -b Tools\Calibration\cornell.blend -P Tools\Calibration\render_reference.py -- Tools\Calibration
blender -b Tools\Calibration\cornell_panel.blend -P Tools\Calibration\render_reference.py -- Tools\Calibration
blender -b Tools\Calibration\many_lights.blend -P Tools\Calibration\render_reference.py -- Tools\Calibration
<blender 5.4> -b Tools\Calibration\materials.blend -P Tools\Calibration\render_reference.py -- Tools\Calibration
```

Each writes `reference\<scene>\{direct,full,full_agx,ids}.exr` and
`objects.txt` (`<scene>` is the `.blend`'s name), and re-exports
`Source\<scene>\<scene>.gltf` and `<scene>.usda`. `--skip-render` redoes only
the exports.

To rebuild a scene from scratch (overwrites its `.blend`):

```powershell
blender -b -P Tools\Calibration\make_falloff_scene.py
blender -b -P Tools\Calibration\make_cornell_scene.py
blender -b -P Tools\Calibration\make_cornell_scene.py -- --panel
blender -b -P Tools\Calibration\make_many_lights_scene.py
<blender 5.4> -b -P Tools\Calibration\make_materials_scene.py
<blender 5.4> -b -P Tools\Calibration\make_classroom_scene.py
```

## Reading the output

Per entry you get `out\<name>_report.csv` and `out\<name>_compare.png`
(Blender | SeeD | log2-ratio false colour, red = SeeD brighter, blue = darker),
plus a per-object table and two scores:

- **absolute** — how far off the numbers are, including any overall gain error.
- **shape** — the same after dividing out the single best-fit scale.

A large absolute with a small shape score means *one global factor* is wrong
(light units, a stray multiplier) and everything else agrees. Both large means
the disagreement varies per object, which is a BRDF or falloff problem. The
false-colour panel tells them apart at a glance: a flat tint is a gain error,
structure is not.

## Noise

`out\<name>_lighted.exr` is the path tracer's frame before DLSS, at render resolution.
The last lines of the report give its relMSE against the reference: it halves when the
samples double, so the ratio of two runs is how many times more samples one sampler is
worth. The mean next to it should not move between two samplers: if it does, one is biased.

## GPU cost

Each capture also records the GPU cost of every profiled pass (avg and min over
the last 64 warmup frames) in `gpuTimings.csv` next to the project. run.ps1 then
prints them summed over all entries against `gpuTimings_baseline.csv`. This is
report only: clocks and heat move the numbers by a few percent, so compare `min`.
The project sets `asyncCompute 0`: on its own queue a compute pass is timed while it
overlaps graphics work, and its cost then depends on what runs beside it.

```
python Tools\Calibration\timings.py Tools\Calibration classroom   # only the entries named *classroom*
python Tools\Calibration\timings.py Tools\Calibration --save-baseline
```

## Adding a scene

1. Build a `.blend` (copy `make_falloff_scene.py` as a starting point). Give
   every mesh a distinct `pass_index` — that is what becomes the object mask.
2. Run `render_reference.py` against it.
3. Add `capture` lines to the project's `[calibration]` section:
   `capture <name> <scene> <output> <directOnly> <warmupFrames>`.
   The reference is found through the scene: `reference\<scene>\`, where
   `<scene>` is the scene file's name without extension, then `direct.exr` for a directOnly entry
   and `full.exr` otherwise. Names must be unique across the project
   (`<scene>_direct`, `<scene>_full`).

Keep the project's `windowWidth`/`windowHeight` equal to the `.blend`'s render
resolution; `compare.py` refuses to score a size mismatch rather than
silently resampling.

## Debugging the denoiser / temporal side

Every capture also writes DLSS-RR's inputs at render resolution, never scored:
`out\<name>_{motion,albedo,specularAlbedo,normal,specularHitDistance}.exr`.
A 6th `capture` field, `cameraSpeed` (m per frame along world X), slides the
camera during warmup, so motion vectors and the DLSS-RR
history all see a moving view (motion should then be positive in x, 0 in y,
larger on closer surfaces). The slide starts to the side and ends on the scene's
view: what it reveals is what the reference shows, so the capture is still scored.
Pick the sign that starts inside the scene.

## Why the project turns the player off

`playerSystem 0`. Without the free-fly camera the scene's imported camera is the
only one in the world, so nothing has to arbitrate which camera renders — the
renderer draws through the first one the query returns.

## Notes

- EXRs are written uncompressed on both sides, which is what lets `exrio.py`
  read them with no decompressor.
- The capture is taken before tonemapping, so the comparison is of light
  transport, with no display transform in the way.
- `calibration.log`, next to the project file, is the record of what a capture
  actually did — which resource it grabbed, the render vs display resolution
  (proof DLSS engaged), and the camera count.
