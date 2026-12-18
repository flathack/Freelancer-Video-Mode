@echo off
setlocal
cd /d "%~dp0"
if not exist build_msvc mkdir build_msvc
if not exist release\EXE mkdir release\EXE

cmake -S . -B build_msvc -A Win32
if errorlevel 1 exit /b 1
cmake --build build_msvc --config Release
if errorlevel 1 exit /b 1
copy /Y build_msvc\Release\VideoMode.dll release\EXE\VideoMode.dll
echo Built: release\EXE\VideoMode.dll
