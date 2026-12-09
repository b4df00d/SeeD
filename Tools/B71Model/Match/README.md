# B7.1 model vs manual: matching tools

Scores the Blender model (`../B7.1_model.blend`, built by `../B7.1_build.py`) against the manual's CAD pictures
(`../B7.1_manual_refs/`). Run `.\run.ps1` after every build; read `work/scoreboard.md` and the `work/<view>_cmp.png` images.

| file | what |
|---|---|
| `views.json` | one entry per manual picture: reference png, page/step, fitted camera, parts hidden at that step (`hide`, same token rule as the build's `hide_for`), sub-assembly z cuts, and exclusions for exploded/unmodelled parts (`exclude_components`: seed pixels of connected ink blobs; `exclude_polys`) |
| `export_geom.py` | Blender: model triangles in the build frame (mm) -> `work/geom.npz` |
| `b71view.py` | numpy core: z-buffered part-ID rasteriser, silhouettes, exclusion masks, capped exact distance transform, thin edges |
| `fitcam.py` | fits a view's orthographic camera: coarse az/el search + Nelder-Mead on silhouette IoU, then `--edges` refines on the edge chamfer. `--iso -1,1,1` locks an exact CAD view direction (the p.19/p.20 3/4 views are true isometric from front-left above) so only zoom/offset are fitted |
| `render_views.py` | Blender: each fitted view in the manual look -> `work/<view>_model.png` |
| `score.py` | scoreboard (model edges = shaded-render edges + raster feature lines; manual edges with hysteresis): silhouette IoU, edge F-score at three thicknesses (full, 1/2, 1/4 res), manual->model edge distance mean/p95 in mm, target pass (p95 <= 0.1% of the subject size), worst parts by attributed edge error and missing ink |

`<view>_cmp.png` = manual | model | edges (red manual only, cyan model only, black matched within 2 px) | model edges coloured by distance to the manual (green 0 -> red 6 px).
`<view>_edges.png` = the edge overlay alone (1 px); `<view>_edges_thick.png` = the same with 3 px lines, for reading by eye.

Adding a view: extract the picture at native resolution (pymupdf), add it to `views.json` with its hidden parts and
exclusions, `python fitcam.py VIEW [--iso X,Y,Z] --edges`, then `.\run.ps1`.

Cropped close-ups (e.g. `RC_p15`, p.15 Bag 8 Step 3, an exact top view with the front up): the silhouette is mostly
the picture border, so start from a hand-made camera and run `fitcam.py VIEW --keep --edges-only --edges`, with
`rot_locked: true` when the CAD view is known. Edge chamfer alone could not tell a 76 deg tilt from the true top view
(the forward-pointing studs looked like a tilt). `fit_roi: [x0, y0, x1, y1]` (px) in a view
restricts the edge refine to one sub-assembly, i.e. registers the view on it.

## Target (0.1%)
A view passes when its p95 manual->model edge distance is at most 0.1% of the subject size (the diagonal of the
manual silhouette's bounding box, mm): about 0.44 mm for the whole car, 0.14 mm for the p.24 corners, i.e. about one
pixel. 2026-12-07: first 1%; the user cut it to 0.1% once the views passed after a scorer fix -- the target is meant
to keep failing while anything is left to fix. Track progress with the "p95 / tol" column.

`partshift.py VIEW ...` (experimental): per part, the 3D offset that best fits its edges in all the given views at once
-> `work/partshift.md`. Too noisy to act on so far (edges snap to neighbouring features; mirror parts disagree).

`faredges.py VIEW [mm]`: where the manual edges that set the p95 are (10 mm cells of the view plane + nearest parts),
`work/<view>_far.png`. Check it before choosing what to fix: the part with the biggest total error is not
necessarily what holds the p95.
`gridzoom_view.py VIEW IMG OUT x0 x1 y0 y1 zoom`: crop of the manual (or a model render / overlay) at a matched view
with a mm grid in the view plane, for reading positions.

## Alignment tool (shared with the user)
`.\align.ps1` (add `-export` to re-export the model first; `-blend PATH` for a test build) starts `align_server.py`
on http://localhost:8765/ and opens the page (`align/index.html`, `align/app.js`). It shows every view of `views.json`
with, on top: the model's feature lines and silhouette at the fitted camera (same rasteriser as `score.py`, cached in
`work/align_cache/`), optionally `render_views.py`'s shaded render, the hardpoints the model was built on (the
"HP <key> R/L" empties, which `export_geom.py` now saves into `geom.npz`; axis empties drawn as dashed lines; hidden
outside a view's `hide_zmin_below` / `hide_zmax_above` cut), and the data of `alignment.json`:

| in alignment.json | what | solved how |
|---|---|---|
| `layers` | a part photo placed on a view: `ref = piv_ref + R(rot) [[sx, sh], [0, sy]] (img - piv_img)` (also saved as `M`, canvas order a b c d e f) + `pairs` (photo px <-> manual px; a `pin` pair is the pivot) | `fit`: similarity / scale_xy / affine from the pairs; or "refine by diff" = coordinate descent on the diff count (orange = photo part on the manual's white, green = manual ink within 4 px of the part but not covered) |
| `points` | a 3D point clicked in several views (`obs: {view: [px, py]}`), optionally linked to a hardpoint | linear least squares over the orthographic cameras; one view (or views looking the same way) = a ray, drawn in the other views; per-view residual mm |
| `axes` | a 3D line, two clicks per view (`obs: {view: [[x, y], [x, y]]}`) | each view gives a plane; direction = smallest eigenvector, point = nearest to the linked hardpoint |
| `checks` | questions for the user (`question`, `view`, `xy` marker, `box` zoom, `refs` like `layer:<id>` / `point:<id>`), `status` open/ok/changed/comment + `answer` | the user answers in the page |
| `proposed_hardpoints` | "propose" on a linked point/axis (right-side values: a left hardpoint is mirrored) | applied to the kit setup only after the user approves, via a B71_HP_TEST build first |
| `log` | dated notes | |

Claude edits the file directly (read, change, `rev += 1`, write); the page polls `rev` every 2 s and reloads when it
has no unsaved edits. The page saves 1 s after a change with a revision check (409 = changed meanwhile: the page asks)
and keeps the previous file in `work/align_backup/`. Re-exporting `geom.npz` refreshes the overlays on their own.

View-to-view alignment (2026-12-08): a layer can be another manual view (`source_view`, "+" then `view:<name>`),
placed from the two fitted cameras ("reset from cameras"; only for views looking the same way). Shown in
"difference" mode, what agrees goes dark. Pairs/fit/diff work as for photos. "propose <view> camera" solves the
camera of one view (rotation kept for exact CAD views, or with a roll) that reproduces the layer's fit with the other
view's camera fixed -> `proposed_cams` in alignment.json (scale %, shift px, roll, and the px the fit's anisotropy
leaves). "preview proposed cameras" redraws hardpoints, points and model lines with them (the server renders the
overlay for a `?cam=` override). The Camera panel edits a proposal by hand. Claude copies an approved one into
`views.json`; that is a view fix, not model progress.

Hardpoint dragging (2026-12-08): with the Select tool, drag a hardpoint dot (after 3 px; a click only selects). It
moves in the view's plane and keeps its depth along the view direction, so a top view changes x/z only and a rear
view x/y. It is saved as `proposed_hardpoints[<key>] = {p (right side), orig, views, from, note}`; both sides follow
(mirror). Proposed hardpoints draw orange with a grey ghost at the built position, in every view; axes follow a moved
base point. Del removes the selected hardpoint's proposal. "hardpoints draggable" turns it off.

Camera pairs (G, 2026-12-08): click a hardpoint, then where the manual draws it -> `cam_pairs[view]`. Two or more
fit the view's camera (scale + shift from its views.json rotation; roll too with "keep rotation" off; a pinned pair
is kept nearly exact) into `proposed_cams[view]`, previewed at once. Test builds take the dragged hardpoints with
`$env:B71_ALIGN = <copy of alignment.json>` (B7.1_build.py, TEST [ALIGN] notes; never in a real build).

Shared points in the camera fit (2026-12-08): "fit camera" also uses points (P) clicked in this view and in other
views, their 3D position solved from the OTHER views only, and only along the screen axes those views pin down. Two
views 90 deg apart share one axis (RC_p15 top: x, z; RV_p24 rear: x, y): shared points fit RV_p24's scale and x shift
to RC_p15; its y shift needs hardpoint pairs or a point also seen in a third view (REAR3Q / ISO). What the data leaves
free keeps its current value (weak prior), listed as "not constrained" in the proposal.

Mirrored points (2026-12-08): RV_p24 shows the LEFT rear corner, RC_p15 the RIGHT one: no feature is in both. A
point placed with Shift+click (or "mirrored" ticked in its panel) is taken as seen from the car's other side in that
view (`pt.mirror = [views]`; camera rows with x negated, the car being symmetric). The shared-point camera fit uses it.
