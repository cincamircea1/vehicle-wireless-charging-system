# =============================================================================
# start-backend.ps1
# Restores NuGet packages and starts the Smart Parking backend API.
# Run from the repository root: .\scripts\start-backend.ps1
# The API will be available at: http://localhost:5000
# =============================================================================

$ErrorActionPreference = "Stop"

$repoRoot    = Split-Path -Parent $PSScriptRoot
$projectFile = Join-Path $repoRoot "web-application\backend\SmartParking.Api\SmartParking.Api.csproj"

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Smart Parking - Starting Backend API" -ForegroundColor Cyan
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
Write-Host "Restore complete." -ForegroundColor Green

Write-Host ""
Write-Host "Starting backend on http://localhost:5000 ..." -ForegroundColor Green
Write-Host "Press Ctrl+C to stop." -ForegroundColor Gray
Write-Host ""

dotnet run --project $projectFile
