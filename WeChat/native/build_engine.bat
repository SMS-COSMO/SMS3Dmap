@echo off
setlocal
call "D:\app\emsdk\emsdk_env.bat" >nul 2>&1
cd /d "%~dp0"
set PY=C:\Users\dell\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe
"%PY%" sync_sources.py || exit /b 1
set FT=C:\project\Android_Studio\SMS3Dmap\app\src\main\cpp\freetype
if not exist "..\wasm" mkdir "..\wasm"
if not exist "build\obj" mkdir "build\obj"
call emcc -O2 -c src\lz4.c -o build\obj\lz4.o || exit /b 1
call emcc -O2 -I src\include -c src\include\SolTrack.c -o build\obj\SolTrack.o || exit /b 1
call emcc -O2 -c src\third_party\lzma\LzmaDec.c -o build\obj\LzmaDec.o || exit /b 1
call em++ -std=c++20 -O2 -fexceptions -DSMS_NO_THREADS -DSMS_WECHAT_GAME=1 ^
  -sDISABLE_EXCEPTION_CATCHING=0 ^
  -sUSE_WEBGL2=1 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3=1 ^
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=2097152 ^
  -sEXIT_RUNTIME=0 -sENVIRONMENT=web -sASSERTIONS=1 ^
  -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,FS -sMODULARIZE=1 -sEXPORT_NAME=createSMS3D -sEXPORT_ES6=0 ^
  -I src -I src\include -I "%FT%\include" ^
  -lz ^
  -o ..\wasm\sms3dmap.js ^
  src\SMS3Dmap.cpp src\smol-atlas.cpp src\include\solar_track.cpp ^
  build\obj\lz4.o build\obj\SolTrack.o build\obj\LzmaDec.o ^
  build\freetype\libfreetype.a
"%PY%" patch_glue.py ..\wasm\sms3dmap.js
echo ENGINE_BUILD_EXIT=%ERRORLEVEL%