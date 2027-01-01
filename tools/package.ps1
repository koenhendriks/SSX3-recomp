# Release folder + zip for players: launcher.exe, ssx3_recomp.exe (PAL),
# ssx3_recomp_ntsc.exe (NTSC-U, from the build in ..\ssx3-recomp-ntsc: see
# docs\PORTS.md; -PalOnly leaves it out), LICENSE, licenses\,
# keys.example.ini, recomplauncher.json (for RecompLauncher), a short README
# and hd-textures\ (Bl4ckH4nd's HD texture pack with its map, ~370 MB) -- no
# game files (the player points the launcher at their own SSX 3 rip). Build
# first (tools\build.bat).
#   powershell -File tools\package.ps1 [-Out dist] [-Name SSX3-recomp] [-Diag]
# -Diag adds play_diag.bat (the launcher with frame-timing diagnostics on),
# and ssx3_recomp.pdb when the build has one (docs\PACING.md).
param([string]$Out = "dist", [string]$Name = "SSX3-recomp", [switch]$Diag, [switch]$PalOnly,
      [string]$NtscTree = "")
$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path (Join-Path $root $Out) $Name
foreach ($f in @("build\launcher.exe", "build\ssx3_recomp.exe")) {
    if (-not (Test-Path (Join-Path $root $f))) { throw "$f missing: run tools\build.bat first" }
}
Remove-Item -Recurse -Force $dir -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $dir | Out-Null
Copy-Item (Join-Path $root "build\launcher.exe") $dir
Copy-Item (Join-Path $root "build\ssx3_recomp.exe") $dir
if (-not $PalOnly) {
    # The NTSC-U program: ssx3_recomp.exe hands over to it for an NTSC-U disc.
    if (-not $NtscTree) { $NtscTree = Join-Path (Split-Path -Parent $root) "ssx3-recomp-ntsc" }
    $ntsc = Join-Path $NtscTree "build\ssx3_recomp.exe"
    if (-not (Test-Path $ntsc)) {
        throw "$ntsc missing: scripts/regen-ntsc.sh, scripts/sync-windows.sh --ntsc and its tools\build.bat (docs\PORTS.md), or -PalOnly"
    }
    $v1 = Get-Content (Join-Path $root "BUILD_INFO") -TotalCount 1 -ErrorAction SilentlyContinue
    $v2 = Get-Content (Join-Path $NtscTree "BUILD_INFO") -TotalCount 1 -ErrorAction SilentlyContinue
    if ($v1 -ne $v2) { throw "the NTSC-U build is ${v2} and this one ${v1}: sync and build both from the same commit" }
    Copy-Item $ntsc (Join-Path $dir "ssx3_recomp_ntsc.exe")
}
Copy-Item (Join-Path $root "keys.example.ini") $dir
# RecompLauncher reads it at the top of the release, next to the exes (issue #43)
Copy-Item (Join-Path $root "recomplauncher.json") $dir
Copy-Item (Join-Path $root "LICENSE") (Join-Path $dir "LICENSE.txt")
# The notices of the libraries in the program (third_party)
$lic = Join-Path $dir "licenses"
$rl = Join-Path $root "third_party\rl-achievements"
New-Item -ItemType Directory -Force -Path $lic | Out-Null
Copy-Item (Join-Path $rl "LICENSE") (Join-Path $lic "RecompAchievements.txt")
Copy-Item (Join-Path $rl "sdk\third_party\rcheevos\LICENSE") (Join-Path $lic "rcheevos.txt")
Copy-Item (Join-Path $rl "sdk\third_party\cjson\LICENSE") (Join-Path $lic "cJSON.txt")
# SDL2, fetched by the toolkit's src\input\CMakeLists.txt
Copy-Item (Join-Path $root "build\_deps\sdl2-src\LICENSE.txt") (Join-Path $lic "SDL2.txt")
Copy-Item (Join-Path $root "docs\PLAYER-README.txt") (Join-Path $dir "README.txt")
$hd = Join-Path $dir "hd-textures"
New-Item -ItemType Directory -Force -Path $hd | Out-Null
Copy-Item (Join-Path $root "hd-textures\*") $hd -Include "*.dds", "ssx3_map.txt", "README.txt"
if ($Diag) {
    $pdb = Join-Path $root "build\ssx3_recomp.pdb"
    if (Test-Path $pdb) { Copy-Item $pdb $dir }   # only in a build with debug info
    @(
        '@echo off',
        'rem The launcher with frame-timing diagnostics on: the game''s log (Open logs)',
        'rem then records frame times, what reached the display, and what every',
        'rem thread was doing in any frame over 25 ms. Send the logs folder as a zip.',
        'set RECOMP_FRAME_STATS=1',
        'set RECOMP_SLOW_STACKS=25',
        'set RECOMP_PERF_HITCH_MS=25',
        'set RECOMP_GUESTCPU_STATS=1',
        'start "" "%~dp0launcher.exe"'
    ) | Set-Content -Encoding ascii (Join-Path $dir "play_diag.bat")
}
$zip = Join-Path (Join-Path $root $Out) "$Name.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
# Not Compress-Archive: Windows PowerShell 5.1's writes entry names with
# backslashes (SSX3-recomp\launcher.exe), which the zip format does not
# allow (APPNOTE 4.4.17): other readers, such as RecompLauncher looking for
# SSX3-recomp/recomplauncher.json, may not see a folder in them.
# Windows' own tar (bsdtar, Windows 10 1803+) writes them with slashes.
& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C (Split-Path -Parent $dir) $Name
if ($LASTEXITCODE) { throw "tar failed ($LASTEXITCODE)" }
"$dir"
"$zip ($([math]::Round((Get-Item $zip).Length / 1MB, 1)) MB)"
