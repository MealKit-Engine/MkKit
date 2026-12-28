# Copies MkKit into another repository's third_party folder (the Mk tools, MkManager, the editor).
#   pwsh -NoProfile -File tools/vendor.ps1 -To <repo>/third_party/mkkit [-Ref v0.1.0]
#   (Windows: powershell -ExecutionPolicy Bypass -File tools\vendor.ps1 -To ...)
# - Extracts -Ref (tag/commit, default HEAD) with git archive, so uncommitted edits in this checkout don't go along
# - Copies CMakeLists.txt, include/, src/, cmake/, strings/, LICENSE and writes VERSION.txt ("<tag or version+commit> (<commit>)") and
#   MANIFEST.txt (a SHA-256 per file, line endings ignored; the host's mkkit_vendor_test checks it). Tests and tools stay here
param(
    [Parameter(Mandatory = $true)][string]$To,
    [string]$Ref = "HEAD"
)
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot

$commit = (& git -C $repo rev-parse --short "$Ref^{commit}").Trim()
if ($LASTEXITCODE -ne 0) { throw "not a git commit: $Ref" }
# No tag is not an error. Windows: cmd keeps git's stderr out of PowerShell; elsewhere sh does
$tag = if ($env:SystemRoot) { (& cmd /c "git -C `"$repo`" describe --tags --exact-match $commit 2>nul") } else { (& sh -c "git -C '$repo' describe --tags --exact-match $commit 2>/dev/null") }
if ($LASTEXITCODE -ne 0) { $tag = "" }
$cmake = (& git -C $repo show "${commit}:CMakeLists.txt") -join "`n"
if ($cmake -notmatch 'project\(mkkit VERSION ([0-9.]+)') { throw "CMakeLists.txt has no project(mkkit VERSION ...)" }
$version = if ($tag) { "$tag".Trim() } else { "v$($Matches[1])+$commit" }

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("mkkit-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory $tmp | Out-Null
try {
    $tar = Join-Path $tmp "src.tar"
    $paths = & git -C $repo ls-tree --name-only $commit -- CMakeLists.txt include src cmake strings LICENSE
    & git -C $repo archive --format=tar -o $tar $commit $paths
    if ($LASTEXITCODE -ne 0) { throw "git archive failed" }
    $tarExe = if ($env:SystemRoot) { Join-Path $env:SystemRoot "System32\tar.exe" } else { "tar" } # Windows tar (Git's tar reads C: paths as hosts)
    & $tarExe -xf $tar -C $tmp
    if ($LASTEXITCODE -ne 0) { throw "tar failed" }
    Remove-Item $tar
    if (Test-Path $To) { Remove-Item -Recurse -Force $To }
    New-Item -ItemType Directory -Force $To | Out-Null
    Get-ChildItem $tmp | Copy-Item -Destination $To -Recurse -Force
    # MANIFEST.txt: the hash of each file with CR removed, so a checkout with CRLF line endings still matches
    $latin1 = [Text.Encoding]::GetEncoding(28591) # one char per byte
    $sha = [Security.Cryptography.SHA256]::Create()
    $root = (Resolve-Path $tmp).Path
    $manifest = Get-ChildItem $tmp -Recurse -File | ForEach-Object {
        $rel = $_.FullName.Substring($root.Length + 1).Replace("\", "/")
        $bytes = $latin1.GetBytes($latin1.GetString([IO.File]::ReadAllBytes($_.FullName)).Replace("`r", ""))
        $hash = ([BitConverter]::ToString($sha.ComputeHash($bytes))).Replace("-", "").ToLowerInvariant()
        "$hash  $rel"
    }
    [IO.File]::WriteAllText((Join-Path $To "MANIFEST.txt"), (($manifest | Sort-Object { $_.Substring(66) }) -join "`n") + "`n",
        (New-Object System.Text.UTF8Encoding $false))
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
[IO.File]::WriteAllText((Join-Path $To "VERSION.txt"), "mkkit $version ($commit) from https://github.com/MealKit-Engine/MkKit`n",
    (New-Object System.Text.UTF8Encoding $false))
Write-Host "$To <- mkkit $version ($commit)"
