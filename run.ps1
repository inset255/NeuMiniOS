$ErrorActionPreference = "Stop"
$exe = Join-Path $PSScriptRoot "neuromini.exe"

if (-not (Test-Path $exe)) {
    Write-Host "neuromini.exe does not exist. Run build.ps1 first." -ForegroundColor Red
    exit 1
}

& $exe