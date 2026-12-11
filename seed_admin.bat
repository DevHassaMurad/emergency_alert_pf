@echo off
rem Run after saving Database Connection settings in the application.
setlocal
cd /d "%~dp0"
set "APP_EXE=%CD%\MonitorEveryPart.exe"
if not exist "%APP_EXE%" set "APP_EXE=%CD%\dist\MonitorEveryPart\MonitorEveryPart.exe"
if not exist "%APP_EXE%" (
    echo Build the application with build_mingw.bat first.
    exit /b 1
)
start "" /wait "%APP_EXE%" --seed-admin
exit /b %errorlevel%
