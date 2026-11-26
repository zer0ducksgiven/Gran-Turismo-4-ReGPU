# Race smoke test: boots the port hidden into races and fails when the track is missing (a frame mostly black).
#   powershell -ExecutionPolicy Bypass -File tools\race_check.ps1 [-Scale 1] [-Out D:\GT4\sw_racecheck]
# Two runs on a scratch copy of the reference memory card (port_mc_ref; never the user's own cards):
#   race:    --race (GT4_BOOT_RACE): Cross through Arcade to the Nurburgring race, shots once it runs
#   attract: no input, the title's attract replay (Bentley at the Paris street circuit, at night: its
#            full-screen passes read the target back, which once blacked out the whole track)
# Exit code 0 when every shot shows a track, 1 otherwise; contact sheets in each run's folder.
param([double]$Scale = 1, [string]$Out = "D:\GT4\sw_racecheck")

$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root "build\Release\gt4pc.exe"
$iso = Join-Path $root "SCUS-97328 (1.01).iso"
$card = Join-Path $root "port_mc_ref\port0"

function Invoke-Run([string]$Name, [int]$Secs, [string]$Shots, [string]$Env, [string]$GameArgs)
{
    $dir = Join-Path $Out $Name
    if (Test-Path $dir) { Get-ChildItem $dir -Filter "frame_*.png" | Remove-Item -Force }
    New-Item -ItemType Directory -Force (Join-Path $dir "mc") | Out-Null
    Copy-Item -Recurse -Force (Join-Path $card "*") (Join-Path $dir "mc")
    $cmd = "cd /d `"$dir`" && set GT4_HIDDEN=1&& set GT4_RUN_SECONDS=$Secs&& set GT4_MEMCARD=$dir\mc&& set GT4_RENDER_SCALE=$Scale&& set GT4_SHOT=$Shots&& $Env`"$exe`" --boot `"$iso`" $GameArgs"
    Start-Process cmd -ArgumentList "/c `"$cmd`"" -WindowStyle Hidden -Wait
    return $dir
}

$race = Invoke-Run "race" 72 "60,64,68" "" "--race"
$attract = Invoke-Run "attract" 56 "38,42,46,50,54" "set GT4_MOVIE_CUT=8&& " ""
py -3 -P (Join-Path $PSScriptRoot "race_check.py") $race $attract
exit $LASTEXITCODE
