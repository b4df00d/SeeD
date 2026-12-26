<#
.SYNOPSIS
    Capture the neighbourhood in SeeD from the cameras of view.py: out\<view>.png. The scene is loaded once.

.EXAMPLE
    .\Tools\Neighbourhood\run.ps1 -Python "C:\...\python.exe"
    .\Tools\Neighbourhood\run.ps1 -Views car,garden
#>
param(
    [string[]]$Views = @(),
    [string]$Python = 'python',             # with numpy, like build.py
    [int]$TimeoutSeconds = 240
)

$ErrorActionPreference = 'Stop'
$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = (Resolve-Path (Join-Path $toolsDir '..\..')).Path

$names = @(& $Python (Join-Path $toolsDir 'view.py') @Views)
if ($LASTEXITCODE) { exit 2 }
$proc = Start-Process -FilePath (Join-Path $repoRoot 'x64\Release\SeeD.exe') -PassThru -WorkingDirectory (Join-Path $repoRoot 'SeeD') `
    -ArgumentList "`"$(Join-Path $toolsDir 'capture.seedproj')`" -keepRT"
if (-not $proc.WaitForExit($TimeoutSeconds * 1000)) {
    $proc.Kill()
    Write-Host "SeeD did not exit within $TimeoutSeconds s" -ForegroundColor Red
    exit 2
}
if ($proc.ExitCode) {
    Get-Content (Join-Path $toolsDir 'calibration.log')
    Write-Host "failed, exit code $($proc.ExitCode)" -ForegroundColor Red
    exit $proc.ExitCode
}
$converting = foreach ($name in $names) {
    Start-Process $Python -PassThru -NoNewWindow -ArgumentList "`"$(Join-Path $toolsDir 'to_png.py')`" `"$(Join-Path $toolsDir "out\${name}_display.exr")`" `"$(Join-Path $toolsDir "out\$name.png")`""
}
$converting | Wait-Process
Write-Host ($names -join ' ')
