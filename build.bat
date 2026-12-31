@echo off
cd /d "%~dp0"
windres TempClip.rc -O coff -o "%TEMP%\TempClip-icons.o" || exit /b 1
g++ main.cpp "%TEMP%\TempClip-icons.o" -std=c++17 -O2 -Wall -Wextra -municode -mwindows -static -s -lgdi32 -luser32 -lshell32 -ladvapi32 -o TempClip.exe
exit /b %errorlevel%
