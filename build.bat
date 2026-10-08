@echo off
setlocal
rem Usage: build.bat [Release|Debug] [--no-ui]   (run from WSL: cmd.exe /c build.bat)
set CFG=%1
if "%CFG%"=="" set CFG=Release
set VSDEV="C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\Tools\VsDevCmd.bat"
set CMAKE="C:\Program Files\CMake\bin\cmake.exe"
set NINJA="C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if "%VCPKG_ROOT%"=="" set VCPKG_ROOT=D:\SDKs\vcpkg
call %VSDEV% -arch=amd64 -host_arch=amd64 >nul || exit /b 1
%CMAKE% -S . -B build\%CFG% -G Ninja -DCMAKE_BUILD_TYPE=%CFG% -DCMAKE_MAKE_PROGRAM=%NINJA% -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows-static-md || exit /b 1
rem A host (REAPER) holding the installed DLL blocks JUCE's post-build copy; Windows allows renaming a loaded DLL, so move it aside.
del "%LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3\Contents\x86_64-win\ShiftKey.vst3.locked" >nul 2>nul
ren "%LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3\Contents\x86_64-win\ShiftKey.vst3" ShiftKey.vst3.locked 2>nul
%CMAKE% --build build\%CFG% || exit /b 1
if not exist "%LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3\Contents\x86_64-win\ShiftKey.vst3" ren "%LOCALAPPDATA%\Programs\Common\VST3\ShiftKey.vst3\Contents\x86_64-win\ShiftKey.vst3.locked" ShiftKey.vst3 2>nul
echo BUILD OK (%CFG%)
