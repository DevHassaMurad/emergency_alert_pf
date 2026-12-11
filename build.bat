@echo off
rem ======================================================================
rem build.bat - builds MonitorEveryPart and copies the exe + DLLs into
rem             dist\MonitorEveryPart\
rem Needs: Visual Studio 2022 (C++ workload), CMake, and VCPKG_ROOT set.
rem ======================================================================

setlocal
cd /d "%~dp0"

if "%VCPKG_ROOT%"=="" (
    echo ERROR: VCPKG_ROOT is not set. Example:  set VCPKG_ROOT=C:\vcpkg
    exit /b 1
)

echo.
echo [1/3] Configuring with CMake (first run downloads and builds libraries, this can take a while)...
cmake -B build -S . -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake"
if errorlevel 1 goto failed

echo.
echo [2/3] Building Release...
cmake --build build --config Release
if errorlevel 1 goto failed

echo.
echo [3/3] Copying files to dist\MonitorEveryPart ...
if not exist dist\MonitorEveryPart mkdir dist\MonitorEveryPart
copy /y build\Release\MonitorEveryPart.exe dist\MonitorEveryPart\ >nul
copy /y build\Release\*.dll dist\MonitorEveryPart\ >nul
copy /y config.ini.example dist\MonitorEveryPart\ >nul
copy /y setup.bat dist\MonitorEveryPart\ >nul
copy /y seed_admin.bat dist\MonitorEveryPart\ >nul
if exist docs\MonitorEveryPart_User_Manual.pdf copy /y docs\MonitorEveryPart_User_Manual.pdf dist\MonitorEveryPart\ >nul
if exist docs\MonitorEveryPart_Technical_Documentation.pdf copy /y docs\MonitorEveryPart_Technical_Documentation.pdf dist\MonitorEveryPart\ >nul
if exist docs\MonitorEveryPart_Presentation_Flow.pdf copy /y docs\MonitorEveryPart_Presentation_Flow.pdf dist\MonitorEveryPart\ >nul
if not exist dist\MonitorEveryPart\database mkdir dist\MonitorEveryPart\database
copy /y database\schema.sql dist\MonitorEveryPart\database\ >nul
copy /y database\sample_data.sql dist\MonitorEveryPart\database\ >nul
if not exist dist\MonitorEveryPart\database\migrations mkdir dist\MonitorEveryPart\database\migrations
copy /y database\migrations\*.sql dist\MonitorEveryPart\database\migrations\ >nul
rem Copy your local config.ini too, if you have one (it is never committed)
if exist config.ini copy /y config.ini dist\MonitorEveryPart\ >nul

echo.
echo Done! Run dist\MonitorEveryPart\MonitorEveryPart.exe
echo (First time: the app opens the three-step Initial Setup.)
exit /b 0

:failed
echo.
echo BUILD FAILED - read the messages above.
exit /b 1
