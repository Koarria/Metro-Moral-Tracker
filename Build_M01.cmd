@echo off
setlocal
cd /d "%~dp0"
echo Metro Exodus Ingame M01 - Windows x64 DLL bauen
where cmake.exe >nul 2>nul
if not errorlevel 1 goto cmake
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto missing
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%I"
if not defined VSPATH goto missing
set "PATH=%VSPATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
where cmake.exe >nul 2>nul
if errorlevel 1 goto missing
:cmake
echo [1/3] CMake-Konfiguration und Abhaengigkeiten
cmake -S . -B _build -A x64
if errorlevel 1 goto failure
echo [2/3] Kompilieren
cmake --build _build --config Release --parallel
if errorlevel 1 goto failure
echo [3/3] Tests
ctest --test-dir _build -C Release --output-on-failure
if errorlevel 1 goto failure
if not exist "_build\Release\dinput8.dll" goto failure
if not exist "Fertig" mkdir "Fertig"
copy /y "_build\Release\dinput8.dll" "Fertig\dinput8.dll" >nul
if errorlevel 1 goto failure
copy /y "MetroExodusMoralTracker.ini" "Fertig\MetroExodusMoralTracker.ini" >nul
if errorlevel 1 goto failure
if not exist "Fertig\licenses" mkdir "Fertig\licenses"
copy /y "_build\Release\licenses\*.txt" "Fertig\licenses\" >nul
if errorlevel 1 goto failure
copy /y "START_HIER.txt" "Fertig\START_HIER.txt" >nul
echo.
echo BUILD ERFOLGREICH: Fertig\dinput8.dll
echo Spielordner wird NICHT automatisch geaendert.
pause
exit /b 0
:missing
echo CMake oder Visual Studio C++ x64 fehlt. Visual Studio Installer pruefen.
goto failure
:failure
echo BUILD FEHLGESCHLAGEN. Eine vorhandene alte DLL nicht als neuen Build verwenden.
echo Bitte die Fehlermeldung kopieren.
pause
exit /b 1
