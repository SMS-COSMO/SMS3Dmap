@echo off
setlocal
cd /d "%~dp0"
if not exist "%~dp0dist\sms3d.js" (
  echo WebAssembly files are missing. Run build.bat first.
  pause
  exit /b 1
)
set "DIR=%~dp0"
if "%DIR:~-1%"=="\" set "DIR=%DIR:~0,-1%"
set "PY=%~dp0..\.tools\emsdk\python\3.13.3_64bit\python.exe"
if not exist "%PY%" set "PY=python"
echo Starting local server at http://localhost:8080/
start "SMS3Dmap HTTP Server" /min "%PY%" -m http.server 8080 --directory "%DIR%"
timeout /t 2 /nobreak >nul
start "" "http://localhost:8080/"
echo.
echo If the browser did not open, visit http://localhost:8080/ manually.
echo Keep the minimized SMS3Dmap HTTP Server window open while using the page.
exit /b 0
