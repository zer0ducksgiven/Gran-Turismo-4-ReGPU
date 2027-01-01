@echo off
rem Compiles src/host/rt_reflect.hlsl (ray-traced reflections on the cars: shader model 6.5, inline ray queries) into
rem src/host/rt_reflect_vs.h, rt_reflect_ps.h and rt_shade_ps.h with the Windows SDK's dxc. Run after changing the .hlsl; the headers are kept in the tree.
setlocal
set DXC=
for /d %%v in ("%ProgramFiles(x86)%\Windows Kits\10\bin\10.*") do if exist "%%v\x86\dxc.exe" set DXC=%%v\x86\dxc.exe
if "%DXC%"=="" (echo dxc.exe not found in the Windows SDK & exit /b 1)
set SRC=%~dp0..\src\host\rt_reflect.hlsl
set OUT=%~dp0..\src\host
"%DXC%" -nologo -T vs_6_5 -E VSMain -O3 -Fh "%OUT%\rt_reflect_vs.h" -Vn kRtReflectVS "%SRC%" || exit /b 1
"%DXC%" -nologo -T ps_6_5 -E RtPS -O3 -Fh "%OUT%\rt_reflect_ps.h" -Vn kRtReflectPS "%SRC%" || exit /b 1
"%DXC%" -nologo -T ps_6_5 -E ShadePS -O3 -Fh "%OUT%\rt_shade_ps.h" -Vn kRtShadePS "%SRC%" || exit /b 1
echo built rt_reflect_vs.h, rt_reflect_ps.h, rt_shade_ps.h
