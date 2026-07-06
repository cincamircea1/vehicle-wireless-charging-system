# =============================================================================
# check-prerequisites.ps1
# Validates that all required tools for the Smart Parking System are installed.
# Run from the repository root: .\scripts\check-prerequisites.ps1
# =============================================================================

$ErrorActionPreference = "Continue"

$passed  = 0
$failed  = 0

function Test-Tool {
    param (
        [string]$Name,
        [string]$Command,
        [string]$VersionArg,
        [string]$MinVersion,
        [string]$InstallUrl
    )

    try {
        $rawVersion = & $Command $VersionArg 2>&1 | Select-Object -First 1
        $rawVersion = "$rawVersion".Trim()
        $numericVersion = ($rawVersion -replace '[^0-9.]', '') -replace '^\.',''

        if ([string]::IsNullOrEmpty($numericVersion)) {
            throw "Could not parse version"
        }

        $parts = $numericVersion.Split('.') | Select-Object -First 3
        $parsedInstalled = [System.Version]::Parse(($parts -join '.'))
        $parsedMin       = [System.Version]::Parse($MinVersion)

        if ($parsedInstalled -ge $parsedMin) {
            Write-Host "  [PASS]  $Name  -  $rawVersion" -ForegroundColor Green
            $script:passed++
        } else {
            Write-Host "  [WARN]  $Name  -  $rawVersion (minimum required: $MinVersion)" -ForegroundColor Yellow
            Write-Host "          Install: $InstallUrl" -ForegroundColor Yellow
            $script:failed++
        }
    } catch {
        Write-Host "  [FAIL]  $Name  -  not found or could not be detected" -ForegroundColor Red
        Write-Host "          Install: $InstallUrl" -ForegroundColor Red
        $script:failed++
    }
}

Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host "  Smart Parking System - Prerequisites" -ForegroundColor Cyan
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

# --- .NET 8 SDK ---
Write-Host "Checking .NET SDK..." -ForegroundColor Cyan
Test-Tool `
    -Name       ".NET SDK" `
    -Command    "dotnet" `
    -VersionArg "--version" `
    -MinVersion "8.0.0" `
    -InstallUrl "https://dotnet.microsoft.com/download/dotnet/8.0"

# --- Node.js 18+ ---
Write-Host "Checking Node.js..." -ForegroundColor Cyan
Test-Tool `
    -Name       "Node.js" `
    -Command    "node" `
    -VersionArg "--version" `
    -MinVersion "18.0.0" `
    -InstallUrl "https://nodejs.org/en/download"

# --- npm 10+ ---
Write-Host "Checking npm..." -ForegroundColor Cyan
Test-Tool `
    -Name       "npm" `
    -Command    "npm" `
    -VersionArg "--version" `
    -MinVersion "10.0.0" `
    -InstallUrl "https://nodejs.org/en/download"

# --- PlatformIO CLI (optional, for firmware development) ---
Write-Host "Checking PlatformIO CLI (optional)..." -ForegroundColor Cyan
try {
    $pioVersion = pio --version 2>&1 | Select-Object -First 1
    if ($pioVersion -match '\d+\.\d+') {
        Write-Host "  [PASS]  PlatformIO CLI  -  $pioVersion" -ForegroundColor Green
        $passed++
    } else {
        Write-Host "  [INFO]  PlatformIO CLI  -  not installed (optional, for firmware)" -ForegroundColor Yellow
        Write-Host "          Install: pip install platformio" -ForegroundColor Yellow
    }
} catch {
    Write-Host "  [INFO]  PlatformIO CLI  -  not installed (optional, for firmware)" -ForegroundColor Yellow
    Write-Host "          Install: pip install platformio" -ForegroundColor Yellow
}

# --- Summary ---
Write-Host ""
Write-Host "=============================================" -ForegroundColor Cyan
if ($failed -eq 0) {
    Write-Host "  All required tools are installed. You are ready!" -ForegroundColor Green
} else {
    Write-Host "  $passed checks passed, $failed checks failed." -ForegroundColor Yellow
    Write-Host "  Install the missing tools and re-run this script." -ForegroundColor Yellow
}
Write-Host "=============================================" -ForegroundColor Cyan
Write-Host ""

if ($failed -gt 0) { exit 1 }
exit 0
