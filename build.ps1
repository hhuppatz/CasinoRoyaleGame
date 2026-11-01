# Build script for CasinoRoyale
# Usage: .\build.ps1

Write-Host "Building CasinoRoyale..." -ForegroundColor Cyan

if (-not $env:VCPKG_ROOT) {
    Write-Host "[ERROR] Set VCPKG_ROOT to your vcpkg folder (setx VCPKG_ROOT C:\vcpkg), then open a new terminal." -ForegroundColor Red
    exit 1
}

# Configure on the first run, or after a failed one (see the mingw preset in CMakePresets.json)
if (-not (Test-Path build\build.ninja)) {
    cmake --preset mingw --fresh
    if ($LASTEXITCODE -ne 0) {
        Write-Host "`n[FAILED] Configure failed!" -ForegroundColor Red
        exit 1
    }
}

cmake --build --preset mingw
if ($LASTEXITCODE -ne 0) {
    Write-Host "`n[FAILED] Build failed!" -ForegroundColor Red
    exit 1
}

Write-Host "`n[SUCCESS] Build successful!" -ForegroundColor Green
Write-Host "Executable location: build\bin\CasinoRoyale.exe" -ForegroundColor Gray

