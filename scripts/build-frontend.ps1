# =============================================================================
# build-frontend.ps1
# Builds the Smart Parking React frontend for production.
# Run from the repository root: .\scripts\build-frontend.ps1
# Build output: web-application\frontend\dist\
# =============================================================================

$ErrorActionPreference = "Stop"

$repoRoot     = Split-Path -Parent $PSScriptRoot
$frontendPath = Join-Path $repoRoot "web-application\frontend"
$outputPath   = Join-Path $frontendPath "dist"

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Smart Parking - Building Frontend (Production)" -ForegroundColor Cyan
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

if (-not (Test-Path $frontendPath)) {
    Write-Host "[ERROR] Frontend directory not found: $frontendPath" -ForegroundColor Red
    exit 1
}

try {
    $nodeVersion = node --version 2>&1
    Write-Host "Using Node.js $nodeVersion" -ForegroundColor Gray
} catch {
    Write-Host "[ERROR] 'node' command not found. Install Node.js 18+." -ForegroundColor Red
    exit 1
}

$nodeModulesPath = Join-Path $frontendPath "node_modules"
if (-not (Test-Path $nodeModulesPath)) {
    Write-Host "node_modules not found. Running npm install..." -ForegroundColor Cyan
    Push-Location $frontendPath
    npm install
    if ($LASTEXITCODE -ne 0) {
        Write-Host "[ERROR] npm install failed." -ForegroundColor Red
        Pop-Location
        exit 1
    }
    Pop-Location
    Write-Host "npm install complete." -ForegroundColor Green
}

Write-Host "Running production build (vite build)..." -ForegroundColor Cyan
Push-Location $frontendPath
npm run build
$exitCode = $LASTEXITCODE
Pop-Location

if ($exitCode -ne 0) {
    Write-Host "[ERROR] Frontend build failed with exit code $exitCode." -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Frontend build succeeded." -ForegroundColor Green
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Output: $outputPath" -ForegroundColor Gray

if (Test-Path $outputPath) {
    $totalSize = (Get-ChildItem $outputPath -Recurse | Measure-Object -Property Length -Sum).Sum
    $sizeMB    = [math]::Round($totalSize / 1MB, 2)
    Write-Host "  Total build size: $sizeMB MB" -ForegroundColor Gray
}
Write-Host ""
