@echo off
setlocal
cd /d "%~dp0"
set "PY=%~dp0..\.tools\emsdk\python\3.13.3_64bit\python.exe"
if not exist "%PY%" set "PY=python"
"%PY%" "%~dp0tools\sync_windows_assets.py" %*
if errorlevel 1 (
  echo.
  echo Sync failed. See the messages above.
  pause
  exit /b 1
)
echo.
echo Next: run deploy_github.bat to build and publish to GitHub Pages.
pause
exit /b 0
