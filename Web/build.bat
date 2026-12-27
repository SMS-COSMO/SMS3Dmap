@echo off
setlocal
set "EMSDK=%~dp0..\.tools\emsdk"
if not exist "%EMSDK%\upstream\emscripten\emcc.exe" (
  call "%EMSDK%\emsdk.bat" install latest || exit /b 1
  call "%EMSDK%\emsdk.bat" activate latest || exit /b 1
)
if not exist "%EMSDK%\.emscripten" call "%EMSDK%\emsdk.bat" activate latest || exit /b 1
call "%EMSDK%\emsdk_env.bat" >nul
set "PATH=%EMSDK%\python\3.13.3_64bit;%EMSDK%\node\24.19.0_64bit;%PATH%"
pushd "%~dp0"
if not exist build mkdir build
rem Sync official data assets (location/region/shaders/textures/font) from the Windows project first.
"%EMSDK%\python\3.13.3_64bit\python.exe" tools\sync_windows_assets.py || exit /b 1
rem Pack assets into build\web-assets.lzma with maximum LZMA compression (decoded in C++ at runtime)
"%EMSDK%\python\3.13.3_64bit\python.exe" tools\pack_assets.py || exit /b 1
"%EMSDK%\python\3.13.3_64bit\python.exe" "%EMSDK%\upstream\emscripten\emcc.py" -O2 -DNDEBUG -Isrc -c src/SolTrack.c -o build/SolTrack.o || exit /b 1
"%EMSDK%\python\3.13.3_64bit\python.exe" "%EMSDK%\upstream\emscripten\emcc.py" -O2 -DNDEBUG -Isrc -c src/lz4.c -o build/lz4.o || exit /b 1
"%EMSDK%\python\3.13.3_64bit\python.exe" "%EMSDK%\upstream\emscripten\emcc.py" -O2 -DNDEBUG -Isrc -c src/third_party/lzma/LzmaDec.c -o build/LzmaDec.o || exit /b 1
"%EMSDK%\python\3.13.3_64bit\python.exe" "%EMSDK%\upstream\emscripten\em++.py" -std=c++20 -O2 -DNDEBUG -DSMS_WEB=1 -fexceptions -Wno-unqualified-std-cast-call -Isrc ^
  src/SMS3Dmap.cpp src/smol-atlas.cpp src/solar_track.cpp build/SolTrack.o build/lz4.o build/LzmaDec.o ^
  -sUSE_FREETYPE=1 -sUSE_WEBGL2=1 -sFULL_ES3=1 -sFORCE_FILESYSTEM=1 ^
  -lidbfs.js ^
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=268435456 -sMAXIMUM_MEMORY=2147483648 -sSTACK_SIZE=8388608 ^
  -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,FS ^
  -sEXPORTED_FUNCTIONS=_main,_web_frame,_web_touch,_web_pointer,_web_wheel,_web_key,_web_release_keys,_web_open_page,_web_page,_web_text_input,_web_get_text,_web_text_submit,_web_text_cancel,_web_import_result,_web_debug_state,_web_resize,_web_enhanced_install ^
  --pre-js pre.js ^
  --preload-file build/web-assets.lzma@/bundle/web-assets.lzma ^
  -o dist/sms3d.js
if errorlevel 1 exit /b 1
copy /Y "build\web-enhanced.lzma" "dist\web-enhanced.lzma" >nul || exit /b 1
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
