@echo off
rem 把 VS 端 SMS3Dmap 的代码/资源同步到 Android 工程
rem 直接把要额外同步的路径作为参数传进来即可，例如：copy_to_android.bat shaders region
chcp 65001 >nul
python "%~dp0copy_to_android.py" %*
if errorlevel 1 pause
