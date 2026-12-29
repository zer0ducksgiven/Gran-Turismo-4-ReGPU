# Two hidden copies of the game in GT Mode's menus, linked (docs/COOP-PLAN.md): each from its own copy of a memory
# card, with its own scripted input. -Shots are window pictures (the other player's pointer is drawn on the window).
param([string]$Out = "C:\GT4_cooptest\menus", [string]$HostInput = "", [string]$GuestInput = "", [string]$HostCard = "", [string]$GuestCard = "",
      [int]$Secs = 45, [string]$Shots = "20,30,40", [string]$Sim = "40,10,1", [int]$Port = 47613, [string]$Env = "", [string]$HostEnv = "", [string]$GuestEnv = "",
      [switch]$Uncapped, [string]$Iso = "D:\GT4\SCUS-97328 (1.01).iso")
$exe = Join-Path (Split-Path -Parent $PSScriptRoot) "build\Release\gt4pc.exe"
# Capped at 60 fps and small, so that test copies leave the PC usable; -Uncapped is for performance tests only
function Write-LightIni($dir, $from) {
    if (-not $from) { $from = Join-Path (Split-Path -Parent $exe) "gt4.ini" }
    $lines = @(if (Test-Path $from) { Get-Content $from })
    if (-not $Uncapped) { $lines += "max_fps = 60", "width = 640", "height = 480", "fullscreen = false", "render_scale = 1" }
    $ini = Join-Path $dir "gt4.ini"
    $lines | Set-Content -Encoding ascii $ini
    $ini
}
Get-ChildItem env: | Where-Object Name -like "GT4_*" | ForEach-Object { Remove-Item "env:$($_.Name)" }
$runs = foreach ($who in "host", "join") {
    $first = $who -eq "host"
    $dir = Join-Path $Out $who
    New-Item -ItemType Directory -Force "$dir\mc\port0" | Out-Null
    $card = if ($first) { $HostCard } else { $GuestCard }
    if ($card) { Copy-Item -Recurse -Force (Join-Path $card "*") "$dir\mc\port0" }
    $vars = @{ GT4_HIDDEN = "1"; GT4_DISCORD = "0"; GT4_MEMCARD = "$dir\mc\port0"; GT4_MOVIE_CUT = "8"; GT4_COOP = "${who}:127.0.0.1:$Port"; GT4_COOP_SIM = $Sim; GT4_COOP_LOG = "1"
               GT4_RUN_SECONDS = "$Secs"; GT4_SHOT = $Shots; GT4_SHOT_WIN = "1"; GT4_RENDER_SCALE = "1"; GT4_INPUT = $(if ($first) { $HostInput } else { $GuestInput }) }
    foreach ($pair in ("$Env;" + $(if ($first) { $HostEnv } else { $GuestEnv })) -split ";") { if ($pair) { $k, $v = $pair -split "=", 2; $vars[$k] = $v } }
    $vars["GT4_INI"] = Write-LightIni $dir $vars["GT4_INI"]
    foreach ($k in $vars.Keys) { Set-Item "env:$k" $vars[$k] }
    Start-Process $exe -ArgumentList "--boot `"$Iso`"" -WorkingDirectory $dir -WindowStyle Hidden -PassThru
    foreach ($k in $vars.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
}
foreach ($p in $runs) { if (-not $p.WaitForExit(($Secs + 60) * 1000)) { taskkill /PID $p.Id /T /F | Out-Null; "killed a copy that hung" } }
