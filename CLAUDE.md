# SeeD

Real-time D3D12 engine (C++, HLSL), with an RC buggy simulation built on it.
Roadmap in [TODO.md](TODO.md).

## How to work here

1. **Keep it simple.** Aim for a simpler engine overall; a heavy rewrite is worth it when it gets there.
   For a library, a prebuilt release (headers to include, a lib/dll to link) is simple and
   acceptable: prefer it to building the library from source.
2. **Keep it elegant.** One way of doing a thing, with no special cases. Clear names, short functions.
3. **Plain C++.** Avoid complex language features unless necessary or easy to read.
   When unsure, ask first.
4. **No CMake** unless a library leaves no choice. SeeD itself builds from the .sln.
5. **Build tools instead of reasoning in circles.** If a task keeps coming back
   (measuring, comparing, converting), ask whether a small tool would be better.
6. **Logging by configuration.** When something fails (a mesh, an image, ...):
   - Debug (`_DEBUG`): verbose output, enough to find the cause.
   - Release: standard output.
   - Deploy (`SEED_DEPLOY`): silent, except for critical errors.
7. **Self-contained.** Avoid depending on external processes or services.
8. **Few comments.** Code should explain itself. When an algorithm comes from an
   external source, cite it above its main function.
9. **Relative paths only.** The build, project loading and the tools never depend on
   where the repo or a project sits on disk.

## Making scenes

- Make what emits light a mesh of its own, with an even `emissionColor`, whenever possible. Avoid relying on an
  emission texture alone. Every triangle of an emissive material is sampled as a light, so the dark texels of a
  texture waste samples, and with `rayHitTextures` off ray hits see the whole surface glow at the texture's average.

## Profiling a frame with Nsight

1. The user captures a **GPU Trace** in Nsight Graphics, aimed at the spot that matters.
2. The user exports the trace analysis as YAML to the repo root (`analysis.yaml`, or
   `analysisA.yaml` / `analysisB.yaml` for a before/after pair). For per-line shader cost,
   the Shader Profiler exports a CSV the same way (`lightingA.csv` / `lightingB.csv`).
3. Claude reads them:
   - Compare ranges by `gr__cycles_elapsed.sum` (absolute), not `RelativeFrameDuration`.
   - Rank the next targets by the rules' `FrameGain`.
   - `pcie__write_bytes` scales with range length: it is the profiler's own traffic.
   - In the CSV, the last line of a shader collects end-of-shader samples; don't read it as that line's cost.

Later this can be automated with the Nsight CLI (`ngfx.exe --activity "GPU Trace Profiler" --auto-export`).

## Notes collected by Claude

Rules carried over from Claude's memory of past sessions, not from the list above.

- Never `git commit` without approval for that specific commit. One yes is one commit.
- Build `SeeD.sln` with the VS Insiders MSBuild. Everything it generates goes to `x64\<Cfg>\`
  (intermediates in `obj\<Project>\`). Run `x64\<Cfg>\SeeD.exe` with the working directory `SeeD\`.
- Every tool lives in `Tools\`: `Deploy`, `CleanCache`, `Calibration`, `TrackBuilder`, `B71Model` (with `Match\`,
  the alignment web page).
- Run one SeeD instance at a time. Smoke tests last ~15 s in Release/Deploy, ~35 s in Debug.
- Before drawing conclusions from changing a setting, confirm the value reaches the shader.
