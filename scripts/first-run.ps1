# =============================================================================
# first-run.ps1
# One-click first-time setup for the Smart Parking System.
# Run this once after cloning the repo on a new laptop.
#
# Usage (from the repository root):
#   .\scripts\first-run.ps1
#
# What it does:
#   1. Verifies .NET 8 SDK, Node.js 18+ and npm are installed
#   2. Installs npm packages for the frontend
#   3. Restores NuGet packages for the backend
#   4. Starts backend and frontend in two new PowerShell windows
# =============================================================================

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot

function Write-Header {
    param([string]$Text)
    Write-Host ""
    Write-Host "=============================================" -ForegroundColor Cyan
    Write-Host "  $Text" -ForegroundColor Cyan
    Write-Host "=============================================" -ForegroundColor Cyan
    Write-Host ""
}

function Write-Step {
    param([int]$Number, [string]$Text)
    Write-Host ""
    Write-Host "--- Step ${Number} : $Text ---" -ForegroundColor Yellow
    Write-Host ""
}

# ---------------------------------------------------------------------------
# Banner
# ---------------------------------------------------------------------------
Write-Header "Smart Parking System - First-Time Setup"
Write-Host "This script will:" -ForegroundColor White
Write-Host "  1. Check required tools are installed"
Write-Host "  2. Install dependencies (NuGet + npm)"
Write-Host "  3. Launch the application"
Write-Host ""
Write-Host "Prerequisites:" -ForegroundColor White
Write-Host "  - .NET 8+ SDK: https://dotnet.microsoft.com/download/dotnet/8.0"
Write-Host "  - Node.js 18+: https://nodejs.org/en/download"
Write-Host ""

$ready = Read-Host "Ready to continue? Press Enter to start (or type 'exit' to quit)"
if ($ready -eq "exit") {
    Write-Host "Setup cancelled." -ForegroundColor Yellow
    exit 0
}

# ---------------------------------------------------------------------------
# Step 1 : Check prerequisites
# ---------------------------------------------------------------------------
Write-Step 1 "Checking required tools"

$checkScript = Join-Path $repoRoot "scripts\check-prerequisites.ps1"
if (-not (Test-Path $checkScript)) {
    Write-Host "[ERROR] check-prerequisites.ps1 not found at: $checkScript" -ForegroundColor Red
    exit 1
}

$global:LASTEXITCODE = 0
& $checkScript

Write-Host ""
Write-Host "Review the results above." -ForegroundColor Yellow
Write-Host "  - If ALL required items show [PASS], type 'yes' to continue." -ForegroundColor Yellow
Write-Host "  - If any required item shows [FAIL], type 'no', install the tool, then re-run." -ForegroundColor Yellow
Write-Host "  - Items marked [INFO] (PlatformIO) are optional." -ForegroundColor Yellow
Write-Host ""
$allPassed = Read-Host "Did all required checks pass? (yes / no)"
if ($allPassed -ne "yes") {
    Write-Host "Please install the missing tools and run this script again." -ForegroundColor Yellow
    Read-Host "Press Enter to exit"
    exit 1
}

Write-Host "[OK] All required tools are installed." -ForegroundColor Green

# ---------------------------------------------------------------------------
# Step 2 : Install dependencies
# ---------------------------------------------------------------------------
Write-Step 2 "Installing dependencies"

$backendProject = Join-Path $repoRoot "web-application\backend\SmartParking.Api\SmartParking.Api.csproj"
$frontendPath   = Join-Path $repoRoot "web-application\frontend"

Write-Host "Restoring NuGet packages..." -ForegroundColor Cyan
Push-Location (Split-Path $backendProject -Parent)
dotnet restore
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] NuGet restore failed." -ForegroundColor Red
    Pop-Location
    Read-Host "Press Enter to exit"
    exit 1
}
Pop-Location
Write-Host "[OK] NuGet packages restored." -ForegroundColor Green

Write-Host "Installing npm packages..." -ForegroundColor Cyan
Push-Location $frontendPath
npm install
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] npm install failed." -ForegroundColor Red
    Pop-Location
    Read-Host "Press Enter to exit"
    exit 1
}
Pop-Location
Write-Host "[OK] npm packages installed." -ForegroundColor Green

# ---------------------------------------------------------------------------
# Step 3 : Launch the application
# ---------------------------------------------------------------------------
Write-Step 3 "Launching the application"
Write-Host "Two new PowerShell windows will open:" -ForegroundColor White
Write-Host "  - Window 1: Backend server  (http://localhost:5000)" -ForegroundColor Cyan
Write-Host "  - Window 2: Frontend server (http://localhost:5173)" -ForegroundColor Cyan
Write-Host ""
Write-Host "Keep both windows open while using the dashboard." -ForegroundColor Yellow
Write-Host ""

$startScript = Join-Path $repoRoot "scripts\start-all.ps1"
if (-not (Test-Path $startScript)) {
    Write-Host "[ERROR] start-all.ps1 not found at: $startScript" -ForegroundColor Red
    exit 1
}

& $startScript

# ---------------------------------------------------------------------------
# Done
# ---------------------------------------------------------------------------
Write-Host ""
Write-Host "=============================================" -ForegroundColor Green
Write-Host "  Setup Complete!" -ForegroundColor Green
Write-Host "=============================================" -ForegroundColor Green
Write-Host ""
Write-Host "Open your browser and go to:" -ForegroundColor Cyan
Write-Host "  http://localhost:5173" -ForegroundColor White
Write-Host ""
Write-Host "To connect the ESP32 firmware:" -ForegroundColor Cyan
Write-Host "  1. Edit firmware-*/src/config/secrets.h in each firmware folder" -ForegroundColor White
Write-Host "  2. Set WiFi and MQTT credentials" -ForegroundColor White
Write-Host "  3. Build and flash with PlatformIO:" -ForegroundColor White
Write-Host "     cd firmware-charge && pio run -t upload" -ForegroundColor White
Write-Host ""
