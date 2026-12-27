@echo off
setlocal
cd /d "%~dp0"
title X-Engine Real Forest Alpha 0.3
echo ================================================
echo        X-ENGINE REAL FOREST ALPHA 0.3
echo ================================================
echo.
if not exist "x3dc.exe" (
  echo ERROR: x3dc.exe is missing.
  pause
  exit /b 10
)
if not exist "XEngineRealForest.exe" (
  echo ERROR: XEngineRealForest.exe is missing.
  pause
  exit /b 11
)
if not exist "alpine_winter_valley.x3dscene" (
  echo ERROR: alpine_winter_valley.x3dscene is missing.
  pause
  exit /b 12
)
echo [1/2] Validating the X3D world description...
"x3dc.exe" "alpine_winter_valley.x3dscene" --validate
if errorlevel 1 (
  echo.
  echo X3D validation failed. Renderer was not started.
  pause
  exit /b 1
)
echo.
echo [2/2] Starting the updated Direct3D 11 forest renderer...
echo Note: the renderer still uses its native demo scene; X3D runtime loading is not implemented.
start "" "%~dp0XEngineRealForest.exe"
exit /b 0
