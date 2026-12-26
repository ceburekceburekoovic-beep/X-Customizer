$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
Write-Host "Checking .NET SDK..."
dotnet --list-sdks
Write-Host ""
Write-Host "Starting X-Customizer..."
dotnet run
