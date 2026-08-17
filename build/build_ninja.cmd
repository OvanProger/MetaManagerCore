@echo off
setlocal
cd /d "%~dp0\.."

where ninja >nul 2>nul
if errorlevel 1 (
    echo ERROR: ninja was not found in PATH. 1>&2
    exit /b 1
)

ninja -f build\build.ninja %*
exit /b %errorlevel%
