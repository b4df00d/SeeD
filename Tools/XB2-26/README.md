# XB2-26 model

XRAY XB2C'26 (2WD, kit carpet setup), modelled from code in Blender 5.3 on the kit in `..\RCModel`.

```
blender -b --factory-startup -P build.py -- [--render] [--views front_left,top] [--no-export] [--seed]
blender -b --factory-startup -P ../RCModel/check.py -- out/XB2-26.glb 411.3
```

- `build.py` builds the car and writes `out/`: `.glb`, `.fbx`, `.usdc`, `.usdz`, `.blend`, textures.
- `car.py` mechanical parts, `body.py` Epsilon 2C shell and livery, `sheet.rcsetup` physics sheet for SeeD.

Metres, ground at 0, front towards -Y in Blender (+Z in glTF). Each moving assembly is an empty at its real
pivot, a direct child of `XB2-26`: `FrontWheel_L`, `FrontKnuckle_L`, `FrontArm_L`, `RearArm_R`, ...

## In SeeD

`build.py -- --seed` also writes `out/seed/`. In the RC project, the glTF, `.bin` and textures go to `Source\RC\XB2-26\`,
`XB2-26.rcsetup` to `RCSetups\`. The Cars window then lists `XB2-26`.

## Where the dimensions come from

- From the XB2'26 manual: kick-up, caster, link lengths, shock bodies, pistons, oils, roll bars, gearing. The outlines
  of the towers, chassis and side braces follow its drawings.
- Scaled from the manufacturer's plan-view photo on the 96 mm battery: positions, typically 2 to 3 mm, up to about 5 mm off.
  Wheelbase 287 mm is measured this way.
- Estimated from the photos: heights, body shell, wings, livery.
- Taken from the RC10B7.1 for want of a figure: ride height, camber, toe, spring rates, mass, tire grip.
- Computed: centre of mass, by `..\RCModel\weigh.py`.
- Motor, speed control, servo, receiver, battery, wheels and tires are not in the kit and are generic. No wiring.
  Front tires are 22 mm wide, the figure Pro-Line publishes for its 2WD carpet fronts.
