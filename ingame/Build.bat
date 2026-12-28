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
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
if errorlevel 1 goto fail
cmake --build build --config Release
if errorlevel 1 goto fail
ctest --test-dir build -C Release --output-on-failure
if errorlevel 1 goto fail
echo Build successful: build\Release\dinput8.dll
echo Settings template: build\Release\MetroMoralTracker.ini
pause
exit /b 0
:fail
echo Build failed. Send the complete output.
pause
exit /b 1
