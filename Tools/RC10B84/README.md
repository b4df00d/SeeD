# RC10B84 model

Team Associated RC10B84 (4WD, kit 90050, carpet setup), modelled from code in Blender 5.3 on the kit in `..\RCModel`.

```
blender -b --factory-startup -P build.py -- [--render] [--views front_left,top] [--no-export] [--seed]
blender -b --factory-startup -P ../RCModel/check.py -- out/RC10B84.glb 398.3
```

- `build.py` builds the car and writes `out/`: `.glb`, `.fbx`, `.usdc`, `.usdz`, `.blend`, textures.
- `car.py` mechanical parts, `body.py` shell and livery, `sheet.rcsetup` physics sheet for SeeD.

Metres, ground at 0, front towards -Y in Blender (+Z in glTF). Each moving assembly is an empty at its real
pivot, a direct child of `RC10B84`: `FrontWheel_L`, `FrontKnuckle_L`, `Bellcrank_L`, `RearArm_R`, ...

## In SeeD

`build.py -- --seed` also writes `out/seed/`. In the RC project, the glTF, `.bin` and textures go to `Source\RC\RC10B84\`,
`RC10B84.rcsetup` to `RCSetups\`. The Cars window then lists `RC10B84`.

The steering rack and the servo link belong to the chassis: SeeD has no moving part for them.

## Where the dimensions come from

- From the manual (9 Mar 2026): ride height, camber, caster, link, driveshaft and hinge-pin lengths, hexes, springs, oils,
  pistons, anti-roll bars, gearing.
- Read off the manual's straight-on views (page 24 front and rear, page 15 from above), about 1 to 2 mm: shock and camber-link
  mounts, both towers, rear diff. Same method as for the B7.1, where it agrees with the real car. Rear scale: the B7's arm,
  76.5 mm between its pins, which the B84 uses. The rear hinge pins sit at the height measured on a real B7.1.
- Scaled from the manufacturer's photos: everything else, typically 2 to 3 mm, up to about 5 mm off. Wheelbase 287.5 mm is
  measured this way; the manufacturer says it varies. The B7.1's came out 8 mm too long like that.
- Computed: centre of mass, by `..\RCModel\weigh.py`.
- Estimated: mass, bellcrank throw.
- Motor, speed control, servo, receiver, battery, fan, wheels and tires are not in the kit. They follow the product photos.
- Left out: third-party sponsor decals.
