@echo off
REM 日程管理工具 - 编译脚本 (GUI 版)
REM 直接双击运行此文件即可编译

echo 正在编译日程管理工具 (GUI 版)...
gcc -o schedule.exe schedule.c -mwindows -lcomctl32 -O2
if %errorlevel% equ 0 (
    echo.
    echo 编译成功！输出文件: schedule.exe
    echo.
    echo 双击 schedule.exe 即可运行
) else (
    echo.
    echo 编译失败，请确保已安装 MinGW-w64 (gcc)
    echo 下载: https://www.mingw-w64.org/
)
pause
