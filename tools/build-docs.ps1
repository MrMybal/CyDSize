$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
if (-not (Test-Path 'external/CyDoc/node_modules')) {
    Push-Location external/CyDoc
    npm ci --no-audit --no-fund
    if ($LASTEXITCODE -ne 0) { throw 'CyDoc dependency installation failed' }
    Pop-Location
}
Push-Location external/CyDoc
npm run build
if ($LASTEXITCODE -ne 0) { throw 'CyDoc build failed' }
Pop-Location
node external/CyDoc/tools/cli.mjs build .CyDocBuild/cydoc.config.json
if ($LASTEXITCODE -ne 0) { throw 'CyDSize manual generation failed' }
