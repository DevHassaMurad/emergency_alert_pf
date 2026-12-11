@echo off
rem ======================================================================
rem setup.bat - one-click first-time setup for MonitorEveryPart.
rem
rem What it does:
rem   1. Finds the MySQL / MariaDB command-line client (XAMPP, MySQL
rem      Server 8, or anything on the PATH).
rem   2. Asks for the database user and password.
rem   3. Creates the database from database\schema.sql.
rem   4. Writes config.ini with a new random jwt_secret.
rem
rem Works both in the project folder and in dist\MonitorEveryPart\.
rem ======================================================================

setlocal
cd /d "%~dp0"

echo.
echo ==============================================
echo   MonitorEveryPart - first-time setup
echo ==============================================
echo.

rem ---- 1. Find mysql.exe ------------------------------------------------
set "MYSQL_EXE="
for /f "delims=" %%m in ('where mysql 2^>nul') do if not defined MYSQL_EXE set "MYSQL_EXE=%%m"
if not defined MYSQL_EXE if exist "C:\xampp\mysql\bin\mysql.exe" set "MYSQL_EXE=C:\xampp\mysql\bin\mysql.exe"
if not defined MYSQL_EXE for /d %%d in ("C:\Program Files\MySQL\MySQL Server *") do if exist "%%d\bin\mysql.exe" set "MYSQL_EXE=%%d\bin\mysql.exe"
if not defined MYSQL_EXE for /d %%d in ("C:\Program Files\MariaDB *") do if exist "%%d\bin\mysql.exe" set "MYSQL_EXE=%%d\bin\mysql.exe"

if not defined MYSQL_EXE (
    echo Could not find mysql.exe.
    echo Install XAMPP ^(https://www.apachefriends.org^) or MySQL Server 8, start MySQL,
    echo then run this file again.
    goto failed
)
echo Using MySQL client: %MYSQL_EXE%
echo.

rem ---- 2. Ask for the login --------------------------------------------
set "DB_USER=root"
set /p "DB_USER=MySQL user [root]: "

rem PowerShell reads the password without showing it on screen.
set "DB_PASS="
for /f "usebackq delims=" %%p in (`powershell -NoProfile -Command "$s = Read-Host 'MySQL password (just press Enter for XAMPP)' -AsSecureString; [Runtime.InteropServices.Marshal]::PtrToStringAuto([Runtime.InteropServices.Marshal]::SecureStringToBSTR($s))"`) do set "DB_PASS=%%p"

rem MYSQL_PWD passes the password to mysql.exe without putting it on the command line.
set "MYSQL_PWD=%DB_PASS%"

"%MYSQL_EXE%" -h 127.0.0.1 -P 3306 -u "%DB_USER%" -e "SELECT 1" >nul 2>nul
if errorlevel 1 (
    echo.
    echo Could not log in to MySQL on 127.0.0.1:3306.
    echo Check that MySQL is running ^(XAMPP Control Panel: Start next to MySQL^)
    echo and that the user name and password are correct.
    goto failed
)
echo Connected to MySQL.
echo.

rem ---- 3. Create the database ------------------------------------------
echo WARNING: this deletes the database "monitor_every_part" if it already exists
echo and creates it again with sample areas, sensors, units and staff.
choice /c YN /m "Create the database now"
if errorlevel 2 (
    echo Skipped creating the database.
) else (
    "%MYSQL_EXE%" -h 127.0.0.1 -P 3306 -u "%DB_USER%" < "database\schema.sql"
    if errorlevel 1 (
        echo Creating the database failed. Read the message above.
        goto failed
    )
    echo Database created.
)
echo.

rem ---- 4. Write config.ini ---------------------------------------------
if exist config.ini (
    choice /c YN /m "config.ini already exists. Replace it"
    if errorlevel 2 goto done
)

rem PowerShell writes the file so special characters in the password are kept exactly.
set "DB_USER_FOR_PS=%DB_USER%"
powershell -NoProfile -Command ^
  "$secret = -join ((48..57) + (65..90) + (97..122) | Get-Random -Count 48 | ForEach-Object {[char]$_});" ^
  "$lines = @('# MonitorEveryPart settings - created by setup.bat. Never share or commit this file.'," ^
  "'db_host=127.0.0.1', 'db_port=3306', ('db_user=' + $env:DB_USER_FOR_PS), ('db_password=' + $env:MYSQL_PWD)," ^
  "'db_name=monitor_every_part', ('jwt_secret=' + $secret), 'token_minutes=60');" ^
  "[IO.File]::WriteAllLines((Join-Path (Get-Location) 'config.ini'), $lines)"
if errorlevel 1 (
    echo Could not write config.ini.
    goto failed
)
echo config.ini written with a new random jwt_secret.

:done
echo.
echo Setup finished.
if exist MonitorEveryPart.exe (
    echo Double-click MonitorEveryPart.exe to start. The first start asks you to create the admin account.
) else (
    echo Build the app with build.bat, then run dist\MonitorEveryPart\MonitorEveryPart.exe.
)
echo.
pause
exit /b 0

:failed
echo.
echo Setup did not finish.
pause
exit /b 1
