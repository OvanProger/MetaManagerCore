@echo off
setlocal
cd /d "%~dp0\.."

where mingw32-make >nul 2>nul
if not errorlevel 1 (
    set "MAKE_TOOL=mingw32-make"
) else (
    where make >nul 2>nul
    if errorlevel 1 (
        echo ERROR: mingw32-make or make was not found in PATH. 1>&2
        exit /b 1
    )
    set "MAKE_TOOL=make"
)

echo Using %MAKE_TOOL%
%MAKE_TOOL% -f build\Makefile %*
exit /b %errorlevel%
