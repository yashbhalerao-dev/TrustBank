@echo off
REM TrustBank - build (if needed) and run. Open http://localhost:18080 afterwards.
setlocal
cd /d "%~dp0\.."
if not exist build\trustbank.exe call scripts\setup_windows.bat || exit /b 1
build\trustbank.exe
