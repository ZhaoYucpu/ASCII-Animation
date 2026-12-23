@echo off
cd /d "%~dp0"
wt.exe -w new -F new-tab -d "%CD%" "%CD%\player.exe"
if errorlevel 1 player.exe
