<#
.SYNOPSIS
    Finds the files of a project's Cache that none of its .seed files refer to, and deletes them with -Delete.

.DESCRIPTION
    A cache file is named after its asset's id (<id>.mesh, .tex, .meta, .omm, .texver). It is used if a
    .seed of the project, outside the cache itself, holds that id: the ids are looked for in the raw bytes, at every
    offset, so this does not depend on the .seed format and can only keep too much.
    Track and gym meshes are never in a .seed: the engine writes them again when it loads the world.
    Save the open world and close the editor before using -Delete. Deploy.ps1 runs this with -Delete.

.EXAMPLE
    Tools\CleanCache\CleanCache.ps1 -Project ..\MyProj\MyProj.seedproj
    Tools\CleanCache\CleanCache.ps1 -Project ..\MyProj\MyProj.seedproj -Delete
#>
param(
    [Parameter(Mandatory = $true)] [string]$Project,  # the .seedproj
    [switch]$Delete                                   # without it, only reports
)
$ErrorActionPreference = 'Stop'
$Project = (Resolve-Path $Project).Path
$projectDir = Split-Path $Project -Parent

$cacheDir = 'Cache'
foreach ($line in Get-Content $Project) {
    if ($line -match '^\s*cacheDir\s+(.+?)\s*$') { $cacheDir = $Matches[1]; break }
}
$cache = [IO.Path]::GetFullPath((Join-Path $projectDir $cacheDir)).TrimEnd('\')
if (-not (Test-Path $cache)) { Write-Host "No cache in $projectDir"; return }

# ---- the cache, by asset id ----
$assetExtensions = '.mesh', '.tex', '.meta', '.omm', '.texver'
$files = New-Object 'System.Collections.Generic.List[IO.FileInfo]'
$ids = New-Object 'System.Collections.Generic.HashSet[uint64]'
foreach ($file in ([IO.DirectoryInfo]$cache).EnumerateFiles()) {
    $id = [uint64]0
    if ($assetExtensions -contains $file.Extension -and [uint64]::TryParse([IO.Path]::GetFileNameWithoutExtension($file.Name), [ref]$id)) {
        $files.Add($file)
        [void]$ids.Add($id)
    }
}

# ---- the ids the .seed files hold ----
$seeds = @(Get-ChildItem $projectDir -Recurse -File -Filter *.seed |
    Where-Object { -not $_.FullName.StartsWith("$cache\", 'OrdinalIgnoreCase') })
if (-not $seeds) { Write-Host "No .seed in $projectDir outside its cache, so nothing tells which cache files are used: left as it is."; return }
$used = New-Object 'System.Collections.Generic.HashSet[uint64]'
foreach ($seed in $seeds) {
    $bytes = [IO.File]::ReadAllBytes($seed.FullName)
    for ($offset = 0; $offset -lt 8; $offset++) {
        $count = [Math]::Floor(($bytes.Length - $offset) / 8)
        if ($count -lt 1) { break }
        $words = New-Object 'uint64[]' $count
        [Buffer]::BlockCopy($bytes, $offset, $words, 0, $count * 8)
        $found = New-Object 'System.Collections.Generic.HashSet[uint64]' $ids
        $found.IntersectWith($words)
        $used.UnionWith($found)
    }
}

# ---- report, delete ----
$unused = @($files | Where-Object { -not $used.Contains([uint64][IO.Path]::GetFileNameWithoutExtension($_.Name)) })
$totalMB = ($files | Measure-Object Length -Sum).Sum / 1MB
$unusedMB = ($unused | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("{0}: {1:N0} MB in {2} files, {3} .seed; unused: {4:N0} MB in {5} files" -f $cache, $totalMB, $files.Count, $seeds.Count, $unusedMB, $unused.Count)
if ($Delete) {
    foreach ($file in $unused) { $file.Delete() }
    Write-Host "Deleted the unused files."
}
elseif ($unused) { Write-Host "Nothing deleted: add -Delete to delete them." }
