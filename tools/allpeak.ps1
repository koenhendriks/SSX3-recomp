# The end-to-end test: Conquer the Mountain's All Peak Race, Peak 3's summit
# to the bottom of Peak 1 (up to ~30 minutes), ridden by the autopilot
# (Conquer the Mountain races have no My Rules, so no unlimited boost). Needs a save that has the race unlocked: the
# fixture work\saves\allpeak (not in git; a copy of a game\UDATA in which
# the rider below has Peak 3's races done -- the owner's Elise). The route:
# main menu -> Conquer The Mountain -> rider -> free ride -> Start ->
# Transport -> Peak 3 -> Race -> All Peak Race -> "Transport now?" Yes ->
# load -> skip the fly-over -> the rival briefing (A) -> race.
#   powershell -File tools\allpeak.ps1 [-Rider 5] [-Minutes 35] [-Dir work\allpeak]
param([int]$Rider = 5, [int]$Minutes = 35, [string]$Dir = "", [hashtable]$Env = @{})
$root = Split-Path -Parent $PSScriptRoot
if (-not $Dir) { $Dir = Join-Path $root "work\allpeak" }
$rights = (@("right") * $Rider) -join ","
# Waits after every menu press (the MCOMM screens slide in and drop early
# presses); Transport's peak list is Peak 3, 2, 1, All Mountain with the
# cursor on All Mountain, and it wraps: exactly 3 ups is Peak 3. The
# autopilot goes on only at the race: in free ride it would hold the pad
# while the menus are driven.
$route = "down,a,$rights,a,ingame,w8000,start,w2500,down,w1000,a,w3000," +
         "up,w1000,up,w1000,up,w1000,a,w3000,a,w3000," +
         "down,w1000,down,w1000,a,w3000,a,w6000,ingame,w3000,a,w4000,a,w4000,a,w2000,autopilot"
$e = @{ RECOMP_RES = "1080"; RECOMP_AUTONAV = "keys:$route"
        RECOMP_LOG_LEVEL = "debug" }
foreach ($k in $Env.Keys) { $e[$k] = $Env[$k] }
& "$PSScriptRoot\live.ps1" start -Dir $Dir -Save allpeak -Env $e
$log = Join-Path $Dir "stderr.txt"
$t0 = Get-Date
while (((Get-Date) - $t0).TotalMinutes -lt $Minutes) {
    Start-Sleep -Seconds 15
    $txt = Get-Content $log -Raw -ErrorAction SilentlyContinue
    if ($txt -match "over the finish line" -or $txt -match "\[CRASH\] Access") { break }
}
$txt = Get-Content $log -Raw -ErrorAction SilentlyContinue
$fin = [regex]::Matches($txt, "over the finish line").Count
$crash = [regex]::Matches($txt, "\[CRASH\] Access").Count
$perf = [regex]::Matches($txt, "\[PERF\] last minute: ([^\r\n]*)") | ForEach-Object { $_.Groups[1].Value }
"All Peak Race: finished $fin, crashes $crash, $([int]((Get-Date) - $t0).TotalSeconds) s"
$perf | ForEach-Object { "  $_" }
& "$PSScriptRoot\live.ps1" stop -Dir $Dir
