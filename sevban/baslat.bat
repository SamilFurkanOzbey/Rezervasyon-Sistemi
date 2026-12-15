@echo off
cd /d "%~dp0"
set "PATH=%PATH%;C:\msys64\mingw64\bin"

echo Derleniyor...
gcc -std=c99 -Wall -Wextra -g -I. main.c booking_engine.c kisi1_modul.c kisi2_modul.c salon_paneli.c -o rezervasyon.exe
if errorlevel 1 (
    echo.
    echo [HATA] Derleme basarisiz oldu!
    pause
    exit /b 1
)

rem --- GUI penceresi (salon_gui.html) ---
rem Program her komuttan sonra gui_durum.js dosyasini yazar, pencere onu okur.
rem Edge varsa adres cubugu olmayan ayri bir uygulama penceresi olarak acilir.
if exist gui_durum.js del gui_durum.js
set "GUI=%~dp0salon_gui.html"
set "GUI_URL=file:///%GUI:\=/%"
set "EDGE=%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"
if not exist "%EDGE%" set "EDGE=%ProgramFiles%\Microsoft\Edge\Application\msedge.exe"
if exist "%EDGE%" (
    start "" "%EDGE%" --app="%GUI_URL%" --window-size=1280,820
) else (
    start "" "%GUI%"
)

cls
rezervasyon.exe
pause
