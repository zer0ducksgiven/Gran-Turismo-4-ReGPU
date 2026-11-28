@echo off
rem Builds the VU1 replay tool with MSVC and with tools\llvm clang-cl into build\vu1_replay.
rem Usage: build.cmd, then build\vu1_replay\replay_msvc.exe REC m.txt and replay_clang.exe REC c.txt; fc m.txt c.txt
setlocal
set "ROOT=%~dp0..\.."
for /f "tokens=*" %%i in ('call "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath') do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist "%ROOT%\build\vu1_replay" mkdir "%ROOT%\build\vu1_replay"
cd /d "%ROOT%\build\vu1_replay"
cl /nologo /O2 /EHsc -std:c++20 /MT /arch:SSE2 /DNDEBUG -D_CRT_SECURE_NO_WARNINGS "-I%ROOT%\src" "%ROOT%\tools\vu1_replay\replay.cpp" "%ROOT%\src\hal\vu1_gen.cpp" /Fe:replay_msvc.exe >msvc.log || (type msvc.log & exit /b 1)
"%ROOT%\tools\llvm\bin\clang-cl.exe" --target=i686-pc-windows-msvc -m32 -msse4.1 -fno-strict-aliasing /O2 /EHsc -std:c++20 /MT /DNDEBUG -D_CRT_SECURE_NO_WARNINGS "-I%ROOT%\src" "%ROOT%\tools\vu1_replay\replay.cpp" "%ROOT%\src\hal\vu1_gen.cpp" /Fe:replay_clang.exe || exit /b 1
echo built build\vu1_replay\replay_msvc.exe and replay_clang.exe
