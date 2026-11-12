@echo off
rem The Arcade route into a race, scripted in game seconds (vsyncs / 59.94):
rem   intro (cut by GT4_MOVIE_CUT) -> Arcade -> car -> course -> Driving Options -> race load.
rem Usage: tools\route_arcade.cmd [SPEED] [trace]
rem   SPEED  the PS2 clock multiplier (GT4_SPEED, default 4; 1 for real time, e.g. to compare timing)
rem   trace  also log every recompiled call (GT4_RECOMP_TRACE; slow, for crashes inside natives)
rem Output (gt4.log, frame_<t>.png) in port_arc4.
setlocal
set SPEED=%1
if "%SPEED%"=="" set SPEED=4
if not exist "%~dp0..\port_arc4" mkdir "%~dp0..\port_arc4"
cd /d "%~dp0..\port_arc4"
set GT4_SPEED=%SPEED%
set GT4_RUN_SECONDS=140
if not "%3"=="" set GT4_WATCH=%3
set GT4_MOVIE_CUT=8
set GT4_INPUT=20:cross,24:cross,28:cross,32:cross,36:cross,40:cross,44:cross,48:cross,58:cross,64:cross,70:cross,76:cross,82:cross,88:cross,94:cross,100:cross
set GT4_SHOT=56,62,68,74,80,86,92,98,104,110,116,122,128,134,139
if /i "%2"=="trace" set GT4_RECOMP_TRACE=1
"%~dp0..\build\Release\gt4pc.exe" --boot "%~dp0..\SCUS-97328 (1.01).iso"
