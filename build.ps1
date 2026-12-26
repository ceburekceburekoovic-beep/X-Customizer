$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot 'X-Customizer.csproj'
$sdk = dotnet --list-sdks
if (-not $sdk -or -not ($sdk | Select-String '^10\.')) {
    Write-Host '.NET 10 SDK не найден. Установи .NET 10 SDK x64 и повтори запуск.' -ForegroundColor Yellow
    exit 1
}
Write-Host 'Восстановление зависимостей...' -ForegroundColor Cyan
dotnet restore $project
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host 'Сборка Release...' -ForegroundColor Cyan
dotnet build $project -c Release --no-restore
exit $LASTEXITCODE
