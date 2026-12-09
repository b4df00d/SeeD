# Alignment tool: starts the server (once) and opens the page.  .\align.ps1 [-export] [-blend PATH] [-noBrowser]
#   -export: re-export the model (geom.npz + hardpoints) from the blend first (default ..\B7.1_model.blend)
param([switch]$export, [string]$blend = "", [switch]$noBrowser, [int]$port = 8765)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$py = "python"   # needs numpy + Pillow
$blender = "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"
if ($export) {
    if (-not $blend) { $blend = Join-Path $here "..\B7.1_model.blend" }
    & $blender -b $blend --python (Join-Path $here "export_geom.py") -- (Join-Path $here "work\geom.npz") 2>&1 | Select-String "EXPORTED|Error"
}
$up = $false
try { Invoke-WebRequest -UseBasicParsing "http://localhost:$port/api/rev" -TimeoutSec 2 | Out-Null; $up = $true } catch {}
if (-not $up) {
    Start-Process -FilePath $py -ArgumentList @((Join-Path $here "align_server.py"), "--port", "$port") -WorkingDirectory $here -WindowStyle Minimized
    Start-Sleep -Milliseconds 1500
}
if (-not $noBrowser) { Start-Process "http://localhost:$port/" }
"alignment tool: http://localhost:$port/"
