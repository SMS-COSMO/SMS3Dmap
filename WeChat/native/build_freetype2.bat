@echo off
call "D:\app\emsdk\emsdk_env.bat" >nul 2>&1
cmake --build "C:\project\WeChatProjects\SMS3Dmap\native\build\freetype" -j 8 2>&1
echo BUILD_EXIT=%ERRORLEVEL%
