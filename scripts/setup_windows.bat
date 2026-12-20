@echo off
REM TrustBank - Windows setup (MSYS2 MinGW-w64 toolchain). NOTE: written on Linux, not yet run on Windows.
REM One-time prerequisite: install MSYS2 (https://www.msys2.org) then in the "MSYS2 MINGW64" shell run:
REM   pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-make mingw-w64-x86_64-sqlite3
REM and add C:\msys64\mingw64\bin to your PATH.
setlocal
cd /d "%~dp0\.."

where g++ >nul 2>nul || (echo [ERROR] g++ not found on PATH. Install MSYS2 MinGW-w64 first. & exit /b 1)
where cmake >nul 2>nul || (echo [ERROR] cmake not found on PATH. & exit /b 1)
where mingw32-make >nul 2>nul || (echo [ERROR] mingw32-make not found on PATH. & exit /b 1)

if not exist data mkdir data
if not exist .env copy .env.example .env >nul

cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build -j || exit /b 1
echo.
echo Build complete. Start the server with scripts\run.bat
