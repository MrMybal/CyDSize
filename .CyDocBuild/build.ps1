$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
Push-Location $projectRoot
try {
    $nodeMajor = [int]((& node --version) -replace '^v(\d+).*$', '$1')
    if ($LASTEXITCODE -ne 0 -or $nodeMajor -lt 22) { throw 'Manual generation requires Node.js 22 or later' }
    $lock = Get-Content dependencies.lock.json -Raw | ConvertFrom-Json
    $dependencyRoot = Join-Path $projectRoot 'external/CyDoc'
    $head = & git -c "safe.directory=$($dependencyRoot.Replace('\', '/'))" -C $dependencyRoot rev-parse HEAD
    if ($LASTEXITCODE -ne 0 -or $head -ne $lock.CyDoc.commit) {
        throw 'CyDoc checkout does not match dependencies.lock.json; prepare the pinned checkout first (see .CyDocBuild/README.md)'
    }
    $package = Get-Content external/CyDoc/package.json -Raw | ConvertFrom-Json
    if ($package.version -ne '0.2.0') { throw 'Expected CyDoc 0.2.0' }
    Push-Location $dependencyRoot
    try {
        if (-not (Test-Path node_modules)) {
            & npm ci --no-audit --no-fund
            if ($LASTEXITCODE -ne 0) { throw 'CyDoc dependency installation failed' }
        }
        & npm run build
        if ($LASTEXITCODE -ne 0) { throw 'CyDoc build failed' }
    } finally { Pop-Location }
    & node .CyDocBuild/export.mjs
    if ($LASTEXITCODE -ne 0) { throw 'CyDSize manual export/check failed' }
} finally { Pop-Location }
