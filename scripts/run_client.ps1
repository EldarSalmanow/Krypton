param(
    [string]$Executable = 'cmake-build-debug-visual-studio/apps/client/Debug/krypton_client.exe',
    [string]$QtDirectory = 'C:\Qt\6.12.1\msvc2022_64'
)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
        throw "Client executable not found: $Executable"
    }
    $qt = (Resolve-Path -LiteralPath $QtDirectory).Path
    $env:PATH = "$qt\bin;$env:PATH"
    $env:QT_PLUGIN_PATH = "$qt\plugins"
    $env:QML_IMPORT_PATH = "$qt\qml"
    $env:QT_FORCE_STDERR_LOGGING = '1'

    & (Resolve-Path -LiteralPath $Executable).Path | Out-Host
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
