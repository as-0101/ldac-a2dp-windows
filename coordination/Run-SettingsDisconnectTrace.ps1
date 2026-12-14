[CmdletBinding()]
param([ValidateSet('Connect','Disconnect')][string]$RequestedState='Disconnect',[ValidateSet('Connected','Disconnected','ConnectError','DisconnectError','Unknown')][string]$SettingsDisplayedState='Connected')
$ErrorActionPreference='Stop'
$traceScript=Join-Path $PSScriptRoot 'Trace-SettingsBluetoothAudio.ps1'
$traceDirectory=Join-Path $PSScriptRoot ('TRACE-AS-KRM-WS-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))

# Run the bounded sampler in a background PowerShell job so the owner can use
# Settings while read-only state collection continues in parallel.
$job=Start-Job -ArgumentList $traceScript,$traceDirectory -ScriptBlock {
    param($scriptPath,$outDir)
    & $scriptPath -Capture -OutputDirectory $outDir -DurationSeconds 90 -IntervalMilliseconds 500
}
Start-Sleep -Seconds 2
& $traceScript -Mark -OutputDirectory $traceDirectory -RequestedState $RequestedState -SettingsDisplayedState $SettingsDisplayedState
Write-Host "Trace is running. In Bluetooth & devices, click '$RequestedState' once for the already-visible OPPO card; do not remove or re-pair it."
[void](Read-Host 'After the single click, press Enter; leave the page/device untouched until capture finishes')
Wait-Job $job | Out-Null
Receive-Job $job
Remove-Job $job
Write-Host "Trace files: $traceDirectory"

