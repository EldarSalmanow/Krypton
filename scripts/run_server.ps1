param(
    [string]$Executable = 'cmake-build-debug-visual-studio/apps/server/Debug/krypton_server.exe'
)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
        throw "Server executable not found: $Executable"
    }

    & (Resolve-Path -LiteralPath $Executable).Path --config configs/server.yml --overlay configs/server.dev.yml
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
