# Three to six hidden copies of the game in one co-op session (docs/COOP-PLAN.md): seat 0 hosts, the others join it.
#   powershell -ExecutionPolicy Bypass -File tools\coop_many.ps1 -Players 3 -Secs 90 -Shots 40,60            one direct race
#   ... -Open 45:label -Env0 "GT4_INPUT=..." : GT Mode, on copies of a save; that copy opens the event, the others join by themselves
# -Env for all copies, -Env0 to -Env5 for one, "NAME=value;NAME=value". Each copy's log and pictures: -Out\p0, p1...
param([string]$Out = "C:\GT4_cooptest\many", [int]$Players = 3, [int]$Secs = 90, [string]$Shots = "60", [string]$Sim = "40,10,1", [int]$Port = 47620,
      [string]$Course = "tsukuba", [string]$Cars = "ka_01,ka_01,ka_01,ka_01,ka_01,ka_01", [string]$Open = "", [int]$Opener = 0, [switch]$Menus, [string]$Card = "",
      [string]$Env = "", [string]$Env0 = "", [string]$Env1 = "", [string]$Env2 = "", [string]$Env3 = "", [string]$Env4 = "", [string]$Env5 = "",
      [string]$Iso = "D:\GT4\SCUS-97328 (1.01).iso")
$exe = Join-Path (Split-Path -Parent $PSScriptRoot) "build\Release\gt4pc.exe"
if (-not $Card) { $Card = if ($Menus -or $Open) { "D:\GT4\build\Release\memcard\port0" } else { "D:\GT4\port_mc_ref\port0" } }
Get-ChildItem env: | Where-Object Name -like "GT4_*" | ForEach-Object { Remove-Item "env:$($_.Name)" }
$own = @($Env0, $Env1, $Env2, $Env3, $Env4, $Env5)
$names = "Ann", "Ben", "Cat", "Dan", "Eve", "Fay"
$car = $Cars -split ","
$runs = foreach ($i in 0..($Players - 1)) {
    $dir = Join-Path $Out "p$i"
    New-Item -ItemType Directory -Force "$dir\mc\port0" | Out-Null
    Copy-Item -Recurse -Force (Join-Path $Card "*") "$dir\mc\port0"
    $vars = @{ GT4_HIDDEN = "1"; GT4_DISCORD = "0"; GT4_MEMCARD = "$dir\mc\port0"; GT4_COOP = "$(if ($i) { 'join' } else { 'host' }):127.0.0.1:$Port"; GT4_COOP_SEAT = "$i"; GT4_COOP_NAME = $names[$i]
               GT4_COOP_SIM = $Sim; GT4_COOP_LOG = "1"; GT4_RUN_SECONDS = "$Secs"; GT4_SHOT = $Shots; GT4_SHOT_WIN = "1"; GT4_RENDER_SCALE = "1"; GT4_MOVIE_CUT = "8" }
    if ($Menus -or $Open) {
        if ($Open) { if ($i -eq $Opener) { $vars["GT4_COOP_OPEN"] = $Open }; $vars["GT4_COOP_JOIN"] = "play"; $vars["GT4_AUTODRIVE"] = "1" }
    } else { $vars["GT4_DIRECT_RACE"] = "$Course,$($car[$i % $car.Count])"; $vars["GT4_COOP_PLAYERS"] = "$Players"; $vars["GT4_AUTODRIVE"] = "1"; $vars["GT4_START_TYPE"] = "2" }
    foreach ($pair in ("$Env;" + $own[$i]) -split ";") { if ($pair) { $k, $v = $pair -split "=", 2; $vars[$k] = $v } }
    foreach ($k in $vars.Keys) { Set-Item "env:$k" $vars[$k] }
    Start-Process $exe -ArgumentList "--boot `"$Iso`"" -WorkingDirectory $dir -WindowStyle Hidden -PassThru
    foreach ($k in $vars.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
}
foreach ($p in $runs) { if (-not $p.WaitForExit(($Secs + 90) * 1000)) { taskkill /PID $p.Id /T /F | Out-Null; "killed a copy that hung" } }
