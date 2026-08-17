@echo off
setlocal
cd /d "%~dp0\.."

where gcc >nul 2>nul
if errorlevel 1 (
    echo ERROR: gcc was not found in PATH. 1>&2
    exit /b 1
)

set "OBJ_DIR=obj\example_2"
set "CFLAGS=-std=gnu11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Isource"

if not exist "%OBJ_DIR%\source\metacore" mkdir "%OBJ_DIR%\source\metacore"
if errorlevel 1 exit /b 1
if not exist "%OBJ_DIR%\source\modules\metadata_core" mkdir "%OBJ_DIR%\source\modules\metadata_core"
if errorlevel 1 exit /b 1
if not exist "%OBJ_DIR%\source\modules\example_values" mkdir "%OBJ_DIR%\source\modules\example_values"
if not exist "%OBJ_DIR%\source\modules\example_randomizer" mkdir "%OBJ_DIR%\source\modules\example_randomizer"
if not exist "bin" mkdir "bin"

gcc %CFLAGS% -c source\example_2_main.c -o "%OBJ_DIR%\source\example_2_main.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\metacore\metadata.c -o "%OBJ_DIR%\source\metacore\metadata.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\metacore\interfaces.c -o "%OBJ_DIR%\source\metacore\interfaces.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\metacore\module_manager.c -o "%OBJ_DIR%\source\metacore\module_manager.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\metadata_core\metadata_core.c -o "%OBJ_DIR%\source\modules\metadata_core\metadata_core.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\example_values\example_values.c -o "%OBJ_DIR%\source\modules\example_values\example_values.o"
if errorlevel 1 exit /b 1
gcc %CFLAGS% -c source\modules\example_randomizer\example_randomizer.c -o "%OBJ_DIR%\source\modules\example_randomizer\example_randomizer.o"
if errorlevel 1 exit /b 1

gcc "%OBJ_DIR%\source\example_2_main.o" "%OBJ_DIR%\source\metacore\metadata.o" "%OBJ_DIR%\source\metacore\interfaces.o" "%OBJ_DIR%\source\metacore\module_manager.o" "%OBJ_DIR%\source\modules\metadata_core\metadata_core.o" "%OBJ_DIR%\source\modules\example_values\example_values.o" "%OBJ_DIR%\source\modules\example_randomizer\example_randomizer.o" -o "bin\example_2.exe"
if errorlevel 1 exit /b 1

echo Built bin\example_2.exe
exit /b 0
