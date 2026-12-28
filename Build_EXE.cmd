@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 goto python
py -3 -c "import sys; sys.exit(0)" >nul 2>nul
if errorlevel 1 goto python
py -3 build_exe.py
set "rc=%errorlevel%"
goto finish
:python
where python >nul 2>nul
if errorlevel 1 goto notfound
python build_exe.py
set "rc=%errorlevel%"
goto finish
:notfound
echo Auf dem BUILD-PC wurde kein Python gefunden.
echo Erforderlich: 64-Bit-Python 3.11 bis 3.14.
set "rc=1"
:finish
echo.
if "%rc%"=="0" echo Fertig: Fertig\Metro_Moral_Tracker.exe und Fertig\Metro_Moral_Tracker_Browser_Overlay.exe
if not "%rc%"=="0" echo Build fehlgeschlagen. Bitte Fehlermeldung kopieren.
pause
exit /b %rc%
