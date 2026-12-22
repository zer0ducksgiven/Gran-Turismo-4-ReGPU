# Two hidden copies of the game in GT Mode's menus, linked (docs/COOP-PLAN.md): each from its own copy of a memory
# card, with its own scripted input. -Shots are window pictures (the other player's pointer is drawn on the window).
param([string]$Out = "C:\GT4_cooptest\menus", [string]$HostInput = "", [string]$GuestInput = "", [string]$HostCard = "", [string]$GuestCard = "",
      [int]$Secs = 45, [string]$Shots = "20,30,40", [string]$Sim = "40,10,1", [int]$Port = 47613, [string]$Env = "", [string]$HostEnv = "", [string]$GuestEnv = "",
      [string]$Iso = "D:\GT4\SCUS-97328 (1.01).iso")
$exe = Join-Path (Split-Path -Parent $PSScriptRoot) "build\Release\gt4pc.exe"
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
    foreach ($k in $vars.Keys) { Set-Item "env:$k" $vars[$k] }
    Start-Process $exe -ArgumentList "--boot `"$Iso`"" -WorkingDirectory $dir -WindowStyle Hidden -PassThru
    foreach ($k in $vars.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }
}
foreach ($p in $runs) { if (-not $p.WaitForExit(($Secs + 60) * 1000)) { taskkill /PID $p.Id /T /F | Out-Null; "killed a copy that hung" } }
