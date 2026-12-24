# Culling bench

Scores the GPU culling (`culling.hlsl`) against ground truth, on scenes made for it.

```powershell
.\Tools\Culling\run.ps1                       # every scene, about 45 s
.\Tools\Culling\run.ps1 -Scenes city,far      # some of them
.\Tools\Culling\run.ps1 -Configuration Debug  # under the D3D12 debug layer (timings mean nothing)
.\Tools\Culling\run.ps1 -SaveBaseline         # the numbers the next runs are compared with
```

`make_scenes.py` describes and generates the scenes (first run does it). `SeeD.exe <project>
-cullingBench` (`CullingBench.h`) plays each one with four camera motions, twice with the same frames
and jitter: without occlusion culling (the reference), then with it.

## Reading the output

`before > now` where the baseline differs.

- **waste**: clusters drawn that own no pixel, in % of the clusters drawn. It never reaches 0: a
  cluster can be in front and still miss every pixel centre, or face away without its cone proving it.
- **hidden**: clusters culled, in % of those that could be. 100 is a perfect test.
- **missing px**: pixels that lost their cluster to the culling (mean / worst frame). Visible geometry
  was culled: a bug, whatever the other columns say. The run fails.
- **cull ms**, **gbuf ms**: both phases, HZB included, for a still camera. Lowest of 64 frames.

## The two phases

1. *Early*: tests against last frame's depth, with last frame's matrices, and draws what passes. What is
   occluded is only set aside.
2. *Late*: an HZB of the early draw, against which what was set aside is tested again, and drawn if visible.

The early test may be wrong (the camera moved, an object appeared), the late one corrects it in the
same frame. That is what lets both be tight: oriented boxes, 32-bit depth, a relative depth margin.

RTX 4050 Laptop, 1920x1080 DLSS quality, still camera, single-phase sphere test > two phases.
The front-to-back sort was on before and is off now: it cost 0.03 to 0.07 ms and did not speed up the draw.

| scene | clusters visible | clusters drawn | cull ms | gbuffer ms |
|---|---|---|---|---|
| city | 310 | 2137 > 1025 | 0.17 > 0.22 | 0.10 > 0.07 |
| rooms | 134 | 622 > 397 | 0.19 > 0.19 | 0.06 > 0.07 |
| far | 66 | 8413 > 203 | 0.19 > 0.18 | 0.27 > 0.05 |
| forest | 891 | 7464 > 3287 | 0.20 > 0.22 | 0.26 > 0.13 |
| dense | 12412 | 37183 > 22566 | 0.26 > 0.39 | 1.23 > 0.79 |
| open | 11205 | 15268 > 15243 | 0.20 > 0.20 | 0.44 > 0.44 |
