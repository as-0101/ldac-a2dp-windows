$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
# Use only the pre-existing lab certificate inside the designated guest.
# No certificate import, trust changes or private-key export is needed.
if($env:COMPUTERNAME -ne 'WIN2022-CODEX'){throw 'guest only'}
$wdk='C:\A2DP-Research\wdk-nuget-10.0.26100.6584\c\bin\10.0.26100.0\x86'
$sign='C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\signtool.exe'
$cert=@(Get-ChildItem Cert:\LocalMachine\My,Cert:\CurrentUser\My | Where-Object {$_.Subject -like 'CN=OpenA2DP BC1 VM Test Signing*' -and $_.HasPrivateKey})
if($cert.Count -ne 1){throw 'cert count'}
$opts=@('/sha1',$cert[0].Thumbprint,'/fd','SHA256')
if($cert[0].PSParentPath -match 'LocalMachine'){$opts+='/sm'}
# Reuse the signed .18 image unchanged. Check both package members
# against the signed catalog and fail before staging on any mismatch.
if((Get-FileHash pkg\oa2dpaudio.sys).Hash -ne 'F295214E5A56FFB06CA30BE5499C91F278B456678BD146626D0A9192B58DAE61'){throw 'wrong SYS'}
& "$wdk\inf2cat.exe" "/driver:$pwd\pkg" /os:ServerFE_X64 /uselocaltime
if($LASTEXITCODE){throw 'cat'}
& $sign sign @opts pkg\oa2dpaudio.cat
if($LASTEXITCODE){throw 'sign cat'}
foreach($item in 'pkg\oa2dpaudio.sys','pkg\oa2dpaudio.inf'){
& $sign verify /pa /c pkg\oa2dpaudio.cat $item
if($LASTEXITCODE){throw 'verification'}
}
(Get-FileHash pkg\oa2dpaudio.sys).Hash