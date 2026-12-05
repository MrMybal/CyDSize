param([string]$Scanner = "$env:LOCALAPPDATA/Programs/gitleaks/gitleaks.exe")
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Split-Path $PSScriptRoot -Parent))
$output = Join-Path $projectRoot ('artifacts/gitleaks-' + [Guid]::NewGuid().ToString('N'))
$snapshot = Join-Path $output 'source'
New-Item -ItemType Directory -Path $snapshot -Force | Out-Null
$files = & git -c "safe.directory=$($projectRoot.Replace('\','/'))" -C $projectRoot ls-files --cached --others --exclude-standard
if ($LASTEXITCODE -ne 0) { throw 'Cannot enumerate source files' }
foreach ($file in $files) {
    $source = Join-Path $projectRoot $file
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { continue }
    $destination = Join-Path $snapshot $file
    New-Item -ItemType Directory -Path ([IO.Path]::GetDirectoryName($destination)) -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination
}
& $Scanner dir $snapshot --redact --no-banner --report-format json --report-path (Join-Path $output 'source.json')
if ($LASTEXITCODE -ne 0) { throw "Source secret scan failed: $output" }
$previousCount = $env:GIT_CONFIG_COUNT
$previousKey = $env:GIT_CONFIG_KEY_0
$previousValue = $env:GIT_CONFIG_VALUE_0
try {
    $env:GIT_CONFIG_COUNT = '1'
    $env:GIT_CONFIG_KEY_0 = 'safe.directory'
    $env:GIT_CONFIG_VALUE_0 = $projectRoot.Replace('\','/')
    & $Scanner git $projectRoot --log-opts=--all --redact --no-banner --report-format json --report-path (Join-Path $output 'history.json')
    if ($LASTEXITCODE -ne 0) { throw "History secret scan failed: $output" }
} finally {
    $env:GIT_CONFIG_COUNT = $previousCount
    $env:GIT_CONFIG_KEY_0 = $previousKey
    $env:GIT_CONFIG_VALUE_0 = $previousValue
}
Write-Output "PASS: Gitleaks source and history. Reports: $output"
