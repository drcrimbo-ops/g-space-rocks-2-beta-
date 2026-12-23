@echo off
cd /d "%~dp0"
if not exist build\gsr.exe (
  call "%~dp0build.bat" nopause
  if errorlevel 1 exit /b 1
)
start "" "%~dp0build\gsr.exe"
