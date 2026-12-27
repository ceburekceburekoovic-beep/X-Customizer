@echo off
setlocal
cd /d "%~dp0"
title X-Engine Unified Forest Alpha 0.2
echo ================================================
echo        X-ENGINE UNIFIED FOREST ALPHA 0.2
echo ================================================
echo.
if not exist "X-Engine.exe" (
  echo ERROR: X-Engine.exe is missing.
  pause
  exit /b 10
)
echo Starting the unified Direct3D 11 renderer...
start "" "%~dp0X-Engine.exe"
exit /b 0
