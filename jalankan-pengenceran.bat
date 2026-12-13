@echo off
chcp 65001 >nul
cd /d "%~dp0"

echo ============================================================
echo   KALKULATOR PENGENCERAN - C++
echo ============================================================
echo.

where g++ >nul 2>nul
if errorlevel 1 (
    echo [ERROR] Compiler g++ belum terpasang / belum ada di PATH.
    echo.
    echo Cara termudah di Windows:
    echo   1. Unduh MinGW-w64 portable dari https://winlibs.com/
    echo   2. Ekstrak, lalu tambahkan folder "bin"-nya ke PATH Windows
    echo   3. Jalankan file .bat ini lagi
    echo.
    echo Atau pakai versi HTML: buka kalkulator-pengenceran.html di browser.
    echo.
    pause
    exit /b 1
)

if not exist "pengenceran.exe" (
    echo Mengompilasi kalkulator-pengenceran.cpp ...
    g++ -std=c++17 -O2 -o pengenceran.exe kalkulator-pengenceran.cpp
    if errorlevel 1 (
        echo.
        echo [ERROR] Kompilasi gagal. Lihat pesan error di atas.
        pause
        exit /b 1
    )
    echo Selesai. File dibuat: pengenceran.exe
    echo.
)

pengenceran.exe
pause
