@echo off
call "D:\app\emsdk\emsdk_env.bat" >nul 2>&1
cd /d "%~dp0"
emcc -c -O1 "src\include\SolTrack.c" -I src\include -o "%TEMP%\SolTrack_test.o" 2>&1 | more
llvm-nm "%TEMP%\SolTrack_test.o" 2>&1 | findstr /i "SolTrack"
echo NM_EXIT=%ERRORLEVEL%
