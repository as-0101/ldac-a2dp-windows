[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidatePattern('^DotOPPO-[A-Za-z0-9-]+$')][string]$SessionName,
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [ValidateRange(10,180)][int]$MaxDurationSeconds=90,
    [string]$ProviderFile='C:\A2DP-Research\oppo-tests\providers-smoke.txt'
)
$ErrorActionPreference='Stop'

if(!(Test-Path -LiteralPath $ProviderFile -PathType Leaf)){throw 'ETW provider file is missing.'}
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$etl=Join-Path $OutputDirectory ($SessionName+'.etl')
$xmlPath=Join-Path $OutputDirectory ($SessionName+'.xml')
$tracerptSummary=Join-Path $OutputDirectory ($SessionName+'-tracerpt.txt')
$summaryPath=Join-Path $OutputDirectory ($SessionName+'-summary.json')
$stopPath=Join-Path $OutputDirectory ($SessionName+'.stop')
foreach($p in @($etl,$xmlPath,$tracerptSummary,$summaryPath,$stopPath)){if(Test-Path -LiteralPath $p){throw 'Capture output path already exists; choose a fresh directory.'}}

$activeBefore=(& logman.exe query -ets 2>&1 | Out-String)
if($activeBefore -match [regex]::Escape($SessionName)){throw 'A trace with this session name is already active.'}
$create=(& logman.exe create trace $SessionName -pf $ProviderFile -o $etl -ow -ets 2>&1 | Out-String)
if($LASTEXITCODE -ne 0){throw 'logman could not create the trace session.'}
$activeNow=(& logman.exe query -ets 2>&1 | Out-String)
if($activeNow -notmatch [regex]::Escape($SessionName)){
    & logman.exe stop $SessionName -ets 2>&1 | Out-Null
    throw 'The trace session did not appear in the active session list.'
}

$startedUtc=[DateTime]::UtcNow
$stopReason='timeout'
Write-Output ("TRACE_READY name={0} startedUtc={1} maxSeconds={2}" -f $SessionName,$startedUtc.ToString('o'),$MaxDurationSeconds)
try {
    $deadline=$startedUtc.AddSeconds($MaxDurationSeconds)
    while([DateTime]::UtcNow -lt $deadline){
        if(Test-Path -LiteralPath $stopPath){$stopReason='stop-marker';break}
        Start-Sleep -Milliseconds 250
    }
} finally {
    $duringStop=(& logman.exe query -ets 2>&1 | Out-String)
    if($duringStop -match [regex]::Escape($SessionName)){
        & logman.exe stop $SessionName -ets 2>&1 | Out-Null
        if($LASTEXITCODE -ne 0){throw 'logman failed to stop the trace session.'}
    }
}

$stoppedUtc=[DateTime]::UtcNow
$activeAfter=(& logman.exe query -ets 2>&1 | Out-String)
$sessionRemains=($activeAfter -match [regex]::Escape($SessionName))
if($sessionRemains){throw 'Trace session remains active after stop.'}
$decode=(& tracerpt.exe $etl -o $xmlPath -of XML -summary $tracerptSummary -y 2>&1 | Out-String)
if($LASTEXITCODE -ne 0){throw 'tracerpt failed to decode the ETL.'}

[xml]$doc=Get-Content -LiteralPath $xmlPath -Raw
$events=@($doc.SelectNodes("//*[local-name()='Event']"))
$counts=@{}
foreach($e in $events){
    $sys=$e.SelectSingleNode("./*[local-name()='System']")
    if(!$sys){continue}
    $provider=$sys.SelectSingleNode("./*[local-name()='Provider']")
    $eventId=$sys.SelectSingleNode("./*[local-name()='EventID']")
    if(!$provider -or !$eventId){continue}
    $name=$provider.GetAttribute('Name')
    if(!$name){$name=$provider.GetAttribute('Guid')}
    $key='{0}/EventID-{1}' -f $name,$eventId.InnerText
    if(!$counts.ContainsKey($key)){$counts[$key]=0}
    $counts[$key]++
}
$summary=[ordered]@{
    sessionName=$SessionName
    startUtc=$startedUtc.ToString('o')
    stopUtc=$stoppedUtc.ToString('o')
    maxDurationSeconds=$MaxDurationSeconds
    stopReason=$stopReason
    etlBytes=(Get-Item -LiteralPath $etl).Length
    eventRecords=$events.Count
    eventCounts=$counts
    sessionStopped=(-not $sessionRemains)
    payloadRecords=@($events|Where-Object { $n=$_.SelectSingleNode("./*[local-name()='System']/*[local-name()='EventID']"); $n -and $n.InnerText -ne '0' }).Count
}
$summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $summaryPath -Encoding utf8
Write-Output ("TRACE_STOPPED name={0} reason={1} etlBytes={2} records={3} payload={4} summary={5}" -f $SessionName,$stopReason,$summary.etlBytes,$summary.eventRecords,$summary.payloadRecords,$summaryPath)
