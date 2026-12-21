---
name: profile_cpu
description: Time CPU code in SeeD yourself and iterate on it - put CPU_PROFILE markers in, run a scripted scenario, read cpuProfile.csv, change the code, measure again. Use when asked to profile, measure or optimize CPU-side engine code (a system, a spawn, a load, a frame spike).
---

# Profile CPU code in SeeD

A loop you run without the user: **mark → build → run a scripted scenario → read the CSV → change → run again**.
The user's Tracy captures stay the reference for anything you can't script; this is for timing you check yourself.

## 1. Mark the code

`CPU_PROFILE("name")` ([Profiling.h](../../../SeeD/src/Profiling.h)) is a Tracy zone that also times its scope.
Put one at the top of each block you want timed:

```cpp
{
    CPU_PROFILE("RCKin::BuildCorner");
    E.table = RCKin::BuildCorner(E.geometry, bs);
}
```

- The name must be a string literal (Tracy keeps the pointer).
- It times until the end of the enclosing scope: wrap the statement in braces, or the zone swallows the rest of the function.
- Two `CPU_PROFILE` in the same scope do not compile (Tracy's zone variable has a fixed name). For a second one
  in the same scope, or a name built at run time, use `CpuProfile::Scope s(name)` (file only, no Tracy zone);
  the `const char*` must outlive the frame (keep the strings in a static vector).
- Markers in a loop are summed per frame (`calls`, `totalMs`, `maxMs`), so a marker per entity is fine.
- Nest them: a parent marker plus one per sub-step shows where the parent's time goes.

### Without markers: every frame task

`-profileTasks` on the command line times every task of the frame graph by its Taskflow name (`task <name>` lines, Profiling.h).
Start there to see which task holds a spike, then mark inside it. Read it with care:
- tasks nest (`task Editor` contains every editor window), so their times overlap;
- `task (unnamed)` sums every unnamed task of the frame, parallel chunks included: it can exceed the frame time.
- Tasks that run many things with no name of their own (`Editor`, `System`) need markers inside:
  a temporary `CpuProfile::Scope` per editor window in `EditorWindow::UpdateWindows`, or per system in `World::Schedule`.

## 2. Build Release

```
"C:\Program Files\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe" SeeD.sln -m -nologo -v:minimal -p:Configuration=Release -p:Platform=x64
```

Release only: Debug timings mean nothing. In Deploy a marker is only the Tracy zone.

## 3. Run a scenario that exits by itself

Check `Get-Process SeeD` first: one instance at a time. Launch with `Start-Process -PassThru` and the working directory `SeeD\`,
wait with `WaitForExit(<ms>)`, and stop it yourself on timeout. Never pipe the launch through `Select-Object -First`.

Scripted scenarios (command-line options, `CommandLine.h`, read by [RCTestBench.h](../../../SeeD/src/RCTestBench.h)):

| Scenario | Options | Project |
|---|---|---|
| Car spawns (Cars window picks) | `"-rcBenchPick=Lego Defender 42110 4WD;Lego Peugeot 9X8 4WD"`, one pick every 60 frames, then exit | `G:\Work\RCProj\RC.seedproj` |
| Driving tests | `"-rcBench=launch;lateral 25 1 4"` (+ `-rcBenchSetup=`, `-rcBenchSet=`, `-rcBenchOut=`) | same |
| Import, streaming, RT render | `Tools\Calibration\run.ps1 Tools\Calibration\calibration.seedproj` | calibration |

```powershell
$p = Start-Process x64\Release\SeeD.exe -ArgumentList '"G:\Work\RCProj\RC.seedproj" "-rcBenchPick=Lego Defender 42110 4WD;Lego Peugeot 9X8 4WD"' -WorkingDirectory SeeD -PassThru
if (-not $p.WaitForExit(180000)) { Stop-Process -Id $p.Id }
```

When the code path has no scripted trigger, add one the same way (a command-line option, `commandLine.Get("name")`, read in
`RCTestBenchWindow::Background`, acting after the scene is up, then `TerminateProcess`), rather than
clicking through the UI. If that is not reasonable, ask the user to trigger it in a running engine and read the CSV afterwards.

## 4. Read the result

`cpuProfile.csv` at the repo root, rewritten by each run; one line per marker per frame that ran it:

```
frame,name,calls,totalMs,maxMs
121,RCKin::BuildCorner,2,222.135,187.977
```

The same lines go to the log (`CPU_PROFILE frame ...`). Read it with a short Python script:
the spike frames (filter on the marker you care about), and the median of the per-frame markers for the steady state.
A one-time cost (the first frame, the frame after a pick) shows up on its own frame, its release work on the next one (DeferredRelease).

## 5. Iterate

- **When an optimization must not change results, prove it.** Dump the computed data to a file before and after
  (a temporary write next to the marker) and compare it byte for byte, or report the largest difference.
- **A change that does nothing may not have been compiled.** `Copy-Item` (and `cp -p`) keep the old timestamp, so
  MSBuild skips a header restored that way. Edit files in place, or touch them after copying.

Change the code, rebuild, rerun the same scenario, compare the same markers.
Keep a small analysis script in the scratchpad (spike frames, medians) and reuse it across runs. Report each iteration as it is measured
(what changed, before → after ms). Timings vary a few percent between runs: compare several frames or several picks, not one line.

## 6. Clean up

Take the markers out when the investigation is done, unless the user wants one kept (keep those as `ZoneScopedN`
if they are only useful in Tracy). Leave `Profiling.h` itself in place. Commit nothing unless asked.
