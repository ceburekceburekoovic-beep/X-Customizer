@echo off
setlocal
cd /d "%~dp0"
title X3D + X-Engine Experimental Lab
echo ================================================
echo       X3D LANGUAGE  +  X-ENGINE LAB
echo ================================================
echo.
if not exist "x3dc.exe" (
  echo ERROR: x3dc.exe is missing.
  pause
  exit /b 10
)
if not exist "XEngineForestGen21.exe" (
  echo ERROR: XEngineForestGen21.exe is missing.
  pause
  exit /b 11
)
if not exist "alpine_winter_valley.x3dscene" (
  echo ERROR: alpine_winter_valley.x3dscene is missing.
  pause
  exit /b 12
)
echo [1/2] Checking the X3D scene...
"x3dc.exe" "alpine_winter_valley.x3dscene" --validate
if errorlevel 1 (
  echo.
  echo X3D validation failed. Renderer was not started.
  pause
  exit /b 1
)
echo.
echo [2/2] Starting X-Engine Forest Generation 2.1...
echo Note: this renderer build currently runs its built-in forest demo.
echo The X3D file is parsed and validated, but runtime scene loading
echo is the next integration milestone.
start "" "%~dp0XEngineForestGen21.exe"
exit /b 0
