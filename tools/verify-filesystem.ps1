$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$fixtureRoot = Join-Path (Get-Location) ('artifacts/fs-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $fixtureRoot | Out-Null
$protectedFolder = Join-Path $fixtureRoot 'protected'
New-Item -ItemType Directory -Path $protectedFolder | Out-Null
[IO.File]::WriteAllBytes((Join-Path $fixtureRoot 'visible.dat'), [byte[]](1,2,3))
[IO.File]::WriteAllBytes((Join-Path $protectedFolder 'hidden.dat'), [byte[]](4,5,6,7))
New-Item -ItemType Junction -Path (Join-Path $fixtureRoot 'loop') -Target $fixtureRoot | Out-Null
$originalAcl = Get-Acl -LiteralPath $protectedFolder
$restrictedAcl = Get-Acl -LiteralPath $protectedFolder
$identity = [Security.Principal.WindowsIdentity]::GetCurrent().User
$rule = [Security.AccessControl.FileSystemAccessRule]::new($identity, [Security.AccessControl.FileSystemRights]::ListDirectory, [Security.AccessControl.AccessControlType]::Deny)
$restrictedAcl.AddAccessRule($rule)
try {
    Set-Acl -LiteralPath $protectedFolder -AclObject $restrictedAcl
    $output = Join-Path (Get-Location) 'artifacts/fs-report.json'
    & build/native/bin/Release/cydsize-cli.exe scan $fixtureRoot --json $output | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Scan should complete with explicit partial results' }
    $report = Get-Content -Raw -LiteralPath $output | ConvertFrom-Json
    if (-not $report.partial -or $report.errorCount -ne 1 -or $report.skippedLinks -ne 1 -or $report.totalBytes -ne 3) {
        throw ('Unexpected access/junction report: ' + ($report | ConvertTo-Json -Compress))
    }
    Write-Output 'PASS: real access-denied subfolder and junction cycle are reported without traversal.'
} finally {
    Set-Acl -LiteralPath $protectedFolder -AclObject $originalAcl
}
