@echo off
setlocal
cd /d "%~dp0"
set "PY=%~dp0..\.tools\emsdk\python\3.13.3_64bit\python.exe"
if not exist "%PY%" set "PY=python"
"%PY%" "%~dp0tools\deploy_github.py" %*
if errorlevel 1 (
  echo.
  echo Deploy failed. See the messages above.
  pause
  exit /b 1
)
echo.
pause
exit /b 0
