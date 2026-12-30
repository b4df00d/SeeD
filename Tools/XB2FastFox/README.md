# XB2 Fast Fox model

Willspeed's XB2 WS Fast Fox conversion of the XB2C'26: carbon chassis, shocks lying along the car on pushrods and rockers.
Modelled from code in Blender on the kit in `..\RCModel`; every part the kit keeps comes from `..\XB2-26`.

```
blender -b --factory-startup -P build.py -- [--render] [--views front_left,top] [--no-export] [--seed]
```

- `conversion.py` what the kit replaces, `body.py` Formula shell and livery, `sheet.rcsetup` physics sheet for SeeD.
- Shared with `..\B7FastFox`: `..\RCModel\fastfox.py` (rockers, pushrods, rails) and `..\RCModel\formula.py` (shell).

## In SeeD

`build.py -- --seed` also writes `out/seed/`. In the RC project, the glTF, `.bin` and textures go to `Source\RC\XB2-FastFox\`,
`XB2-FastFox.rcsetup` to `RCSetups\`. In the Cars window, Refresh on `XB2-FastFox` makes its prefab.

## Where the dimensions come from

- From the kit's manual (REV 1): 27.8 mm pushrods, ride height, camber, oils, pistons, shock strokes (21 and 21.5 mm), roll bars.
- From the XB2'26 manual: 30 mm front and 35.5 mm rear shock bodies, which the kit reuses.
- Scaled from the kit's plan photo on the 287 mm wheelbase: chassis, rails, rockers, hanging shock lengths (77 and 82 mm).
- Computed: mass is the donor's, plus what the model's shocks, rockers, pushrods and towers weigh (volume times density).
  Rails and chassis plate are left out: their real weight is not known. Centre of mass, by `..\RCModel\weigh.py`.
- Estimated: the spring rates. Willspeed gives none for its Green springs; these keep the
  XB2-26's wheel rates at ride height through the rockers.
