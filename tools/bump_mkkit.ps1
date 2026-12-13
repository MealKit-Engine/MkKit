# Moves every consumer to one MkKit tag: copies it into each third_party/mkkit, builds each and runs its tests.
#   pwsh -NoProfile -File tools/bump_mkkit.ps1 -Ref v0.5.0 [-Only MkQA,MkUI] [-NoBuild] [-Capture <folder>]
# - Consumers are the sibling checkouts (-Workspace, default the folder this repository is in): the suite tools, MealKit
#   Manager, and the engine (through its tools/update_mkkit.ps1, which also updates its notices)
# - Builds go through the workspace's .claude/scripts/mk-build.ps1 when there is one, else cmake --build
# - -Capture: screenshots each app's first screen before and after (--frames, in <folder>/before and <folder>/after) and
#   lists the ones that differ. Needs the builds from before and a display
# - Commits nothing: look at the changes, then commit each repository (the engine commits modules and third_party together)
param(
    [Parameter(Mandatory = $true)][string]$Ref,
    [string]$Workspace = "",
    [string[]]$Only = @(),
    [switch]$NoBuild,
    [string]$Capture = ""
)
$ErrorActionPreference = "Stop"
$kit = Split-Path -Parent $PSScriptRoot
if (-not $Workspace) {
    $Workspace = Split-Path -Parent $kit
    if ((Split-Path -Leaf $Workspace) -eq "tools") { $Workspace = Split-Path -Parent $Workspace } # grouped workspace: tools/MkKit
}
# A consumer: beside the workspace root, or in its tools/ folder
function Get-ConsumerDir([string]$name) {
    $dir = Join-Path $Workspace $name
    if (Test-Path $dir) { return $dir }
    return Join-Path $Workspace "tools/$name"
}
$windows = [bool]$env:SystemRoot
$os = if ($windows) { "windows" } elseif ($IsMacOS) { "macos" } else { "linux" }
$ps = (Get-Process -Id $PID).Path
$apps = [ordered]@{ "MkQA" = "MkQA"; "MkAudio" = "MkAudio"; "MkUI" = "MkUI"; "MkRender" = "MkRender"; "MkFx" = "MkFx"; "MealKit-Manager" = "MealKitManager"; "MealKit" = "" }
$Only = @($Only | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$names = @($apps.Keys | Where-Object { (-not $Only.Count -or $Only -contains $_) -and (Test-Path (Get-ConsumerDir $_)) })
if (-not $names.Count) { throw "no consumers found in $Workspace" }
& git -C $kit rev-parse --verify --quiet "$Ref^{commit}" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "not a git commit: $Ref" }

function Save-Screens([string]$into) {
    New-Item -ItemType Directory -Force $into | Out-Null
    foreach ($name in $names) {
        if (-not $apps[$name]) { continue }
        $exe = Join-Path (Get-ConsumerDir $name) "build/$os/bin/$($apps[$name])$(if ($windows) { '.exe' })"
        if (-not (Test-Path $exe)) { Write-Host "no capture for $name (not built)"; continue }
        $png = Join-Path (Resolve-Path $into).Path "$name.png"
        & $exe --frames 30 --lang en --capture $png | Out-Null
        if (-not (Test-Path $png)) { Write-Host "capture failed: $name" -ForegroundColor Yellow }
    }
}

if ($Capture) { Save-Screens (Join-Path $Capture "before") }
$failed = @()
foreach ($name in $names) {
    $repo = Get-ConsumerDir $name
    Write-Host "== $name"
    if ($name -eq "MealKit") { & $ps -NoProfile -File (Join-Path $repo "tools/update_mkkit.ps1") -From $kit -Ref $Ref }
    else { & $ps -NoProfile -File (Join-Path $kit "tools/vendor.ps1") -To (Join-Path $repo "third_party/mkkit") -Ref $Ref }
    if ($LASTEXITCODE -ne 0) { $failed += "$name (copy)"; continue }
    if ($NoBuild) { continue }
    $wrapper = Join-Path $Workspace ".claude/scripts/mk-build.ps1"
    $dir = Join-Path $repo "build/$os"
    if ($name -eq "MealKit") {
        if (Test-Path $wrapper) { & $ps -NoProfile -File $wrapper -Config Editor -Repo $name }
        else { & cmake --build (Join-Path $dir "Editor") }
        if ($LASTEXITCODE -ne 0) { $failed += "$name (build)" }
        continue
    }
    if (Test-Path $wrapper) { & $ps -NoProfile -File $wrapper -Repo $name }
    else {
        if (-not (Test-Path (Join-Path $dir "CMakeCache.txt"))) { & cmake -S $repo -B $dir -G Ninja -DCMAKE_BUILD_TYPE=Release }
        & cmake --build $dir
    }
    if ($LASTEXITCODE -ne 0) { $failed += "$name (build)"; continue }
    & ctest --test-dir $dir --output-on-failure
    if ($LASTEXITCODE -ne 0) { $failed += "$name (tests)" }
}
if ($Capture -and -not $NoBuild) {
    Save-Screens (Join-Path $Capture "after")
    foreach ($png in Get-ChildItem (Join-Path $Capture "after") -Filter *.png) {
        $before = Join-Path $Capture "before/$($png.Name)"
        if (-not (Test-Path $before)) { Write-Host "new screen: $($png.Name)" }
        elseif ((Get-FileHash $before).Hash -ne (Get-FileHash $png.FullName).Hash) { Write-Host "screen changed: $($png.BaseName)" -ForegroundColor Yellow }
        else { Write-Host "screen same: $($png.BaseName)" }
    }
}
if ($failed.Count) { Write-Host "FAILED: $($failed -join ', ')" -ForegroundColor Red; exit 1 }
Write-Host "OK: $($names -join ', ') at $Ref"
