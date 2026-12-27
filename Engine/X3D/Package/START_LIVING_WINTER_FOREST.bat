@echo off
setlocal
cd /d "%~dp0"
if not exist "%~dp0WinterForest.jpg" (
  echo ERROR: WinterForest.jpg is missing.
  echo Keep the photo in the same folder as the EXE.
  pause
  exit /b 2
)
if not exist "%~dp0X-Engine-Living-Winter-Forest.exe" (
  echo ERROR: X-Engine-Living-Winter-Forest.exe is missing.
  pause
  exit /b 3
)
"%~dp0X-Engine-Living-Winter-Forest.exe"
if errorlevel 1 (
  echo.
  echo Application exited with an error. Check XEngine.log.
  pause
)
endlocal
