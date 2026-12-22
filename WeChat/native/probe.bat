@echo off
echo STEP1
call "D:\app\emsdk\emsdk_env.bat" >nul 2>&1
echo STEP2
cd /d "%~dp0"
echo STEP3 cwd=%CD%
set FT=C:\project\Android_Studio\SMS3Dmap\app\src\main\cpp\freetype
echo STEP4 ft=%FT%
if not exist "build\obj" mkdir "build\obj"
echo STEP5
emcc --version >nul 2>&1
echo STEP6 emcc=%ERRORLEVEL%
