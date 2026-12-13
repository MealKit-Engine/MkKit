# Makes a new suite tool from template/: it builds, passes its test and follows engine docs/TOOL_DESIGN.md section 6 from the
# first screen (MkKit shell, commands and palette, docked panels, search, notices, undo, strings).
#   pwsh -NoProfile -File tools/new_tool.ps1 -Name MkAnim -To ../MkAnim [-ThirdPartyFrom ../MkQA] [-Ref v0.5.0]
# - __Name__, __name__ and __NAME__ in file names and contents become MkAnim, mkanim and MKANIM
# - SDL, Dear ImGui, the icon font and mkcontract are copied from -ThirdPartyFrom (a suite tool beside this repository, so
#   every app stays on the same versions); MkKit is vendored from this checkout (-Ref, default HEAD)
param(
    [Parameter(Mandatory = $true)][ValidatePattern("^[A-Z][A-Za-z0-9]+$")][string]$Name,
    [Parameter(Mandatory = $true)][string]$To,
    [string]$ThirdPartyFrom = "",
    [string]$Ref = "HEAD"
)
$ErrorActionPreference = "Stop"
$kit = Split-Path -Parent $PSScriptRoot
if (-not $ThirdPartyFrom) { $ThirdPartyFrom = Join-Path (Split-Path -Parent $kit) "MkQA" }
$libraries = "SDL", "imgui", "fluent-icons", "pretendard", "mkcontract"
foreach ($lib in $libraries) {
    if (-not (Test-Path (Join-Path $ThirdPartyFrom "third_party/$lib"))) { throw "$ThirdPartyFrom has no third_party/$lib (-ThirdPartyFrom <a suite tool>)" }
}
if ((Test-Path $To) -and (Get-ChildItem $To -Force)) { throw "$To is not empty" }
$utf8 = New-Object System.Text.UTF8Encoding $false
function Rename([string]$s) { return $s.Replace("__Name__", $Name).Replace("__name__", $Name.ToLowerInvariant()).Replace("__NAME__", $Name.ToUpperInvariant()) }

$template = (Resolve-Path (Join-Path $kit "template")).Path
New-Item -ItemType Directory -Force $To | Out-Null
foreach ($file in Get-ChildItem $template -Recurse -File -Force) {
    $rel = Rename $file.FullName.Substring($template.Length + 1)
    $target = Join-Path $To $rel
    New-Item -ItemType Directory -Force (Split-Path -Parent $target) | Out-Null
    [IO.File]::WriteAllText($target, (Rename ([IO.File]::ReadAllText($file.FullName, $utf8))), $utf8)
}
New-Item -ItemType Directory -Force (Join-Path $To "third_party") | Out-Null
foreach ($lib in $libraries) { Copy-Item -Recurse -Force (Join-Path $ThirdPartyFrom "third_party/$lib") (Join-Path $To "third_party/$lib") }
$ps = (Get-Process -Id $PID).Path
& $ps -NoProfile -File (Join-Path $kit "tools/vendor.ps1") -To (Join-Path $To "third_party/mkkit") -Ref $Ref
if ($LASTEXITCODE -ne 0) { throw "vendoring MkKit failed" }
Write-Host @"
$Name is in $To. Next:
  git init, then set the repository's user.name and user.email
  build.bat (Windows) or: cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/linux && ctest --test-dir build/linux
  add its icon (engine tools/make_suite_icons.py, TOOL_DESIGN section 5), its panel glyphs to TOOL_DESIGN section 2 and its row to section 7
"@
