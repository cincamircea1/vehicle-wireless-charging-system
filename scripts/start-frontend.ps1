# =============================================================================
# start-frontend.ps1
# Installs npm packages (if needed) and starts the Vite React dev server.
# Run from the repository root: .\scripts\start-frontend.ps1
# The frontend will be available at: http://localhost:5173
# =============================================================================

$ErrorActionPreference = "Stop"

$repoRoot        = Split-Path -Parent $PSScriptRoot
$frontendPath    = Join-Path $repoRoot "web-application\frontend"
$nodeModulesPath = Join-Path $frontendPath "node_modules"

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Smart Parking - Starting Frontend (Vite)" -ForegroundColor Cyan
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
} else {
    Write-Host "node_modules found - skipping npm install." -ForegroundColor Gray
}

Write-Host ""
Write-Host "Starting Vite dev server on http://localhost:5173 ..." -ForegroundColor Green
Write-Host "Press Ctrl+C to stop." -ForegroundColor Gray
Write-Host ""

Push-Location $frontendPath
npm run dev
Pop-Location
