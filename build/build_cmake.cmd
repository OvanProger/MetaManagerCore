@echo off
setlocal
cd /d "%~dp0\.."

where cmake >nul 2>nul
if errorlevel 1 (
    echo ERROR: cmake was not found in PATH. 1>&2
    exit /b 1
)

cmake -S . -B obj\cmake -G Ninja
if errorlevel 1 exit /b 1
cmake --build obj\cmake %*
exit /b %errorlevel%
