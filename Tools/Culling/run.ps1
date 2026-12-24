<#
.SYNOPSIS
    Score the GPU culling on the test scenes and compare with the baseline.

.EXAMPLE
    .\Tools\Culling\run.ps1
    .\Tools\Culling\run.ps1 -Scenes city,far
    .\Tools\Culling\run.ps1 -SaveBaseline
#>
param(
    [string[]]$Scenes = @(),
    [ValidateSet('Release', 'Debug')][string]$Configuration = 'Release',   # Debug: runs under the D3D12 debug layer
    [int]$TimeoutSeconds = 300,
    [switch]$SaveBaseline
)

$ErrorActionPreference = 'Stop'
$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = (Resolve-Path (Join-Path $toolsDir '..\..')).Path

if (-not (Test-Path (Join-Path $toolsDir 'Source\city\city.gltf'))) {
    & python (Join-Path $toolsDir 'make_scenes.py')
}

# a run that fails must not be scored on the previous one's results
Remove-Item (Join-Path $toolsDir 'culling.csv') -ErrorAction SilentlyContinue

$option = '-cullingBench'
if ($Scenes.Count -gt 0) { $option += '=' + ($Scenes -join ',') }
$proc = Start-Process -FilePath (Join-Path $repoRoot "x64\$Configuration\SeeD.exe") -PassThru `
    -ArgumentList "`"$(Join-Path $toolsDir 'culling.seedproj')`" -keepRT $option" -WorkingDirectory (Join-Path $repoRoot 'SeeD')
if (-not $proc.WaitForExit($TimeoutSeconds * 1000)) {
    $proc.Kill()
    Write-Host "SeeD did not exit within $TimeoutSeconds s" -ForegroundColor Red
    exit 2
}

if ($proc.ExitCode) {
    Write-Host "SeeD failed, exit code $($proc.ExitCode)" -ForegroundColor Red
    exit 2
}

$reportArgs = @((Join-Path $toolsDir 'report.py'))
if ($SaveBaseline) { $reportArgs += '--save-baseline' }
& python @reportArgs
exit $LASTEXITCODE
