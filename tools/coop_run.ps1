# Two hidden copies of the game racing each other on this PC (docs/COOP-PLAN.md), each in its own folder with a
# copy of the reference memory card:
#   powershell -ExecutionPolicy Bypass -File tools\coop_run.ps1 -Out C:\GT4_cooptest\a [-Sim 40,10,2] [-Secs 90]
# -Sim: one-way delay, jitter (ms) and loss (%) of what each copy sends. -Env: more variables for both ("A=1;B=2"),
# -HostEnv / -GuestEnv for one. Each folder gets gt4.log, trace.bin (tools\coop_compare.py) and the shots.
param([string]$Out, [string]$Sim = "0,0,0", [int]$Secs = 100, [string]$Shots = "45,60,75", [string]$Course = "nurburgring",
      [string]$HostCar = "ka_01", [string]$GuestCar = "ka_01", [string]$Env = "", [string]$HostEnv = "", [string]$GuestEnv = "",
      [int]$Port = 47611, [int]$GuestSecs = 0, [string]$Iso = "D:\GT4\SCUS-97328 (1.01).iso", [string]$Card = "D:\GT4\port_mc_ref\port0")
$exe = Join-Path (Split-Path -Parent $PSScriptRoot) "build\Release\gt4pc.exe"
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
    $vars = ($set.Split(";") | Where-Object { $_ } | ForEach-Object { "set $_&& " }) -join ""
    $runs += Start-Process cmd -ArgumentList "/c `"cd /d `"$dir`" && $vars`"$exe`" --boot `"$Iso`"`"" -WindowStyle Hidden -PassThru
}
$runs | Wait-Process
