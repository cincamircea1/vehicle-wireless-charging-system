# =============================================================================
# start-all.ps1
# Starts the Smart Parking backend and frontend in separate PowerShell windows.
# Run from the repository root: .\scripts\start-all.ps1
#
# Opens two windows:
#   Window 1 - Backend API  -> http://localhost:5000
#   Window 2 - Frontend App -> http://localhost:5173
# =============================================================================

$ErrorActionPreference = "Stop"

$repoRoot       = Split-Path -Parent $PSScriptRoot
$backendScript  = Join-Path $repoRoot "scripts\start-backend.ps1"
$frontendScript = Join-Path $repoRoot "scripts\start-frontend.ps1"

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Smart Parking System - Starting" -ForegroundColor Cyan
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

if (-not (Test-Path $backendScript)) {
    Write-Host "[ERROR] Backend script not found: $backendScript" -ForegroundColor Red
    exit 1
}
if (-not (Test-Path $frontendScript)) {
    Write-Host "[ERROR] Frontend script not found: $frontendScript" -ForegroundColor Red
    exit 1
}

Write-Host "Launching backend in a new window..." -ForegroundColor Cyan
Start-Process powershell -ArgumentList @(
    "-NoExit",
    "-ExecutionPolicy", "Bypass",
    "-File", "`"$backendScript`""
) -WindowStyle Normal

Start-Sleep -Milliseconds 500

Write-Host "Launching frontend in a new window..." -ForegroundColor Cyan
Start-Process powershell -ArgumentList @(
    "-NoExit",
    "-ExecutionPolicy", "Bypass",
    "-File", "`"$frontendScript`""
) -WindowStyle Normal

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Both processes are starting." -ForegroundColor Green
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "  Backend:  http://localhost:5000" -ForegroundColor Cyan
Write-Host "  Frontend: http://localhost:5173" -ForegroundColor Cyan
Write-Host ""
Write-Host "  The backend typically takes 5-10 seconds to start." -ForegroundColor Gray
Write-Host "  The frontend (Vite) typically takes 2-5 seconds." -ForegroundColor Gray
Write-Host ""
Write-Host "  Close each window or press Ctrl+C inside each to stop." -ForegroundColor Gray
Write-Host ""
