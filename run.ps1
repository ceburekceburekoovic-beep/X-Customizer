$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot 'X-Customizer.csproj'

if (-not (Test-Path -LiteralPath $project)) {
    Write-Host 'ERROR: X-Customizer.csproj is missing. Extract the complete ZIP archive.' -ForegroundColor Red
    exit 2
}

if (-not (Get-Command dotnet -ErrorAction SilentlyContinue)) {
    Write-Host 'ERROR: .NET 10 SDK x64 is not installed.' -ForegroundColor Red
    Write-Host 'Install the .NET 10 SDK, then run this launcher again.'
    exit 3
}

$sdks = & dotnet --list-sdks
if ($LASTEXITCODE -ne 0 -or -not ($sdks | Select-String '^10\.')) {
    Write-Host 'ERROR: .NET 10 SDK was not found. Detected SDKs:' -ForegroundColor Red
    $sdks
    exit 4
}

Write-Host 'Restoring and starting X-Customizer 0.5.0...' -ForegroundColor Cyan
& dotnet run --project $project --configuration Release
exit $LASTEXITCODE
