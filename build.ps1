$ErrorActionPreference = "Stop"

if (-not (Get-Command gcc -ErrorAction SilentlyContinue)) {
    Write-Host "gcc was not found in PATH." -ForegroundColor Red
    Write-Host "Install MinGW-w64 or use WSL/Ubuntu, then reopen the terminal." -ForegroundColor Yellow
    exit 1
}

$sources = @(Get-ChildItem (Join-Path $PSScriptRoot "src\*.c") |
    Sort-Object Name |
    ForEach-Object { $_.FullName })

$arguments = @("-std=c11", "-Wall", "-Wextra", "-Wpedantic",
    "-Iinclude") + $sources + @("-o", "neuromini.exe")

& gcc @arguments
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

Write-Host "Build succeeded: $PSScriptRoot\neuromini.exe" -ForegroundColor Green
