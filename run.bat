@echo off
net session >nul 2>&1 || (
    echo 需要管理员权限，正在请求...
    powershell -Command "Start-Process '%~f0' -Verb RunAs"
    exit /b
)
cd /d "%~dp0"
HQ_Remap.exe
pause