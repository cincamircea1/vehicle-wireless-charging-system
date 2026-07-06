# ============================================================================
#  start-webapp.ps1 -- Launch Smart Parking backend + frontend
#
#  Backend:  .NET 8 minimal API + SignalR hub at http://localhost:5000
#  Frontend: Vite dev server at http://localhost:5173
#
#  Prerequisites:
#    - .NET 8 SDK installed  (dotnet --version)
#    - Node.js installed      (node --version)
# ============================================================================

$ErrorActionPreference = "Stop"

$root    = Split-Path -Parent $MyInvocation.MyCommand.Path
$backend = Join-Path $root "web-application\backend\SmartParking.Api"
$frontend = Join-Path $root "web-application\frontend"

Write-Host ""
Write-Host "=================================================="
Write-Host "   SMART PARKING -- Web Application Launcher"
Write-Host "=================================================="
Write-Host ""
Write-Host "  Backend  : http://localhost:5000"
Write-Host "  Frontend : http://localhost:5173"
Write-Host ""

# --- Check prerequisites ---------------------------------------------------
try {
    $null = Get-Command dotnet -ErrorAction Stop
} catch {
    Write-Host "[ERROR] dotnet not found -- install .NET 8 SDK from https://dotnet.microsoft.com" -ForegroundColor Red
    Read-Host "Press Enter to exit"
    exit 1
}

try {
    $null = Get-Command node -ErrorAction Stop
} catch {
    Write-Host "[ERROR] node not found -- install Node.js from https://nodejs.org" -ForegroundColor Red
    Read-Host "Press Enter to exit"
    exit 1
}

# --- Install frontend deps if first run ------------------------------------
if (-not (Test-Path "$frontend\node_modules")) {
    Write-Host "[0/2] Installing frontend dependencies (one-time)..."
    Push-Location $frontend
    try {
        npm install
        if ($LASTEXITCODE -ne 0) { throw "npm install failed" }
        Write-Host "  Done."
    } finally {
        Pop-Location
    }
}

# --- Start Backend ---------------------------------------------------------
Write-Host "[1/2] Starting .NET backend..."
Start-Process cmd -ArgumentList "/k cd /d `"$backend`" && dotnet run" -WindowStyle Normal

# --- Start Frontend --------------------------------------------------------
Write-Host "[2/2] Starting Vite frontend..."
Start-Process cmd -ArgumentList "/k cd /d `"$frontend`" && npm run dev" -WindowStyle Normal

Write-Host ""
Write-Host "  Both windows opened."
Write-Host "  Open http://localhost:5173 in your browser once both are ready."
Write-Host ""
Read-Host "Press Enter to exit"
