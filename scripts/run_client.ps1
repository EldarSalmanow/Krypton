param(
    [string]$Executable = 'cmake-build-debug-visual-studio/apps/client/Debug/krypton_client.exe',
    [string]$QtDirectory = 'C:\Qt\6.12.1\msvc2022_64'
)

$ErrorActionPreference = 'Stop'
$previousPath = $env:Path
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
        throw "Client executable not found: $Executable"
    }

    $qtBin = (Resolve-Path -LiteralPath (Join-Path $QtDirectory 'bin')).Path
    $env:Path = "$qtBin;$previousPath"

    & (Resolve-Path -LiteralPath $Executable).Path
    exit $LASTEXITCODE
} finally {
    $env:Path = $previousPath
    Pop-Location
}
