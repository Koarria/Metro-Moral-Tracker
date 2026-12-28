@echo off
setlocal
cd /d "%~dp0"
where cmake >nul 2>&1 || (
 echo Open Developer PowerShell for VS 2026 and run .\Build.bat
 pause
 exit /b 1
)
where git >nul 2>&1 || (
 echo Git not found. Install Git for Windows and reopen PowerShell.
 pause
 exit /b 1
)
set "BUILD=build"
set "ENGLISH=OFF"
if /I "%~1"=="EN" (
 set "BUILD=build-en"
 set "ENGLISH=ON"
)
if not "%~1"=="" if /I not "%~1"=="DE" if /I not "%~1"=="EN" (
 echo Usage: Build.bat [DE or EN]
 exit /b 2
)
cmake -S . -B "%BUILD%" -G "Visual Studio 18 2026" -A x64 -DMETRO_HUD_ENGLISH=%ENGLISH%
if errorlevel 1 goto fail
cmake --build "%BUILD%" --config Release
if errorlevel 1 goto fail
ctest --test-dir "%BUILD%" -C Release --output-on-failure
if errorlevel 1 goto fail
echo Build successful: %BUILD%\Release\dinput8.dll
echo Settings template: %BUILD%\Release\MetroMoralTracker.ini
pause
exit /b 0
:fail
echo Build failed. Send the complete output.
pause
exit /b 1
