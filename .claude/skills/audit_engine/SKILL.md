---
name: audit_engine
description: Audit SeeD's engine code (CPU and GPU, RC buggy excluded) for per-frame allocations, divergent or special-cased code, algorithms hidden behind caches, and cache-unfriendly memory layouts; measure first, report ranked findings in audit.md, then fix the ones the user picks with a before/after proof. Use when asked to audit, clean up or tighten the engine, or to hunt allocations, duplication or layout issues.
argument-hint: "[area to audit, e.g. renderer | gpu | world | loading | editor | shaders] (optional: the whole engine)"
---

# Audit the engine

Four questions, asked of the CPU code and of the shaders:

1. **Allocations per frame.** Remove them. Where removing one would hurt readability or simplicity, keep it and `reserve()`.
2. **Divergence and special cases.** Two ways of doing one thing, a flag that exists for one caller, copied code that drifted.
3. **Algorithms hidden behind speedups.** A cache, a dirty flag, a version counter, a precomputed table, a skip list:
   each was added to make something faster. Ask what the plain path costs. If it is slow, the plain path is the bug.
4. **Memory layout.** Hot data that drags cold data through the cache, padding, pointer chasing, maps in hot loops.

The audit is **measure → read → report → fix what the user picks → prove**. The report comes before any change.
With an area as argument, audit only that area (table below); otherwise all of them, one at a time, in table order.

## Scope

| Area | CPU | GPU |
|---|---|---|
| frame | `Engine.h`, `Main.cpp`, `SysCommonIncludes.h`, `Time.h`, `IO.h`, `Containers.h`, `String.h` | |
| world | `World.h`, `Physic.h`, `Terrain.h` | `terrainmesh`, `terrainMeshBake`, `terrainErosion` |
| renderer | `Renderer.h` (passes, views, submission) | `culling`, `mesh`, `meshCommon`, `gbufferResolve`, `selection`, `debug`, `debugBuffers`, `StructuredCommandBuffer` |
| lighting | `Renderer.h` (Lighting, AccelerationStructure, EmissiveTriangles, DLSS, atmosphere passes) | `pathtracer`, `raytracingCommon`, `openpbr`, `emissiveTriangles`, `sphericalharmonics`, `SHARCResolve`, `atmosphere`, `AtmosphericScattering`, `SkyAtmosphere`, `hazeMap`, `responsivity`, `albedoFallback` |
| post | `Renderer.h` (PostProcess, PostProcessHalfRes, LightingFallback, Present) | `postprocess`, `postprocessHalfRes`, `TAA` |
| gpu | `GPU.h` (resources, upload pools, descriptors, MeshStorage, AssetStore) | `binding`, `structs`, `common` |
| loading | `Loading.h`, `SceneImport.h`, `ImportAssimp.h`, `ImportUSD.h`, `Project.h`, `ComponentTextFile.h` | |
| editor | `Editor.h`, `UI.h`, `UIHelpers.h` | |

All paths under `SeeD/src/` (shaders in `Shaders/`, `.hlsl`/`.hlsli`).

**Out of scope:**
- The RC buggy and its game: `RCBuggy.h`, `RCBuggyKinematics.h`, `RCEditor.h`, `RCTestBench.h`, `Driver.h`, `CarHud.h`,
  `CarPicker.h`, `LapTimer.h`, `Track.h`, `TrackEditor.h`, `GameMenu.h`, and `Tools\B71Model`, `Tools\TrackBuilder`.
  A finding in engine code that only the RC code calls is still in scope; one inside these files is not.
- Third-party code: `Third\`, and NVIDIA's `SharcCommon.h`, `SharcGlsl.h`, `SharcTypes.h`, `HashGridCommon.h`.
- Generated code: `ComponentMetaData.h`.
- Tools that do not run per frame (`Calibration.h`, `ImageWriter.h`, `Profiling.h`): check 2 only.

**Past decisions are not changed silently.** Read the memory index first. Several things look like candidates but were
chosen on purpose: pass `On()` order = submission order, the 24 B packed vertex, `Transform::version` summed up the
parent chain (no children list), the linear albedo GBuffer (DLSS-RR), `/fp:precise` around Jolt. They can be
rethought when the gain is meaningful: a finding that touches one goes in the report with its measured gain and why the
decision was taken, as a decision for the user, never as a fix applied on the way. Check `TODO.md` too: a finding already on the roadmap is cited, not repeated.

## 1. Measure

Evidence decides what the report ranks first. Build Release (`profile_cpu` skill, step 2), one SeeD instance at a time.

### Allocations: `-allocTrace`

`AllocTrace` (Profiling.h) records the call stack of every `operator new` in a window of frames and writes `allocTrace.csv`
at the repo root, one line per call site, most frequent first. The site is the first two SeeD frames, so a shared
helper shows who called it (`StringFormat <- ECSWindow::Update`):

```
allocsPerFrame,bytesPerFrame,site,stack
70.00,3360,"StringFormat (String.h:78) <- ECSWindow::Update (Editor.h:3104)","..."
1.00,128,"TerrainErosion::Render (Renderer.h:2400) <- MainView::Schedule::...","std::unordered_map<...>::{ctor} <- ..."
```

`-openAllWindows` starts the editor shown with every editor window open (`EditorWindow::OpenAll`, UI.h), so
the trace covers the editor's frames too. Always trace with it, and once without it for the game's own frames.

`-allocTrace=<frame count>` waits as calibration does before a capture: the asset library idle
(`AssetLibrary::IsIdle`) for 30 frames in a row, then 120 warmup frames for the rendering to converge. Only then
does it record. Never pick a frame number by guess: a big scene streams for minutes. Launch options are command-line
arguments (`CommandLine.h`), never environment variables.

**Scene:** `G:\Work\ArchiSeedProj\archi.seedproj` with `caldera.seed` (textured, ~110k entities). The project has no
startup scene: run a temporary copy of the `.seedproj` next to it with `startupScene caldera.seed` and
`asyncCompute 0` (a project setting, not a command-line option), and delete it
afterwards (back up and restore the project's `imgui.ini` and `.seedproj` around the runs). Create and delete these files
with Python: a `-replace` pattern in a PowerShell line that also deletes a file trips a safety hook.

```powershell
if (Test-Path allocTrace.csv) { Remove-Item allocTrace.csv }
$p = Start-Process x64\Release\SeeD.exe -ArgumentList '"G:\Work\ArchiSeedProj\audit_caldera.seedproj" -allocTrace=300' -WorkingDirectory SeeD -PassThru
$t = 0; while (-not (Test-Path allocTrace.csv) -and $t -lt 500) { Start-Sleep 1; $t++ }
Stop-Process -Id $p.Id
```

- The engine keeps running after the file is written: stop it yourself. Run long waits in the background.
- With `-openAllWindows` the frames get very slow (the ECS window lists every entity): trace fewer frames (60).
- Calibration projects import a scene every few seconds: use them for the import and streaming sites
  (`Loading.h`, `SceneImport.h`, `Import*.h`), not as the per-frame floor. Moving the camera or playing makes other
  sites appear; a still frame is the floor.
- Windows that only make sense opened by a caller (FileBrowser, HandlePicking) open empty: their per-frame cost
  with real content needs a user session, so read their code instead.
- `allocsPerFrame` below 1 is a site that runs some frames only (streaming, a dirty update): still a finding if it
  is periodic, not if it is a one-time load.
- `(outside SeeD)` lines are Taskflow and std internals; look at their stack for the SeeD task that started them
  (`Engine::Loop` → `executor.run` allocates the topology every frame, for instance).
- Only `operator new` is seen. ImGui, Jolt, D3D12 and DirectStorage allocate through their own heaps: for those, read the code
  (per-frame `Create*` calls, descriptor allocation, upload buffer growth).

### CPU time

`profile_cpu` skill: `-profileTasks` for the cost of each frame task, then `CPU_PROFILE` markers inside the ones that matter.

### GPU time

- **Async compute off** for every per-pass number: with it on, overlapping passes share the GPU and each pass's
  timestamps count the overlap, so passes look 2-3× slower and swing from frame to frame (caldera: gBuffers
  0.35-1.78 ms with it, 0.35-0.76 without). Measure async on only to judge async compute itself, by whole-frame time.
- Per pass on the audit scene: `shaderStatsCsv 1` in the temporary `.seedproj` makes the engine rewrite
  `shaderStats.csv` (repo root) every 0.5 s; its `#PASSES` section holds avg/min/max ms per pass. Read it only once the
  scene has settled (as long after launch as the allocation trace took to start, or more), with `-profileTasks` in the
  same run for the CPU side (median of the last 1000 frames of `cpuProfile.csv`).
- Per pass on calibration: a run writes `Tools\Calibration\gpuTimings.csv` (avg/min ms per pass and capture);
  `timings.py` compares it with `gpuTimings_baseline.csv`. Compare `minMs`.
- Per range and per shader line: ask the user for an Nsight GPU Trace (CLAUDE.md, "Profiling a frame with Nsight").
  Rank GPU findings by the rules' `FrameGain`.
- A shader change can be timed live with the `optimize-shaders` command (hot reload + `shaderStats.csv`).

## 2. Read the code

Area by area, CPU and its shaders together. For each area, write down findings as you go (file:line, which of the four,
evidence, proposed change, expected gain). What to look for:

### 1 · Allocations

CPU:
- A local `std::vector`, `String`, `unordered_map`/`set`, `map` built each frame or each call of a per-frame function:
  make it a member (or a `static thread_local` in a task) and `clear()` it, which keeps its capacity.
- Strings built per frame: `std::format`, `+`, `substr` for marker names, debug names, keys of lookups. Prefer `const char*`
  literals, a name built once in `On()`, or an integer key.
- Functions returning containers by value on a per-frame path: pass the output container in.
- `push_back` in a loop of known size without `reserve`.
- `std::function` holding a capture larger than its small buffer, created per frame; `make_shared` per frame.
- `new`/`delete` of a per-frame object; a `std::deque`/`std::list` that allocates per node.

GPU (the equivalent of an allocation):
- A resource, heap, descriptor, PSO, root signature, command allocator or query heap created after startup on a per-frame path.
- A buffer resized every frame instead of grown geometrically and kept.
- Upload memory taken per frame for data that did not change (DirtyTracking exists: is it used where it should be?).
- A full-buffer clear or copy each frame where only a range changed.

### 2 · Divergence and special cases

- Two classes or functions doing the same job (buffer types, upload paths, loaders, pass boilerplate). Name the one to keep.
- A `bool`, an enum value or an `if` that exists for a single caller, a single asset type or a single pass.
- Code copied between passes or between shaders that has drifted (compare them line by line and say what differs).
- Shader permutations or `#ifdef`s that are always on, or always off, in every pass that includes them.
- Dead code: options never set, functions never called, debug paths no UI reaches (`grep` the name across `src\`).
- The same constant written in C++ and HLSL instead of in a shared header (`structs.hlsl`).

### 3 · Algorithms behind speedups

For each cache, dirty flag, version, memo, precomputed table, "skip if unchanged" test, early-out or extra pass:
- What is the plain computation, and what would it cost each frame? Estimate it from the data sizes, or measure it:
  disable the shortcut in a temporary build and time it (`CPU_PROFILE`, `gpuTimings.csv`).
- If the plain path is cheap: propose removing the shortcut (less state, fewer invalidation bugs).
- If it is expensive: find why (wrong complexity, O(n²) search, per-element lookup through a map, a redundant pass)
  and propose fixing that, after which the shortcut may go.
- Invalidation code that has to run in several places is the sign that the shortcut leaks.

GPU: a pass that exists to precompute what the consumer could compute inline; indirection buffers that only re-order;
a LUT that is cheaper to evaluate than to fetch; multiple dispatches that could be one; atomics used as a counter
where a prefix sum is simpler.

### 4 · Memory layout

CPU and GPU, for every field of a struct, component, buffer element or texture read in a hot loop or pass:
**could it use fewer bits, and would that cut cache misses?** Both answers must be yes.

First, does it change memory traffic? Fewer bits only help data that is stored and streamed: an array walked
by a loop, a buffer read by every thread of a pass, a texture. A local, a loop counter or a function argument lives
in a register, and registers are 32 or 64 bits wide whatever the type: `short` instead of `int` there gains nothing,
and on x86 it can cost (operand-size prefixes, partial-register writes, extra zero/sign extensions). The same holds for
one-off structs and anything already in L1. On the GPU, 16-bit math can also lower register pressure, but only when the
compiler packs two values per register: measure it (occupancy, `gr__cycles_elapsed`), never assume it.

Then, what does it need? Find the range and precision (from the code that writes it, or by dumping its min/max over
a scene):
- an index or count that stays below 65 536 or 256: `uint16_t`/`uint8_t`; an id that fits 32 bits: not 64;
- a value in [0, 1] or [-1, 1] (weights, factors, roughness): unorm/snorm 16 or 8;
- a direction or normal: octahedral 2×16 (or 2×8 when the error is fine); a quaternion: 3 components + sign bits;
- a color or radiance: `R11G11B10`/`RGB9E5`, or 16-bit float; `double` where `float` holds it;
- several `bool`s or small enums: bits of one flags word, the enum on a `uint8_t` underlying type;
- on the GPU, 16-bit math and storage (`float16_t`/`min16float`, `-enable-16bit-types`) where the shader's range allows it.
Report the saving where it lands: a smaller stride, fewer cache lines touched per loop, fewer bytes read per pass
(bytes per element × elements per frame). A smaller field that alignment pads back to the same size saves nothing.
Count the pack/unpack cost, and prove the lost precision does not show (calibration A/B, step 4). The 24 B packed
vertex is open to this question too: if a smaller vertex has a meaningful gain (bytes per frame and the passes that
read them, from a trace), put it in the report as a decision to revisit.

CPU:
- Components and per-instance structs walked in hot loops: hot fields first, cold ones (names, editor data, strings) out
  of the struct. Report `sizeof` and padding; `ComponentMetaData.h` already lists every component's size and offsets.
- `bool`/`uint8_t` between larger fields (padding), `float3` vs `float4` choices in hlslpp types (SIMD width).
- `std::map`/`unordered_map` looked up per element in a hot loop: a vector indexed by a dense id.
- `vector<vector<>>`, `vector<unique_ptr<>>`, chains of handles (`Handle::Get()`) inside a loop.
- Iteration order against storage order (walking by entity while data sits by component, or the reverse).
- False sharing between task threads writing neighbouring elements.

GPU:
- Structured buffer strides that are not a multiple of 16 B, `float3` followed by a scalar in a different struct position
  between C++ and HLSL, cbuffer fields crossing a 16 B boundary (`structs.hlsl`).
- Per-thread reads of an AoS struct where a wave only needs one field: SoA, or split hot fields into their own buffer.
- Scattered reads that a sort, a Morton order or a groupshared tile would make coherent; groupshared bank conflicts.
- Divergent branches in a wave around memory fetches.

## 3. Report

Write `audit.md` at the repo root (git-ignored, rewritten by each audit). Lead with the measurements (allocation trace
summary, frame task timings, GPU pass timings), then one table per area:

| # | Kind | Where | Evidence | Change | Gain | Risk |
|---|---|---|---|---|---|---|
| 3 | alloc | `Renderer.h:1913` GBuffers::Render | 2 strings/frame (allocTrace) | name built once in `On()` | 2 allocs/frame | none |

- Kind: alloc, divergence, hidden-algorithm, layout. CPU or GPU in Where.
- Evidence is a measurement or a reasoned cost with numbers (element counts, bytes, ms). "Could be slow" is not evidence.
- Gain is what the change saves; for divergence and simplification, the lines and concepts removed.
- Risk names what could change in the output (results, visuals, timing) and how it will be checked.
- End with a ranked short list: biggest gain for least change first, with the past-decision questions apart.

Tell the user the top of the list in a few lines and ask which ones to do. Do not change code before that.

## 4. Fix and prove

One finding (or a few of the same kind) at a time:

1. Measure the "before" with the tool that found it (allocation trace, markers, `gpuTimings.csv`, Nsight).
2. Change the code. Keep CLAUDE.md's rules: simple, one way of doing a thing, plain C++, few comments.
3. Build Release, measure the "after" the same way, in the same scene and state.
4. Prove the output did not change:
   - Calibration A/B: run `Tools\Calibration\calibration.seedproj` before and after (back up `Tools\Calibration\out`
     first); albedo, normal, motion and specularAlbedo EXRs must be bit-identical, lit images differ ~0.3-1.5 % between
     two runs of the same build (noise), specularHitDistance ~40 %.
   - CPU data a change must not alter: dump it before and after and compare byte for byte (`profile_cpu`, step 5).
   - A shader change that is meant to be exact: compare the debug view (`options.debugDraw`) of the touched buffer too.
5. Report each fix as it lands: what changed, before → after.

Restore run outputs your runs rewrote but that are tracked (`Tools\Calibration\calibration.log`, `gpuTimings.csv`)
unless the user wants them updated. Commit nothing without the user's yes for that commit.
