@echo off
setlocal
cd /d "%~dp0" || exit /b 1
echo HUI - Prepare the pinned FujiMod tool in WSL. Internet access may be required.
wsl.exe -d Ubuntu-24.04 --exec bash native/prepare.sh
set "rc=%ERRORLEVEL%"
if not "%rc%"=="0" echo Tool build failed. See Usage.md for prerequisites.
if not defined GFX_NO_PAUSE pause
exit /b %rc%
