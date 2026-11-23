$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
$ExePath = Join-Path $RepoRoot "out\dist\bin\NonetGrid.exe"

if (-not (Test-Path $ExePath)) {
    Write-Host "Deployed binary not found, running build script first..."
    & (Join-Path $PSScriptRoot "build.ps1")
}

Start-Process -FilePath $ExePath
