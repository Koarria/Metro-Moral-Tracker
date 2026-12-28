@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 goto python
py -3 live_tracker.py
goto end
:python
python live_tracker.py
:end
pause
