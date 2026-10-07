@echo off
setlocal
rem Usage: build.bat [Release|Debug] [--no-ui]   (run from WSL: cmd.exe /c build.bat)
set CFG=%1
if "%CFG%"=="" set CFG=Release
set VSDEV="C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\Tools\VsDevCmd.bat"
set CMAKE="C:\Program Files\CMake\bin\cmake.exe"
set NINJA="C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
call %VSDEV% -arch=amd64 -host_arch=amd64 >nul || exit /b 1
%CMAKE% -S . -B build\%CFG% -G Ninja -DCMAKE_BUILD_TYPE=%CFG% -DCMAKE_MAKE_PROGRAM=%NINJA% || exit /b 1
%CMAKE% --build build\%CFG% || exit /b 1
echo BUILD OK (%CFG%)
