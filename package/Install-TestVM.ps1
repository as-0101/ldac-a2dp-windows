param([string]$PackageRoot = (Split-Path -Parent $MyInvocation.MyCommand.Path))
$ErrorActionPreference = 'Stop'
$os = Get-CimInstance Win32_OperatingSystem
$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
if ($os.BuildNumber -ne '20348') { throw "Restricted to Server 2022 build 20348; found $($os.BuildNumber)." }
if (-not ([Security.Principal.WindowsPrincipal]$identity).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run elevated.' }
$bcd = bcdedit /enum '{current}' | Out-String
if ($bcd -notmatch '(?im)^\s*testsigning\s+Yes\s*$') { throw 'TESTSIGNING is not already enabled. This script will not change BCD.' }
$expectedSigner = 'CFDFBA12BD90C9718385B4F226D040B90C60FAB5'
foreach ($cat in @('drivers\oa2dp\oa2dp.cat','drivers\oa2dpaudio\oa2dpaudio.cat')) {
    $sig = Get-AuthenticodeSignature (Join-Path $PackageRoot $cat)
    if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Thumbprint -ne $expectedSigner) { throw "Invalid/unexpected test signature: $cat ($($sig.Status))." }
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$backup = "C:\ProgramData\OpenA2DP\rollback\BC1-1.6.0-$stamp"
New-Item -ItemType Directory -Force -Path $backup | Out-Null
pnputil /enum-drivers | Out-File (Join-Path $backup 'drivers-before.txt') -Encoding utf8
Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Select-Object Class,FriendlyName,InstanceId,Status | Export-Csv (Join-Path $backup 'pnp-before.csv') -NoTypeInformation -Encoding utf8
$before = @(Get-WindowsDriver -Online -All | Select-Object -ExpandProperty Driver)
$before | Set-Content (Join-Path $backup 'oem-before.txt')
$app = Join-Path $env:ProgramFiles 'OpenA2DP'
if (Test-Path $app) { Copy-Item $app (Join-Path $backup 'OpenA2DP') -Recurse -Force }
$svc = Get-CimInstance Win32_Service -Filter "Name='oa2dpsvc'" -ErrorAction SilentlyContinue
if ($svc) { $svc | Format-List * | Out-File (Join-Path $backup 'service-before.txt'); reg.exe export 'HKLM\SYSTEM\CurrentControlSet\Services\oa2dpsvc' (Join-Path $backup 'oa2dpsvc.reg') /y | Out-Null }
Set-Content (Join-Path $backup 'backup-path.txt') $backup
if ($svc -and $svc.State -eq 'Running') { Stop-Service oa2dpsvc -Force; (Get-Service oa2dpsvc).WaitForStatus('Stopped',[TimeSpan]::FromSeconds(20)) }
$versionedApp = Join-Path $app '1.6.0'
New-Item -ItemType Directory -Force -Path $versionedApp | Out-Null
Copy-Item (Join-Path $PackageRoot 'usermode\*') $versionedApp -Force
$serviceImage = Join-Path $versionedApp 'oa2dpsvc.exe'
$out1 = pnputil /add-driver (Join-Path $PackageRoot 'drivers\oa2dp\oa2dp.inf') /install 2>&1
$rc1 = $LASTEXITCODE
$out1 | Out-File (Join-Path $backup 'pnputil-transport.log') -Encoding utf8
if ($rc1 -notin @(0,3010)) { throw "Transport package staging failed: $rc1" }
$pendingReboot = ($rc1 -eq 3010)
$out2 = pnputil /add-driver (Join-Path $PackageRoot 'drivers\oa2dpaudio\oa2dpaudio.inf') /install 2>&1
$rc2 = $LASTEXITCODE
$out2 | Out-File (Join-Path $backup 'pnputil-audio.log') -Encoding utf8
if ($rc2 -notin @(0,3010)) { throw "Audio package staging failed: $rc2" }
$pendingReboot = $pendingReboot -or ($rc2 -eq 3010)
$after = @(Get-WindowsDriver -Online -All)
$new = @($after | Where-Object { $_.Driver -notin $before -and $_.ProviderName -eq 'OpenA2DP Project' })
$new | Select-Object Driver,OriginalFileName,ProviderName,ClassName,Date,Version | Export-Csv (Join-Path $backup 'new-oem.csv') -NoTypeInformation -Encoding utf8
if (-not $svc) { sc.exe create oa2dpsvc binPath= "`"$serviceImage`"" start= auto DisplayName= 'OpenA2DP Bluetooth Audio' | Out-File (Join-Path $backup 'sc-create.log'); if ($LASTEXITCODE -ne 0) { throw "Service creation failed: $LASTEXITCODE" } }
else { sc.exe config oa2dpsvc binPath= "`"$serviceImage`"" start= auto | Out-File (Join-Path $backup 'sc-config.log'); if ($LASTEXITCODE -ne 0) { throw "Service config failed: $LASTEXITCODE" } }
sc.exe start oa2dpsvc | Out-File (Join-Path $backup 'sc-start.log')
if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne 1056) { throw "Service start failed: $LASTEXITCODE" }
Start-Sleep -Seconds 3
$svcAfter = Get-Service oa2dpsvc
$svcAfter | Format-List * | Out-File (Join-Path $backup 'service-after.txt')
if ($svcAfter.Status -ne 'Running') { throw "Service did not remain Running (state=$($svcAfter.Status))." }
pnputil /enum-drivers | Out-File (Join-Path $backup 'drivers-after.txt') -Encoding utf8
Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Select-Object Class,FriendlyName,InstanceId,Status | Export-Csv (Join-Path $backup 'pnp-after.csv') -NoTypeInformation -Encoding utf8
if ($pendingReboot) { Set-Content (Join-Path $backup 'reboot-required.txt') 'pnputil returned 3010; restart this test VM to finish driver replacement.' }
Write-Output "Installed candidate. Rollback record: $backup; RebootRequired=$pendingReboot"



