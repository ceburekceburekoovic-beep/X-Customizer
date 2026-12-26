$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot 'X-Customizer.csproj'
$sdk = dotnet --list-sdks
if (-not $sdk -or -not ($sdk | Select-String '^10\.')) {
    Write-Host '.NET 10 SDK не найден. Установи .NET 10 SDK x64.' -ForegroundColor Yellow
    exit 1
}
Write-Host 'Публикация автономной версии для Windows x64...' -ForegroundColor Cyan
dotnet publish $project -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host 'Готово: bin\Release\net10.0-windows\win-x64\publish' -ForegroundColor Green
