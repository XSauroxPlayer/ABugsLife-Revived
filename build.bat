@echo off
rem Builds wrapper\build\ddraw\Release\ddraw.dll and wrapper\build\launcher\Release\BugsLife.exe (32-bit).
rem Needs Visual Studio 2022 with the C++ desktop tools.
setlocal
set "CMAKE=%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE%" set CMAKE=cmake
cd /d "%~dp0"
if not exist wrapper\build\CMakeCache.txt (
    "%CMAKE%" -S wrapper -B wrapper\build -A Win32 || exit /b 1
)
"%CMAKE%" --build wrapper\build --config Release --target ddraw launcher -- /m /v:minimal || exit /b 1
echo wrapper\build\ddraw\Release\ddraw.dll
echo wrapper\build\launcher\Release\BugsLife.exe
