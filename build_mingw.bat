@echo off
rem ======================================================================
rem build_mingw.bat - builds MonitorEveryPart with GCC from MSYS2 and puts
rem                   the exe + DLLs into dist\MonitorEveryPart\
rem
rem This is the EASY build: no Visual Studio, no Windows SDK, no vcpkg.
rem One-time install (about 1.5 GB):
rem   1. Install MSYS2 from https://www.msys2.org  (default folder C:\msys64,
rem      or set MSYS2_ROOT to another folder, e.g. set MSYS2_ROOT=D:\msys64)
rem   2. Open "MSYS2 UCRT64" and run:
rem      pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake
rem         mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-openssl
rem         mingw-w64-ucrt-x86_64-libmariadbclient mingw-w64-ucrt-x86_64-ntldd
rem Then double-click this file. A build takes about one minute.
rem The header-only jwt-cpp library is downloaded automatically the first time.
rem ======================================================================

setlocal
cd /d "%~dp0"

if "%MSYS2_ROOT%"=="" if exist "C:\msys64\ucrt64\bin\g++.exe" set "MSYS2_ROOT=C:\msys64"
if "%MSYS2_ROOT%"=="" if exist "D:\msys64\ucrt64\bin\g++.exe" set "MSYS2_ROOT=D:\msys64"
if "%MSYS2_ROOT%"=="" (
    echo ERROR: MSYS2 was not found in C:\msys64 or D:\msys64.
    echo Install it from https://www.msys2.org or set MSYS2_ROOT to its folder.
    goto failed
)
set "UCRT=%MSYS2_ROOT%\ucrt64\bin"
rem Put the MSYS2 compiler first on the PATH for this window only.
set "PATH=%UCRT%;%PATH%"

rem jwt-cpp (header-only, MIT licence) is not in MSYS2, so download it once.
rem curl and tar are built into Windows 10 and 11.
set "JWT_DIR=build-mingw\jwt-cpp-0.7.1"
if not exist "%JWT_DIR%\include\jwt-cpp\jwt.h" (
    echo Downloading jwt-cpp 0.7.1 ...
    if not exist build-mingw mkdir build-mingw
    curl -sSL -o build-mingw\jwt-cpp.tar.gz https://github.com/Thalhammer/jwt-cpp/archive/refs/tags/v0.7.1.tar.gz
    if errorlevel 1 goto failed
    tar -xzf build-mingw\jwt-cpp.tar.gz -C build-mingw
    if errorlevel 1 goto failed
)

echo.
echo [1/3] Configuring with CMake...
cmake -B build-mingw -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DJWT_CPP_INCLUDE_DIR="%CD%\%JWT_DIR%\include"
if errorlevel 1 goto failed

echo.
echo [2/3] Compiling...
cmake --build build-mingw --parallel 2
if errorlevel 1 goto failed

echo.
echo [3/3] Copying files to dist\MonitorEveryPart ...
if not exist dist\MonitorEveryPart mkdir dist\MonitorEveryPart
copy /y build-mingw\MonitorEveryPart.exe dist\MonitorEveryPart\ >nul

rem ntldd lists every DLL the exe needs; we copy the ones that come from MSYS2.
for /f "tokens=3" %%d in ('ntldd -R build-mingw\MonitorEveryPart.exe ^| findstr /i /c:"%MSYS2_ROOT%"') do copy /y "%%d" dist\MonitorEveryPart\ >nul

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
if exist config.ini copy /y config.ini dist\MonitorEveryPart\ >nul

echo.
echo Done! Run dist\MonitorEveryPart\MonitorEveryPart.exe
echo (First time: the app opens the three-step Initial Setup.)
exit /b 0

:failed
echo.
echo BUILD FAILED - read the messages above.
exit /b 1
