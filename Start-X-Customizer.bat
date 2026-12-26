@echo off
chcp 65001 >nul
title X-Customizer 0.5.0
cd /d "%~dp0"
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0run.ps1"
if errorlevel 1 (
    echo.
    echo Не удалось запустить X-Customizer. Смотри сообщение об ошибке выше.
    pause
    exit /b 1
)
exit /b 0
