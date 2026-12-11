@echo off
rem ======================================================================
rem make_pdfs.bat - prints the HTML manuals in this folder to PDF using
rem Microsoft Edge (headless mode). No other software is needed.
rem Output: docs\MonitorEveryPart_User_Manual.pdf
rem         docs\MonitorEveryPart_Technical_Documentation.pdf
rem ======================================================================

setlocal
cd /d "%~dp0"

set "EDGE=%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"
if not exist "%EDGE%" set "EDGE=%ProgramFiles%\Microsoft\Edge\Application\msedge.exe"
if not exist "%EDGE%" (
    echo Microsoft Edge was not found.
    exit /b 1
)

call :print user_manual.html     MonitorEveryPart_User_Manual.pdf
call :print technical_guide.html MonitorEveryPart_Technical_Documentation.pdf
echo Done. The PDFs are in the docs folder.
exit /b 0

rem Prints one HTML file (%1) to ..\%2
:print
echo Creating %2 ...
"%EDGE%" --headless=new --disable-gpu --no-pdf-header-footer --run-all-compositor-stages-before-draw ^
    --print-to-pdf="%~dp0..\%2" "file:///%~dp0%1"
exit /b 0
