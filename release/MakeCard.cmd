@echo off
setlocal
cd /d "%~dp0" || exit /b 1
echo GFX100RF-HUI - Offline SD file generator
echo Requires WSL Ubuntu-24.04 x64. Output folder: SD
wsl.exe -d Ubuntu-24.04 --exec python3 -B ./release/make_card.py
set "rc=%ERRORLEVEL%"
if not "%rc%"=="0" echo Could not prepare the SD files. See the usage guide.
if not defined GFX_NO_PAUSE pause
exit /b %rc%
