# RC10B7.1 on the measured hardpoints

The RC10B7.1 of `..\RC10B71`, rebuilt on the hardpoints measured on the real car (`b71 10.rcsetup` of the RC project).
Same kit of parts (`..\RCModel`), same build commands and options (`..\RC10B71\README.md`).

- `car.py` mechanical parts. The hardpoints are at the top, in SeeD's frame; arms, hubs, links and shocks follow them.
- `seat.py` puts the shell of `..\RC10B71\body.py` on this car.
- `sheet.rcsetup` the setup of `b71 10`, unchanged but for the wing collider.

The car is in the setup's frame and design pose: suspension hanging, wheels 5 to 7 mm above 0.

## In SeeD

`build.py -- --seed` writes `out/seed/`: the glTF, `.bin` and textures go to `Source\RC\RC10B7.1-Measured\`, the
`.rcsetup` to `RCSetups\`. The Cars window lists `RC10B7.1-Measured`.

## Where the dimensions come from

- Suspension, axles, drive shaft joints: `b71 10.rcsetup`. Wheelbase 276.7 mm. Tire sizes: its Tires tab.
- Chassis, gearbox, motor, towers, servo, steering: the views of manual 90046 measured in `..\B71Model\B7.1_model_report.md`.
- Shell: seated on the photogrammetry scan of that report, its nose drawn out to the front tower.
- Kick-up bend: not measured. It is where the measured hinge pins fit the bulkhead, 17 mm behind the front axle.
