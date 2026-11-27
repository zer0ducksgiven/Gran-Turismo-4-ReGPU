# One hidden autodrive race for physics traces (tools/phys_trace.py): --race into Arcade Nurburgring on a
# scratch copy of the reference card, the player's car handed to the AI (GT4_AUTODRIVE), every frame's
# car state written to <Out>\phys.bin.
#   powershell -ExecutionPolicy Bypass -File tools\phys_run.ps1 -Out D:\GT4\sw_phys1 [-Secs 140] [-Env "set GT4_PHYS_DIV=6&& "] [-Exe path]
param([string]$Out = "D:\GT4\sw_phys1", [int]$Secs = 140, [string]$Env = "", [string]$Exe = "", [int]$Frames = 7200)

$root = Split-Path -Parent $PSScriptRoot
if ($Exe -eq "") { $Exe = Join-Path $root "build\Release\gt4pc.exe" }
$iso = Join-Path $root "SCUS-97328 (1.01).iso"
$card = Join-Path $root "port_mc_ref\port0"
New-Item -ItemType Directory -Force (Join-Path $Out "mc") | Out-Null
Get-ChildItem $Out -Filter "frame_*.png" -ErrorAction SilentlyContinue | Remove-Item -Force
Copy-Item -Recurse -Force (Join-Path $card "*") (Join-Path $Out "mc")
$cmd = "cd /d `"$Out`" && set GT4_HIDDEN=1&& set GT4_RUN_SECONDS=$Secs&& set GT4_MEMCARD=$Out\mc&& set GT4_AUTODRIVE=1&& set GT4_PHYS_TRACE=$Out\phys.bin&& set GT4_PHYS_TRACE_FRAMES=$Frames&& set GT4_SHOT=70,100,130&& $Env`"$Exe`" --boot `"$iso`" --race"
Start-Process cmd -ArgumentList "/c `"$cmd`"" -WindowStyle Hidden -Wait
