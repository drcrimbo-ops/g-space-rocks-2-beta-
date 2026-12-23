@echo off
setlocal
set PATH=C:\TDM-GCC-64\bin;%PATH%
cd /d "%~dp0"
if not exist build mkdir build
where g++ >nul 2>&1
if errorlevel 1 (
  echo g++ was not found. Install TDM-GCC or add it to PATH.
  echo Expected: C:\TDM-GCC-64\bin\g++.exe
  if "%~1"=="" pause
  exit /b 1
)
echo Building gsr...
g++ -std=c++17 -O2 -Wall -mwindows -static-libgcc -static-libstdc++ -o build\gsr.exe src\main.cpp -lopengl32 -lglu32 -lgdi32 -lgdiplus -lole32 -luuid -luser32 -lwinmm -lxinput9_1_0
if errorlevel 1 (
  echo.
  echo BUILD FAILED
  if "%~1"=="" pause
  exit /b 1
)
echo.
echo BUILD OK: %~dp0build\gsr.exe
echo Pictures load from %~dp0pictures
echo Sounds load from %~dp0sounds
echo Run it with run.bat
endlocal
