# Manual-match scoreboard: export the model, render every fitted view, score.  .\run.ps1 [-fit VIEW -fitArgs "--keep --edges"]
param([string]$fit = "", [string]$fitArgs = "--keep --edges", [string]$blend = "")
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$blender = "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"
$py = "python"   # needs numpy + Pillow
if (-not $blend) { $blend = Join-Path $here "..\B7.1_model.blend" }
New-Item -ItemType Directory -Force (Join-Path $here "work") | Out-Null
& $blender -b $blend --python (Join-Path $here "export_geom.py") -- (Join-Path $here "work\geom.npz") 2>&1 | Select-String "EXPORTED|Error"
if ($fit) { & $py (Join-Path $here "fitcam.py") $fit $fitArgs.Split(" ") }
& $blender -b $blend --python (Join-Path $here "render_views.py") 2>&1 | Select-String "RENDERED|Error"
& $py (Join-Path $here "score.py")
