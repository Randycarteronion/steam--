@echo off
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64
rc icon.rc
cl /EHsc /std:c++17 /utf-8 /FeHQ_Remap.exe src\main.cpp /link User32.lib icon.res /SUBSYSTEM:CONSOLE
pause