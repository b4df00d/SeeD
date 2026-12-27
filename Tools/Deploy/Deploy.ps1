<#
.SYNOPSIS
    Builds SeeD's Deploy|x64 configuration and assembles a self-contained game folder.

.DESCRIPTION
    Output layout:
        <Output>\<Name>.exe
        <Output>\<Name> noRT noDLSS.lnk   the same exe, without raytracing and DLSS
        <Output>\bin\            runtime DLLs, bin\D3D12\ = Agility SDK
        <Output>\shaders\        SeeD\src\Shaders (compiled at startup, phase 1)
        <Output>\project\        the project: .seedproj, .seed scenes, setups, imgui.ini, Cache\
                                 (everything in the project dir except its sourceDir)
    The exe finds bin\, shaders\ and project\ from its own location (Main.cpp, SEED_DEPLOY), so the
    folder can be moved or zipped as is. Settings and layout are saved back into project\ on exit.
    The unused files of the project's Cache are deleted before it is copied (Tools\CleanCache).

.EXAMPLE
    Tools\Deploy\Deploy.ps1 -Project ..\MyProj\MyProj.seedproj -Name MyGame
#>
param(
    [Parameter(Mandatory = $true)] [string]$Project,  # the .seedproj, or the dir holding it
    [string]$Name,                                     # exe and default folder name (default: SeeD / the project's name)
    [string]$Output,                                   # default: <repo>\Deploy\<project name>
    [switch]$NoBuild                                   # reuse x64\Deploy as it is
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path

# ---- project ----
$Project = (Resolve-Path $Project).Path
if (Test-Path $Project -PathType Container) {
    $candidates = @(Join-Path $Project 'project.seedproj') + @(Get-ChildItem $Project -Filter *.seedproj | ForEach-Object FullName)
    $Project = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $Project) { throw "No .seedproj in that folder." }
}
$projectDir = Split-Path $Project -Parent
$projectName = [IO.Path]::GetFileNameWithoutExtension($Project)

# sourceDir from [settings] (default Source): the only part of the project that is not shipped
$sourceDir = 'Source'
foreach ($line in Get-Content $Project) {
    if ($line -match '^\s*sourceDir\s+(.+?)\s*$') { $sourceDir = $Matches[1]; break }
}
$sourceAbs = if ([IO.Path]::IsPathRooted($sourceDir)) { $sourceDir } else { Join-Path $projectDir $sourceDir }

if (-not $Output) { $Output = Join-Path $repo ("Deploy\" + $(if ($Name) { $Name } else { $projectName })) }
$exeName = if ($Name) { "$Name.exe" } else { 'SeeD.exe' }

# ---- build ----
$buildDir = Join-Path $repo 'x64\Deploy'
if (-not $NoBuild) {
    $msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe'
    if (-not (Test-Path $msbuild)) {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        $msbuild = & $vswhere -latest -prerelease -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    }
    # DirectXTex's pre-build step runs a .cmd from its own dir, which this variable forbids
    Remove-Item Env:NoDefaultCurrentDirectoryInExePath -ErrorAction SilentlyContinue
    & $msbuild (Join-Path $repo 'SeeD.sln') -m -nologo -v:minimal -p:Configuration=Deploy -p:Platform=x64
    if ($LASTEXITCODE -ne 0) { throw "Deploy build failed ($LASTEXITCODE)." }
}
foreach ($required in 'SeeD.exe', 'bin\D3D12\D3D12Core.dll', 'shaders') {
    if (-not (Test-Path (Join-Path $buildDir $required))) { throw "Missing $buildDir\$required : build the Deploy|x64 configuration." }
}

# ---- output folder ----
if (Test-Path $Output) {
    # only ever wipe something that looks like a previous deploy
    $isDeploy = (Test-Path (Join-Path $Output 'bin\D3D12')) -and (Test-Path (Join-Path $Output 'project'))
    $isEmpty = -not (Get-ChildItem $Output -Force | Select-Object -First 1)
    if (-not ($isDeploy -or $isEmpty)) { throw "$Output exists and is not a previous deploy; not touching it." }
    Remove-Item $Output -Recurse -Force
}
$Output = (New-Item -ItemType Directory $Output).FullName

function Copy-Tree($from, $to, [string[]]$excludeDirs = @(), [string[]]$excludeFiles = @()) {
    $roboArgs = @($from, $to, '/E', '/NFL', '/NDL', '/NJH', '/NJS', '/NP')
    if ($excludeDirs.Count) { $roboArgs += '/XD'; $roboArgs += $excludeDirs }
    if ($excludeFiles.Count) { $roboArgs += '/XF'; $roboArgs += $excludeFiles }
    & robocopy @roboArgs | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy $from -> $to failed ($LASTEXITCODE)." }
}

$exe = Join-Path $Output $exeName
Copy-Item (Join-Path $buildDir 'SeeD.exe') $exe
$shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut(($exe -replace '\.exe$', ' noRT noDLSS.lnk'))
$shortcut.TargetPath = $exe
$shortcut.Arguments = '-noRT -noDLSS'
$shortcut.Save()
Copy-Tree (Join-Path $buildDir 'bin') (Join-Path $Output 'bin') -excludeFiles '*.pdb', '*.ilk'
Copy-Tree (Join-Path $buildDir 'shaders') (Join-Path $Output 'shaders')
& (Join-Path $repo 'Tools\CleanCache\CleanCache.ps1') -Project $Project -Delete
Copy-Tree $projectDir (Join-Path $Output 'project') -excludeDirs $sourceAbs -excludeFiles 'calibration.log', '*.blend1'
$global:LASTEXITCODE = 0

$size = (Get-ChildItem $Output -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("Deployed {0} -> {1} ({2:N0} MB, {3} excluded)" -f $Project, $Output, $size, $sourceAbs)
