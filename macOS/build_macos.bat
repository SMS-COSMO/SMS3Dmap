@echo off
setlocal
pushd "%~dp0"
python tools\build_macos.py %*
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
