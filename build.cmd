@echo off
rem Configure and build gt4pc (32-bit, Ninja). Usage: build.cmd [Debug|Release]
rem Uses clang-cl when Visual Studio's "C++ Clang tools" component is installed, else MSVC cl.
setlocal
set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Release
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "tokens=*" %%i in ('call "%VSWHERE%" -latest -products * -property installationPath') do set "VS=%%i"
if not exist "%VS%\VC\Auxiliary\Build\vcvarsall.bat" (
    echo Visual Studio 2022 Build Tools with the C++ workload are required.
    exit /b 1
)
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
set "CC_ARGS=-DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl"
if exist "%VS%\VC\Tools\Llvm\bin\clang-cl.exe" set "CC_ARGS=-DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32"
rem lld-link (tools\llvm, docs\GAME-BUILD.md) links the game library; MSVC's link.exe when it is absent.
set "LINKER_ARGS="
if exist "%~dp0tools\llvm\bin\lld-link.exe" set "LINKER_ARGS=-DCMAKE_LINKER=%~dp0tools\llvm\bin\lld-link.exe"
if not exist "build\%CONFIG%\CMakeCache.txt" (
    cmake -S . -B "build\%CONFIG%" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% %CC_ARGS% %LINKER_ARGS% || exit /b 1
)
cmake --build "build\%CONFIG%" || exit /b 1
