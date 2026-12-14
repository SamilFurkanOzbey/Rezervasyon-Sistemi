@echo off
cd /d "%~dp0"
set "PATH=%PATH%;C:\msys64\mingw64\bin"

echo Derleniyor...
gcc -std=c99 -Wall -Wextra -g -I. main.c booking_engine.c kisi1_modul.c kisi2_modul.c -o rezervasyon.exe
if errorlevel 1 (
    echo.
    echo [HATA] Derleme basarisiz oldu!
    pause
    exit /b 1
)

cls
rezervasyon.exe
pause
