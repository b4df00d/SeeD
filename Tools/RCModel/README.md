# RCModel

What the RC car models (`..\RC10B71`, `..\RC10B84`, `..\XB2-26`) share. Everything runs inside Blender 5.3.

- `geometry.py` modelling primitives, in millimetres. `materials.py` PBR materials.
- `hardware.py` screws, links, bearings, shocks, wheels, motor, fan, battery. `b7.py` rear hub and wing both RC10s use.
- `shell.py` body shell from cross-sections, with its painted livery.
- `model.py` builds a car, exports and renders it (`render.py`). `seed.py` writes the SeeD version.
- `check.py` re-imports one export and checks scale, axes, pivots, UVs and textures.
