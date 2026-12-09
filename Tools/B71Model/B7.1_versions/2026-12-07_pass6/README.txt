B7.1 model snapshot, 2026-12-07 (sixth pass: front link balls from p.15, parallelogram steering, wide front arms).
- B7.1_build.py / B7.1_model.blend / B7.1_model_report.md / B7.1_renders / B7.1_manual_refs: as of this pass.
- RCSetups\: the build's inputs (b71 8.rcsetup, B7.1 measured geometry.rcsetup) and its output
  "B7.1 kit geometry (manual).rcsetup" (hardpoints written by the build, B71_SETUP_OUT).
Rebuild from this folder:
  blender -b --factory-startup --python B7.1_build.py -- "RCSetups\b71 8.rcsetup" "RCSetups\B7.1 measured geometry.rcsetup" B7.1_model.blend [render dir]
