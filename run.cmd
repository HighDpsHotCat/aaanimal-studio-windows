@echo off
setlocal
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "native\build.ps1" -IfNeeded
if errorlevel 1 goto :failed
start "" "%~dp0build\native\AAAnimalStudio.exe"
exit /b 0
:failed
echo C build failed. Visual Studio C++ Build Tools is required.
pause
exit /b 1
