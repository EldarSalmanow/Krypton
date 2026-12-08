param(
    [string]$Executable = 'cmake-build-server/apps/server/Debug/krypton_server.exe'
)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
        throw "Server executable not found: $Executable"
    }

    & (Resolve-Path -LiteralPath $Executable).Path --config apps/server/configs/server.yml --overlay apps/server/configs/server.dev.yml
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
