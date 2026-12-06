param([Parameter(Mandatory=$true)][string]$BackupPath)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path (Join-Path $BackupPath 'backup-path.txt'))) { throw 'Backup record not found; refusing rollback.' }
& "$env:ProgramFiles\OpenA2DP\oa2dpctl.exe" restore all 2>&1 | Out-File (Join-Path $BackupPath 'restore-all.log') -Encoding utf8
if (Get-Service oa2dpsvc -ErrorAction SilentlyContinue) { Stop-Service oa2dpsvc -Force -ErrorAction SilentlyContinue }
$new = Import-Csv (Join-Path $BackupPath 'new-oem.csv') -ErrorAction SilentlyContinue
foreach ($d in $new) {
    if ($d.Driver -match '^oem\d+\.inf$') {
        $out = pnputil /delete-driver $d.Driver /uninstall 2>&1
        $rc = $LASTEXITCODE
        $out | Out-File (Join-Path $BackupPath ("rollback-" + $d.Driver + '.log')) -Encoding utf8
        if ($rc -ne 0) { throw "Windows refused ordinary removal of $($d.Driver) (exit $rc); package and evidence retained. No force removal attempted." }
    }
}
$old = Join-Path $BackupPath 'OpenA2DP'
$app = Join-Path $env:ProgramFiles 'OpenA2DP'
Remove-Item (Join-Path $app 'oa2dpsvc-1.6.0.exe') -Force -ErrorAction SilentlyContinue
if (Test-Path $old) { Copy-Item $old $app -Recurse -Force }
elseif (-not (Test-Path (Join-Path $BackupPath 'service-before.txt'))) { sc.exe delete oa2dpsvc | Out-Null }
if (Test-Path (Join-Path $BackupPath 'oa2dpsvc.reg')) { reg.exe import (Join-Path $BackupPath 'oa2dpsvc.reg') | Out-Null }
if (Get-Service oa2dpsvc -ErrorAction SilentlyContinue) { Start-Service oa2dpsvc -ErrorAction SilentlyContinue }
Write-Output "Rollback completed where Windows permitted normal package removal. Evidence retained in $BackupPath"
