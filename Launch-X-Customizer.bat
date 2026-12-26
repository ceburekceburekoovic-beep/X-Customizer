@echo off
setlocal
cd /d "%~dp0"
title X-Customizer 1.0.1

where dotnet >nul 2>nul
if errorlevel 1 (
  echo .NET 10 Desktop Runtime was not found.
  echo Install the Windows Desktop Runtime x64 from:
  echo https://dotnet.microsoft.com/en-us/download/dotnet/10.0
  start "" "https://dotnet.microsoft.com/en-us/download/dotnet/10.0"
  pause
  exit /b 10
)

dotnet --list-runtimes | findstr /C:"Microsoft.WindowsDesktop.App 10." >nul
if errorlevel 1 (
  echo .NET 10 Windows Desktop Runtime is missing.
  echo Install the Windows Desktop Runtime x64 from:
  echo https://dotnet.microsoft.com/en-us/download/dotnet/10.0
  start "" "https://dotnet.microsoft.com/en-us/download/dotnet/10.0"
  pause
  exit /b 11
)

if not exist "%~dp0X-Customizer.exe" (
  echo X-Customizer.exe is missing. Extract the complete release archive first.
  pause
  exit /b 12
)

start "" "%~dp0X-Customizer.exe"
