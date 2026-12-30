# RCModel

What the RC car models (`..\RC10B71`, `..\RC10B84`, `..\XB2-26`, `..\B7FastFox`, `..\XB2FastFox`) share. Everything runs inside Blender 5.3.

- `geometry.py` modelling primitives, in millimetres. `materials.py` PBR materials.
- `wheels.py` tires and rims: a light version (tread in a normal map) and a detailed one with real pins. The `.blend` holds both:
  the `*Detailed` objects are hidden and only take over in `--render`. The exports have the light one. SeeD gets both and
  shows the detailed one while a wheel is still.
- `hardware.py` screws, links, bearings, shocks, motor, fan, battery. `b7.py` rear hub and wing both RC10s use.
- `shell.py` body shell from its creases (flat panels, rounded folds, recesses, bulges), with its painted livery.
- `fastfox.py` cantilever suspension and rails of the two Willspeed Fast Fox conversions. `formula.py` their body shell.
- `model.py` builds a car, exports and renders it (`render.py`). `seed.py` writes the SeeD version.
- `weigh.py` computes a car's centre of mass from its parts, for the setup's mass and ride height. It runs from the car's folder:
  `blender -b --factory-startup -P build.py -- --weigh [--write] <setup files>`; `--write` puts it in the files.
- `check.py` re-imports one export and checks scale, axes, pivots, UVs and textures.
