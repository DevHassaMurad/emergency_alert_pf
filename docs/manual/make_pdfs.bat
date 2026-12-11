@echo off
rem ======================================================================
rem make_pdfs.bat - prints the HTML manuals in this folder to PDF using
rem Microsoft Edge or Google Chrome (headless mode).
rem Output: docs\MonitorEveryPart_User_Manual.pdf
rem         docs\MonitorEveryPart_Technical_Documentation.pdf
rem         docs\MonitorEveryPart_Presentation_Flow.pdf
rem ======================================================================

setlocal
cd /d "%~dp0"

rem PDF_BROWSER can be set to a preferred installed browser before running.
if not defined PDF_BROWSER set "PDF_BROWSER=%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"
if not exist "%PDF_BROWSER%" set "PDF_BROWSER=%ProgramFiles%\Microsoft\Edge\Application\msedge.exe"
if not exist "%PDF_BROWSER%" set "PDF_BROWSER=%ProgramFiles%\Google\Chrome\Application\chrome.exe"
if not exist "%PDF_BROWSER%" set "PDF_BROWSER=%ProgramFiles(x86)%\Google\Chrome\Application\chrome.exe"
if not exist "%PDF_BROWSER%" (
    echo Microsoft Edge or Google Chrome was not found.
    exit /b 1
)

call :print user_manual.html     MonitorEveryPart_User_Manual.pdf
if errorlevel 1 exit /b 1
call :print technical_guide.html MonitorEveryPart_Technical_Documentation.pdf
if errorlevel 1 exit /b 1
call :print presentation_flow.html MonitorEveryPart_Presentation_Flow.pdf
if errorlevel 1 exit /b 1
echo Done. The PDFs are in the docs folder.
exit /b 0

rem Prints one HTML file (%1) to ..\%2
:print
echo Creating %2 ...
if not exist "%~dp0..\..\tmp\pdfs" mkdir "%~dp0..\..\tmp\pdfs"
set "PDF_TEMP=%~dp0..\..\tmp\pdfs\%~n2-%RANDOM%.pdf"
"%PDF_BROWSER%" --headless=new --disable-gpu --no-first-run --no-default-browser-check --no-pdf-header-footer --run-all-compositor-stages-before-draw ^
    --user-data-dir="%~dp0..\..\tmp\pdfs\browser-profile" ^
    --print-to-pdf="%PDF_TEMP%" "file:///%~dp0%1"
if not "%errorlevel%"=="0" exit /b 1
if not exist "%PDF_TEMP%" exit /b 1
move /y "%PDF_TEMP%" "%~dp0..\%2" >nul
if not "%errorlevel%"=="0" exit /b 1
exit /b 0
