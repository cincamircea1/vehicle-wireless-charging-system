# =============================================================================
# build-backend.ps1
# Builds the Smart Parking backend in Release configuration.
# Run from the repository root: .\scripts\build-backend.ps1
# Build output: web-application\backend\SmartParking.Api\bin\Release\net8.0\
# =============================================================================

$ErrorActionPreference = "Stop"

$repoRoot    = Split-Path -Parent $PSScriptRoot
$projectFile = Join-Path $repoRoot "web-application\backend\SmartParking.Api\SmartParking.Api.csproj"
$outputPath  = Join-Path $repoRoot "web-application\backend\SmartParking.Api\bin\Release\net8.0"

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Smart Parking - Building Backend (Release)" -ForegroundColor Cyan
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

if (-not (Test-Path $projectFile)) {
    Write-Host "[ERROR] Project file not found: $projectFile" -ForegroundColor Red
    exit 1
}

try {
    $dotnetVersion = dotnet --version 2>&1
    Write-Host "Using .NET SDK $dotnetVersion" -ForegroundColor Gray
} catch {
    Write-Host "[ERROR] 'dotnet' command not found. Install .NET 8 SDK." -ForegroundColor Red
    exit 1
}

Write-Host "Restoring NuGet packages..." -ForegroundColor Cyan
dotnet restore $projectFile
if ($LASTEXITCODE -ne 0) { Write-Host "[ERROR] NuGet restore failed." -ForegroundColor Red; exit 1 }

Write-Host "Building in Release configuration..." -ForegroundColor Cyan
dotnet build $projectFile --configuration Release --no-restore
if ($LASTEXITCODE -ne 0) { Write-Host "[ERROR] Build failed." -ForegroundColor Red; exit 1 }

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Backend build succeeded." -ForegroundColor Green
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Output: $outputPath" -ForegroundColor Gray
Write-Host ""
