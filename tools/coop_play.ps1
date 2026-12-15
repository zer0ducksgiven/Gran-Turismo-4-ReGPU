# Try a shared race on one PC: you drive in a window, the computer drives the other player's car in a second,
# hidden copy of the game, over a simulated internet connection.
#   powershell -ExecutionPolicy Bypass -File tools\coop_play.ps1 [-Delay 40] [-Jitter 10] [-Loss 1] [-Course tsukuba] [-Car ka_01]
# -Delay is one way, in ms (40 is a round trip of 80, two homes in the same country or so). Your gt4.ini is read,
# never written; the memory card is a copy of the reference one. Closing your window ends the other copy too.
param([int]$Delay = 40, [int]$Jitter = 10, [int]$Loss = 1, [string]$Course = "tsukuba", [string]$Car = "ka_01", [string]$FriendCar = "ka_01",
      [switch]$Guest, [switch]$Hidden, [int]$Secs = 0, [string]$Ini = "", [int]$Port = 47612, [string]$Out = "C:\GT4_cooptest\play",
      [string]$Iso = "D:\GT4\SCUS-97328 (1.01).iso", [string]$Card = "D:\GT4\port_mc_ref\port0")
$exe = Join-Path (Split-Path -Parent $PSScriptRoot) "build\Release\gt4pc.exe"
Get-ChildItem env: | Where-Object Name -like "GT4_*" | ForEach-Object { Remove-Item "env:$($_.Name)" }
function Start-Copy([string]$Name, [hashtable]$Vars) {
    $dir = Join-Path $Out $Name
    New-Item -ItemType Directory -Force (Join-Path $dir "mc") | Out-Null
    Copy-Item -Recurse -Force (Join-Path $Card "*") (Join-Path $dir "mc")
    $Vars["GT4_MEMCARD"] = "$dir\mc"; $Vars["GT4_COOP_SIM"] = "$Delay,$Jitter,$Loss"; $Vars["GT4_COOP_LOG"] = "1"; $Vars["GT4_START_TYPE"] = "2"
    foreach ($k in $Vars.Keys) { Set-Item "env:$k" $Vars[$k] }
    $p = Start-Process $exe -ArgumentList "--boot `"$Iso`"" -WorkingDirectory $dir -PassThru
    foreach ($k in $Vars.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
    return $p
}
$mine, $theirs = if ($Guest) { "join", "host" } else { "host", "join" }
$you = @{ GT4_COOP = "${mine}:127.0.0.1:$Port"; GT4_DIRECT_RACE = "$Course,$Car" }
if ($Ini) { $copy = Join-Path $Out "gt4.ini"; New-Item -ItemType Directory -Force $Out | Out-Null; Copy-Item -Force $Ini $copy; $you["GT4_INI"] = $copy }
if ($Hidden) { $you["GT4_HIDDEN"] = "1"; $you["GT4_AUTODRIVE"] = "1" }
if ($Secs) { $you["GT4_RUN_SECONDS"] = "$Secs" }
$friend = Start-Copy "friend" @{ GT4_COOP = "${theirs}:127.0.0.1:$Port"; GT4_DIRECT_RACE = "$Course,$FriendCar"; GT4_HIDDEN = "1"; GT4_AUTODRIVE = "1"; GT4_RENDER_SCALE = "1" }
$game = Start-Copy "you" $you
$game.WaitForExit()
if (-not $friend.HasExited) { $friend.Kill() }
