@echo off
setlocal
cd /d "%~dp0\.."

where gcc >nul 2>nul
if errorlevel 1 (
    echo ERROR: gcc was not found in PATH. 1>&2
    exit /b 1
)

set "OBJ_DIR=obj\manual"
set "CFLAGS=-std=gnu11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Isource"

if not exist "%OBJ_DIR%\source\metacore" mkdir "%OBJ_DIR%\source\metacore"
if errorlevel 1 exit /b 1
if not exist "%OBJ_DIR%\source\modules\metadata_core" mkdir "%OBJ_DIR%\source\modules\metadata_core"
if errorlevel 1 exit /b 1
if not exist "%OBJ_DIR%\source\modules\counter" mkdir "%OBJ_DIR%\source\modules\counter"
if not exist "%OBJ_DIR%\source\modules\monitor" mkdir "%OBJ_DIR%\source\modules\monitor"
if not exist "%OBJ_DIR%\source\modules\console" mkdir "%OBJ_DIR%\source\modules\console"
if not exist "%OBJ_DIR%\source\modules\cycle" mkdir "%OBJ_DIR%\source\modules\cycle"
if not exist "bin" mkdir "bin"

gcc %CFLAGS% -c source\example_1_main.c -o "%OBJ_DIR%\source\example_1_main.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\metacore\metadata.c -o "%OBJ_DIR%\source\metacore\metadata.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\metacore\interfaces.c -o "%OBJ_DIR%\source\metacore\interfaces.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\metacore\module_manager.c -o "%OBJ_DIR%\source\metacore\module_manager.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\metadata_core\metadata_core.c -o "%OBJ_DIR%\source\modules\metadata_core\metadata_core.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\counter\counter.c -o "%OBJ_DIR%\source\modules\counter\counter.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\monitor\monitor.c -o "%OBJ_DIR%\source\modules\monitor\monitor.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\console\console.c -o "%OBJ_DIR%\source\modules\console\console.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\cycle\cycle.c -o "%OBJ_DIR%\source\modules\cycle\cycle.o"
if errorlevel 1 exit /b 1

gcc "%OBJ_DIR%\source\example_1_main.o" "%OBJ_DIR%\source\metacore\metadata.o" "%OBJ_DIR%\source\metacore\interfaces.o" "%OBJ_DIR%\source\metacore\module_manager.o" "%OBJ_DIR%\source\modules\metadata_core\metadata_core.o" "%OBJ_DIR%\source\modules\counter\counter.o" "%OBJ_DIR%\source\modules\monitor\monitor.o" "%OBJ_DIR%\source\modules\console\console.o" "%OBJ_DIR%\source\modules\cycle\cycle.o" -o "bin\example_1.exe"
if errorlevel 1 exit /b 1

echo Built bin\example_1.exe
exit /b 0
