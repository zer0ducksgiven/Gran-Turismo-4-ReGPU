# Two hidden copies of the game racing each other on this PC (docs/COOP-PLAN.md), each in its own folder with a
# copy of the reference memory card:
#   powershell -ExecutionPolicy Bypass -File tools\coop_run.ps1 -Out C:\GT4_cooptest\a [-Sim 40,10,2] [-Secs 90]
# -Sim: one-way delay, jitter (ms) and loss (%) of what each copy sends. -Env: more variables for both ("A=1;B=2"),
# -HostEnv / -GuestEnv for one. Each folder gets gt4.log, trace.bin (tools\coop_compare.py) and the shots.
param([string]$Out, [string]$Sim = "0,0,0", [int]$Secs = 100, [string]$Shots = "45,60,75", [string]$Course = "nurburgring",
      [string]$HostCar = "ka_01", [string]$GuestCar = "ka_01", [string]$Env = "", [string]$HostEnv = "", [string]$GuestEnv = "",
      [int]$Port = 47611, [int]$GuestSecs = 0, [switch]$Uncapped, [string]$Iso = "D:\GT4\SCUS-97328 (1.01).iso", [string]$Card = "D:\GT4\port_mc_ref\port0")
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
$runs = @()
foreach ($who in "host", "join") {
    $dir = Join-Path $Out $who
    New-Item -ItemType Directory -Force (Join-Path $dir "mc") | Out-Null
    Copy-Item -Recurse -Force (Join-Path $Card "*") (Join-Path $dir "mc")
    $car = if ($who -eq "host") { $HostCar } else { $GuestCar }
    $s = if ($who -eq "join" -and $GuestSecs) { $GuestSecs } else { $Secs }
    $own = if ($who -eq "host") { $HostEnv } else { $GuestEnv }
    $set = "GT4_HIDDEN=1;GT4_RUN_SECONDS=$s;GT4_MEMCARD=$dir\mc;GT4_SHOT=$Shots;GT4_RENDER_SCALE=1;GT4_DIRECT_RACE=$Course,$car;GT4_DIRECT_EXIT=1;GT4_AUTODRIVE=1;" +
           "GT4_COOP=${who}:127.0.0.1:$Port;GT4_COOP_SIM=$Sim;GT4_COOP_LOG=1;GT4_PHYS_TRACE=$dir\trace.bin;$Env;$own"
    $ini = Write-LightIni $dir ($set.Split(";") | Where-Object { $_ -like "GT4_INI=*" } | Select-Object -Last 1 | ForEach-Object { $_.Substring(8) })
    $set += ";GT4_INI=$ini"
    $vars = ($set.Split(";") | Where-Object { $_ } | ForEach-Object { "set $_&& " }) -join ""
    $runs += Start-Process cmd -ArgumentList "/c `"cd /d `"$dir`" && $vars`"$exe`" --boot `"$Iso`"`"" -WindowStyle Hidden -PassThru
}
$runs | Wait-Process
