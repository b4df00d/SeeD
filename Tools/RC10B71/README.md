# RC10B7.1 model

Team Associated RC10B7.1 (kit 90046, carpet setup), modelled from code in Blender 5.3 on the kit in `..\RCModel`.
The game drives the car of `..\RC10B71Measured`, which wears this one's shell; this one is not in its Cars window.

```
blender -b --factory-startup -P build.py -- [--render] [--views front_left,top] [--no-export] [--seed]
blender -b --factory-startup -P ../RCModel/check.py -- out/RC10B7.1-Kit.glb 402.1
```

- `build.py` builds the car and writes `out/`: `.glb`, `.fbx`, `.usdc`, `.usdz`, `.blend`, textures.
- `car.py` mechanical parts, `body.py` shell and livery, `sheet.rcsetup` physics sheet for SeeD.

Metres, ground at 0, front towards -Y in Blender (+Z in glTF). Each moving assembly is an empty at its real
pivot: `FrontWheel_L`, `FrontKnuckle_L`, `FrontArm_L`, `RearArm_R`, `FrontShock_L`, ... All of them are direct
children of `RC10B7_1-Kit`.

## In SeeD

`build.py -- --seed` also writes `out/seed/`: a glTF whose nodes carry SeeD's part names, and
`RC10B7.1-Kit.rcsetup` (`sheet.rcsetup` + the hardpoints the model is built on). In the RC project:

- glTF, `.bin` and textures go to `Source\RC\RC10B7.1-Kit\`;
- `RC10B7.1-Kit.rcsetup` goes to `RCSetups\`.

The Cars window then lists `RC10B7.1-Kit`. After an update, picking the car refreshes its prefab by itself; the very
first time, use its Refresh button.

## Where the dimensions come from

- From manual 90046 (22 Jan 2026): ride height, kick-up, camber, caster, link lengths, hexes, shock bodies, screws.
- Scaled from the manufacturer's photos on the 390 mm overall length: everything else, typically 2 to 3 mm, up to about 5 mm off.
  Wheelbase 285 mm is measured this way; the manufacturer does not publish it.
- Body shell: creases traced on the photogrammetry scan of the real one (`..\B71Model\B7.1_Photogrammetry`), the tail
  adjusted on the photos.
- Motor, ESC, servo, receiver, battery, wheels and tires are not in the kit. They follow the product photos.
  Front tires are 22 mm wide, the figure Pro-Line publishes for its 2WD carpet fronts.
