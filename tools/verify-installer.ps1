param(
    [Parameter(Mandatory = $true)][string] $CyInstall,
    [string] $Release = "$PSScriptRoot/../dist/installer/v0.2.12"
)
$ErrorActionPreference = 'Stop'
& python (Join-Path $PSScriptRoot 'verify-installer.py') --cyinstall $CyInstall --release $Release
if ($LASTEXITCODE -ne 0) { throw 'CyDSize setup/portable update verification failed' }
