# =============================================================================
# build-all.ps1
# Builds the entire Smart Parking System (backend then frontend).
# Run from the repository root: .\scripts\build-all.ps1
# =============================================================================

$ErrorActionPreference = "Stop"

$repoRoot      = Split-Path -Parent $PSScriptRoot
$buildBackend  = Join-Path $repoRoot "scripts\build-backend.ps1"
$buildFrontend = Join-Path $repoRoot "scripts\build-frontend.ps1"

$startTime = Get-Date

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Smart Parking System - Full Build" -ForegroundColor Cyan
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

if (-not (Test-Path $buildBackend)) {
    Write-Host "[ERROR] Build script not found: $buildBackend" -ForegroundColor Red
    exit 1
}
if (-not (Test-Path $buildFrontend)) {
    Write-Host "[ERROR] Build script not found: $buildFrontend" -ForegroundColor Red
    exit 1
}

Write-Host "Step 1/2 - Building backend..." -ForegroundColor Cyan
& $buildBackend
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] Backend build failed. Stopping." -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "Step 2/2 - Building frontend..." -ForegroundColor Cyan
& $buildFrontend
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] Frontend build failed." -ForegroundColor Red
    exit 1
}

$elapsed = (Get-Date) - $startTime
$minutes = [math]::Floor($elapsed.TotalMinutes)
$seconds = $elapsed.Seconds

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Full build completed successfully." -ForegroundColor Green
Write-Host "  Total time: ${minutes}m ${seconds}s" -ForegroundColor Gray
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "  Backend:  web-application\backend\SmartParking.Api\bin\Release\net8.0\" -ForegroundColor Gray
Write-Host "  Frontend: web-application\frontend\dist\" -ForegroundColor Gray
Write-Host ""
