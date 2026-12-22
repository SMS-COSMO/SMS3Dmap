@echo off
call "D:\app\emsdk\emsdk_env.bat" >nul 2>&1
set PATH=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%
if not exist "C:\project\WeChatProjects\SMS3Dmap\native\build\freetype" mkdir "C:\project\WeChatProjects\SMS3Dmap\native\build\freetype"
emcmake cmake -S "C:\project\Android_Studio\SMS3Dmap\app\src\main\cpp\freetype" -B "C:\project\WeChatProjects\SMS3Dmap\native\build\freetype" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_BROTLI=ON -DFT_DISABLE_ZLIB=ON 2>&1
echo CMAKE_EXIT=%ERRORLEVEL%
cmake --build "C:\project\WeChatProjects\SMS3Dmap\native\build\freetype" -j 8 2>&1
echo BUILD_EXIT=%ERRORLEVEL%
