# B7 Fast Fox model

Willspeed's B7 Fast Fox conversion of the RC10B7.1: carbon chassis, shocks lying along the car on pushrods and rockers.
Modelled from code in Blender on the kit in `..\RCModel`; every part the kit keeps comes from `..\RC10B71Measured`.

```
blender -b --factory-startup -P build.py -- [--render] [--views front_left,top] [--no-export] [--seed]
```

- `conversion.py` what the kit replaces, `body.py` Formula shell and livery, `sheet.rcsetup` physics sheet for SeeD.
- Shared with `..\XB2FastFox`: `..\RCModel\fastfox.py` (rockers, pushrods, rails) and `..\RCModel\formula.py` (shell).

## In SeeD

`build.py -- --seed` also writes `out/seed/`. In the RC project, the glTF, `.bin` and textures go to `Source\RC\B7-FastFox\`,
`B7-FastFox.rcsetup` to `RCSetups\`. In the Cars window, Refresh on `B7-FastFox` makes its prefab.
The name has no space because the glTF importer does not find a `.bin` with a space in its name.

## Where the dimensions come from

- From the kit's manual (REV 3): 27.8 mm pushrods, chassis outline, ride height, camber, toe, oils, pistons, shock strokes
  (23.8 and 28.0 mm), roll bars.
- From the RC10B7.1 manual: 13 x 23 mm front and 13 x 27.5 mm rear shock bodies, which the kit reuses.
- Scaled from the product photos: rockers, rails, posts, battery position, rear shock spacing, shell, livery.
- Computed: mass is the donor's, plus what the model's shocks, rockers, pushrods and towers weigh (volume times density).
  Rails and chassis plate are left out: their real weight is not known. Centre of mass, by `..\RCModel\weigh.py`.
- Estimated: the spring rates. Willspeed gives none for its Green springs; these keep the
  RC10B7.1's wheel rates at ride height through the rockers.
- The windows are painted dark; on the real shell they are clear.
