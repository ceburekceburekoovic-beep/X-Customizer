$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot 'X-Customizer.csproj'

if (-not (Test-Path -LiteralPath $project)) {
    Write-Host 'ОШИБКА: рядом с файлом запуска не найден X-Customizer.csproj.' -ForegroundColor Red
    Write-Host 'Распакуй весь архив целиком, не перемещая файлы отдельно.'
    exit 1
}

$dotnet = Get-Command dotnet -ErrorAction SilentlyContinue
if (-not $dotnet) {
    Write-Host 'ОШИБКА: .NET SDK не найден. Для запуска исходной версии нужен .NET 10 SDK x64.' -ForegroundColor Red
    Write-Host 'Установи .NET 10 SDK, затем снова запусти этот файл.'
    exit 1
}

$sdks = & dotnet --list-sdks
if ($LASTEXITCODE -ne 0 -or -not ($sdks | Select-String '^10\.')) {
    Write-Host 'ОШИБКА: не найден .NET 10 SDK x64.' -ForegroundColor Red
    Write-Host 'Обнаруженные SDK:'
    $sdks
    exit 1
}

Write-Host 'Запуск X-Customizer 0.5.0...' -ForegroundColor Cyan
& dotnet run --project $project
$code = $LASTEXITCODE
if ($code -ne 0) {
    Write-Host ''
    Write-Host "Приложение завершилось с кодом $code." -ForegroundColor Red
    exit $code
}
