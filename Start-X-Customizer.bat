@echo off
setlocal
title X-Customizer 0.5.0
cd /d "%~dp0"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0run.ps1"
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" (
    echo.
    echo X-Customizer could not start. Error code: %RESULT%
    echo Check the error messages above.
    pause
)
exit /b %RESULT%
