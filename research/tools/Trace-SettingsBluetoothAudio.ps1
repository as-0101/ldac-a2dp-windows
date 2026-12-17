[CmdletBinding(DefaultParameterSetName='Synthetic')]
param(
    [Parameter(ParameterSetName='Synthetic')][switch]$Synthetic,
    [Parameter(ParameterSetName='Capture')][switch]$Capture,
    [Parameter(ParameterSetName='Mark')][switch]$Mark,
    [Parameter(ParameterSetName='Mark',Mandatory=$true)][ValidateSet('Connect','Disconnect')][string]$RequestedState,
    [Parameter(ParameterSetName='Mark')][ValidateSet('Connected','Disconnected','ConnectError','DisconnectError','Unknown')][string]$SettingsDisplayedState='Unknown',
    [Parameter(ParameterSetName='Capture',Mandatory=$true)][Parameter(ParameterSetName='Mark',Mandatory=$true)][string]$OutputDirectory,
    [Parameter(ParameterSetName='Capture')][ValidateRange(10,600)][int]$DurationSeconds=120,
    [Parameter(ParameterSetName='Capture')][ValidateRange(100,5000)][int]$IntervalMilliseconds=500,
    [Parameter(ParameterSetName='Capture',Mandatory=$true)][string]$DeviceAddress,
    [Parameter(ParameterSetName='Capture')][string]$Oa2dpCtlPath
)
$ErrorActionPreference='Stop'

function Write-JsonLine([string]$Path,$Value) {
    $Value | ConvertTo-Json -Compress -Depth 8 | Add-Content -LiteralPath $Path -Encoding utf8
}

function Resolve-Oa2dpCtlPath([string]$ExplicitPath,[string]$ServicePathName,[string]$ProgramFilesRoot) {
    if (-not [string]::IsNullOrWhiteSpace($ExplicitPath) -and
        (Test-Path -LiteralPath $ExplicitPath -PathType Leaf)) { return $ExplicitPath }

    if (-not [string]::IsNullOrWhiteSpace($ServicePathName)) {
        $m=[regex]::Match($ServicePathName,'^\s*(?:"(?<quoted>[^"]+\.exe)"|(?<bare>.*?\.exe))(?:\s|$)',[System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
        if ($m.Success) {
            $serviceExe=if($m.Groups['quoted'].Success){$m.Groups['quoted'].Value}else{$m.Groups['bare'].Value}
            $sibling=Join-Path (Split-Path -Parent $serviceExe) 'oa2dpctl.exe'
            if (Test-Path -LiteralPath $sibling -PathType Leaf) { return $sibling }
            # A known service install without its sibling CLI must not fall
            # through to a potentially stale CLI from another version.
            return $null
        }
        return $null
    }

    if ([string]::IsNullOrWhiteSpace($ProgramFilesRoot)) { return $null }
    $installRoot=Join-Path $ProgramFilesRoot 'OpenA2DP'
    if (Test-Path -LiteralPath $installRoot -PathType Container) {
        $versioned=Get-ChildItem -LiteralPath $installRoot -Directory -ErrorAction SilentlyContinue |
            Sort-Object LastWriteTime -Descending
        foreach($folder in $versioned) {
            $candidate=Join-Path $folder.FullName 'oa2dpctl.exe'
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
        $rootCtl=Join-Path $installRoot 'oa2dpctl.exe'
        if (Test-Path -LiteralPath $rootCtl -PathType Leaf) { return $rootCtl }
    }
    return $null
}

function New-ServiceActionCounters {
    return [ordered]@{
        settingsReconnectActions=0
        settingsDisconnectActions=0
        autoReconnectPreferenceSaves=0
        userDisconnectedPreferenceSaves=0
        signallingOpenSuccesses=0
        signallingOpenFailures=0
    }
}

function Convert-CoreAudioStateCode([uint32]$State) {
    switch($State) {
        1 { return 'Active' }
        2 { return 'Disabled' }
        4 { return 'NotPresent' }
        8 { return 'Unplugged' }
        default { return "Unknown($State)" }
    }
}

function New-ServicePlaybackCounters {
    return [ordered]@{
        pcmFormatRunning=0
        pcmFormatStopped=0
        pcmTriggeredStartSucceeded=0
        pcmTriggeredStartFailed=0
        pcmStartFailures=0
        pcmStartWin32Last=$null
        pcmStartResponseBytesLast=$null
        pcmReadFailures=0
        pcmReadWin32Last=$null
        pcmReadFramesLast=$null
        mediaTxWindows=0
        mediaTxSubmittedBytes=0
        mediaTxSubmissionFailures=0
        mediaTxCompletedPackets=0
        mediaTxFailedPackets=0
        mediaTxCompletionWindowsKnown=0
        mediaTxQueuedPacketsLast=$null
        mediaTxQueuedBytesLast=$null
        mediaTxFirstSubmitErrorLast=$null
    }
}

function Update-ServiceActionCounters([System.Collections.IDictionary]$Counters,[string[]]$Lines) {
    foreach($line in $Lines) {
        if($line -match 'BtAudio action received: type=(\d+)') {
            if([int]$matches[1] -eq 1){$Counters.settingsReconnectActions++}
            elseif([int]$matches[1] -eq 2){$Counters.settingsDisconnectActions++}
        }
        if($line -match 'connection preference saved: (\d+)') {
            if([int]$matches[1] -eq 1){$Counters.autoReconnectPreferenceSaves++}
            elseif([int]$matches[1] -eq 2){$Counters.userDisconnectedPreferenceSaves++}
        }
        if($line -match 'signalling channel open \(MTU'){$Counters.signallingOpenSuccesses++}
        if($line -match 'open signalling channel failed: \d+'){$Counters.signallingOpenFailures++}
    }
}

function Update-ServicePlaybackCounters([System.Collections.IDictionary]$Counters,[string[]]$Lines) {
    foreach($line in $Lines) {
        if($line -match 'PCM format running=(\d+)') {
            if([int]$matches[1] -eq 1){$Counters.pcmFormatRunning++}else{$Counters.pcmFormatStopped++}
        }
        if($line -match 'PCM-triggered START completed=([01])') {
            if([int]$matches[1] -eq 1){$Counters.pcmTriggeredStartSucceeded++}else{$Counters.pcmTriggeredStartFailed++}
        }
        if($line -match 'PCM start failed(?: during endpoint setup)?: win32=(\d+) bytes=(\d+) version=(\d+) rate=(\d+) frame_bytes=(\d+) max_frames=(\d+)') {
            $Counters.pcmStartFailures++
            $Counters.pcmStartWin32Last=[uint32]$matches[1]
            $Counters.pcmStartResponseBytesLast=[uint32]$matches[2]
        }
        if($line -match 'PCM read failed; ending session without using stale memory \(win32=(\d+) frames=(\d+)\)') {
            $Counters.pcmReadFailures++
            $Counters.pcmReadWin32Last=[uint32]$matches[1]
            $Counters.pcmReadFramesLast=[uint32]$matches[2]
        }
        $tx=[regex]::Match($line,'media TX window: submitted_bytes=(\d+) submission_failures=(\d+) first_submit_error=(\d+) completed_packets=(\d+|baseline-unavailable) failed_packets=(\d+|baseline-unavailable) queued_packets=(\d+) queued_bytes=(\d+)')
        if($tx.Success) {
            $Counters.mediaTxWindows++
            $Counters.mediaTxSubmittedBytes += [uint64]$tx.Groups[1].Value
            $Counters.mediaTxSubmissionFailures += [uint64]$tx.Groups[2].Value
            $Counters.mediaTxFirstSubmitErrorLast=[uint32]$tx.Groups[3].Value
            $Counters.mediaTxQueuedPacketsLast=[uint32]$tx.Groups[6].Value
            $Counters.mediaTxQueuedBytesLast=[uint32]$tx.Groups[7].Value
            if($tx.Groups[4].Value -ne 'baseline-unavailable' -and $tx.Groups[5].Value -ne 'baseline-unavailable') {
                $Counters.mediaTxCompletedPackets += [uint64]$tx.Groups[4].Value
                $Counters.mediaTxFailedPackets += [uint64]$tx.Groups[5].Value
                $Counters.mediaTxCompletionWindowsKnown++
            }
        }
    }
}

function Read-NewServiceLogLines([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return @() }
    $stream=$null
    $reader=$null
    try {
        $stream=[System.IO.File]::Open($Path,[System.IO.FileMode]::Open,[System.IO.FileAccess]::Read,[System.IO.FileShare]::ReadWrite)
        if($stream.Length -lt $script:serviceLogByteOffset) {
            $script:serviceLogByteOffset=0
            $script:serviceLogPartialLine=''
        }
        [void]$stream.Seek($script:serviceLogByteOffset,[System.IO.SeekOrigin]::Begin)
        $reader=New-Object System.IO.StreamReader($stream,[System.Text.Encoding]::UTF8,$true,4096,$true)
        $newText=$reader.ReadToEnd()
        $script:serviceLogByteOffset=$stream.Position
        $combined=$script:serviceLogPartialLine+$newText
        $parts=$combined -split "`n"
        if($combined.EndsWith("`n")) {
            $script:serviceLogPartialLine=''
            $complete=$parts
        } else {
            $script:serviceLogPartialLine=$parts[-1]
            if($parts.Count -gt 1){$complete=$parts[0..($parts.Count-2)]}else{$complete=@()}
        }
        if($complete.Count -gt 0){
            Update-ServiceActionCounters -Counters $script:serviceLogActionCounters -Lines $complete
            Update-ServicePlaybackCounters -Counters $script:serviceLogPlaybackCounters -Lines $complete
        }
        return @($complete.Count)
    } finally {
        if($reader){$reader.Dispose()}
        if($stream){$stream.Dispose()}
    }
}

# Marker mode records the owner's manual intent only; it never sends a UI,
# Bluetooth, PnP, or service command to the machine.
if ($Mark) {
    if (!(Test-Path -LiteralPath $OutputDirectory -PathType Container)) { throw "Trace directory does not exist: $OutputDirectory" }
    $markerPath=Join-Path $OutputDirectory 'settings-markers.jsonl'
    $entry=[ordered]@{eventType='SettingsAction';timestampUtc=[DateTime]::UtcNow.ToString('o');timestampLocal=[DateTimeOffset]::Now.ToString('o');requestedState=$RequestedState;settingsDisplayedState=$SettingsDisplayedState;markerSource='owner-manual';note='Marker timestamp is recorded immediately before the owner clicks the Settings button.'}
    Write-JsonLine $markerPath $entry
    Write-Output (ConvertTo-Json $entry -Compress)
    exit 0
}

# Synthetic mode exercises JSONL ordering and disconnected/stale-UI fields
# using fabricated values, without loading Bluetooth or Core Audio APIs.
if ($Synthetic) {
    $dir=Join-Path $PSScriptRoot ('TRACE-SYNTHETIC-'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
    New-Item -ItemType Directory -Path $dir | Out-Null
    $events=Join-Path $dir 'events.jsonl'
    $base=[DateTimeOffset]::Now
    $testCounts=New-ServiceActionCounters
    Update-ServiceActionCounters -Counters $testCounts -Lines @('BtAudio action received: type=1','connection preference saved: 1','signalling channel open (MTU 672)','open signalling channel failed: 121','BtAudio action received: type=2','connection preference saved: 2')
    if($testCounts.settingsReconnectActions -ne 1 -or $testCounts.settingsDisconnectActions -ne 1 -or $testCounts.autoReconnectPreferenceSaves -ne 1 -or $testCounts.userDisconnectedPreferenceSaves -ne 1 -or $testCounts.signallingOpenSuccesses -ne 1 -or $testCounts.signallingOpenFailures -ne 1){throw 'Synthetic service-log counter assertions failed.'}
    $fakeInstall=Join-Path $dir 'Program Files\OpenA2DP\1.6.0'
    New-Item -ItemType Directory -Force -Path $fakeInstall | Out-Null
    $fakeService=Join-Path $fakeInstall 'oa2dpsvc.exe'
    $fakeCtl=Join-Path $fakeInstall 'oa2dpctl.exe'
    New-Item -ItemType File -Force -Path $fakeService,$fakeCtl | Out-Null
    $resolvedCtl=Resolve-Oa2dpCtlPath -ServicePathName ('"'+$fakeService+'"') -ProgramFilesRoot $dir
    if($resolvedCtl -ne $fakeCtl){throw 'Synthetic service-matched oa2dpctl path assertion failed.'}
    Remove-Item -LiteralPath $fakeCtl
    $staleRoot=Join-Path $dir 'Program Files\OpenA2DP\oa2dpctl.exe'
    New-Item -ItemType File -Force -Path $staleRoot | Out-Null
    $resolvedCtl=Resolve-Oa2dpCtlPath -ServicePathName ('"'+$fakeService+'"') -ProgramFilesRoot $dir
    if($null -ne $resolvedCtl){throw 'Synthetic mismatched CLI fallback assertion failed.'}
    $resolvedCtl=Resolve-Oa2dpCtlPath -ProgramFilesRoot (Join-Path $dir 'Program Files')
    if($resolvedCtl -ne $staleRoot){throw 'Synthetic no-service fallback assertion failed.'}
    $testLog=Join-Path $dir 'service.log'
    [System.IO.File]::WriteAllText($testLog,'BtAudio action received: type=1',[System.Text.UTF8Encoding]::new($false))
    $script:serviceLogByteOffset=0L
    $script:serviceLogPartialLine=''
    $script:serviceLogActionCounters=New-ServiceActionCounters
    [void](Read-NewServiceLogLines -Path $testLog)
    if($script:serviceLogActionCounters.settingsReconnectActions -ne 0){throw 'Synthetic partial service-log line was counted early.'}
    [System.IO.File]::AppendAllText($testLog,"`r`nconnection preference saved: 1`r`nsignalling channel open (MTU 679)`r`nopen signalling channel failed: 121`r`n",[System.Text.UTF8Encoding]::new($false))
    [void](Read-NewServiceLogLines -Path $testLog)
    if($script:serviceLogActionCounters.settingsReconnectActions -ne 1 -or $script:serviceLogActionCounters.autoReconnectPreferenceSaves -ne 1 -or $script:serviceLogActionCounters.signallingOpenSuccesses -ne 1 -or $script:serviceLogActionCounters.signallingOpenFailures -ne 1){throw 'Synthetic incremental service-log read assertions failed.'}
    [System.IO.File]::AppendAllText($testLog,'BtAudio action received: type=2',[System.Text.UTF8Encoding]::new($false))
    [void](Read-NewServiceLogLines -Path $testLog)
    if($script:serviceLogActionCounters.settingsDisconnectActions -ne 0){throw 'Synthetic final partial service-log line was counted early.'}
    [System.IO.File]::AppendAllText($testLog,"`r`nconnection preference saved: 2`r`n",[System.Text.UTF8Encoding]::new($false))
    [void](Read-NewServiceLogLines -Path $testLog)
    if($script:serviceLogActionCounters.settingsDisconnectActions -ne 1 -or $script:serviceLogActionCounters.userDisconnectedPreferenceSaves -ne 1){throw 'Synthetic second incremental service-log read assertions failed.'}
    $testCounts=$script:serviceLogActionCounters
    $script:serviceLogPlaybackCounters=New-ServicePlaybackCounters
    Update-ServicePlaybackCounters -Counters $script:serviceLogPlaybackCounters -Lines @(
      'PCM format running=1 rate=48000 channels=2 bits=32 signalling=1 media=1 endpoint=1 streaming=0 disconnected=0',
      'PCM-triggered START completed=1',
      'PCM start failed: win32=21 bytes=0 version=0 rate=0 frame_bytes=0 max_frames=0',
      'PCM read failed; ending session without using stale memory (win32=121 frames=256)',
      'media TX window: submitted_bytes=512 submission_failures=1 first_submit_error=5 completed_packets=2 failed_packets=1 queued_packets=3 queued_bytes=72',
      'media TX window: submitted_bytes=0 submission_failures=0 first_submit_error=0 completed_packets=baseline-unavailable failed_packets=baseline-unavailable queued_packets=0 queued_bytes=0'
    )
    $playbackCounts=$script:serviceLogPlaybackCounters
    if($playbackCounts.pcmFormatRunning -ne 1 -or $playbackCounts.pcmTriggeredStartSucceeded -ne 1 -or $playbackCounts.pcmStartFailures -ne 1 -or $playbackCounts.pcmStartWin32Last -ne 21 -or $playbackCounts.pcmReadFailures -ne 1 -or $playbackCounts.pcmReadWin32Last -ne 121 -or $playbackCounts.mediaTxWindows -ne 2 -or $playbackCounts.mediaTxSubmittedBytes -ne 512 -or $playbackCounts.mediaTxFailedPackets -ne 1 -or $playbackCounts.mediaTxCompletionWindowsKnown -ne 1 -or $playbackCounts.mediaTxQueuedBytesLast -ne 0){throw 'Synthetic playback-counter assertions failed.'}
    if((Convert-CoreAudioStateCode 1) -ne 'Active' -or (Convert-CoreAudioStateCode 4) -ne 'NotPresent' -or (Convert-CoreAudioStateCode 8) -ne 'Unplugged'){throw 'Synthetic Core Audio state-code assertions failed.'}
    $rows=@(
      [ordered]@{eventType='Sample';timestampUtc=$base.UtcDateTime.ToString('o');timestampLocal=$base.ToString('o');requestedState='None';settingsDisplayedState='Connected';bluetoothApiSuccess=$true;bluetoothConnected=$false;remembered=$true;authenticated=$true;serviceState='Stopped';servicePid=0;serviceProcessState='NotRunning';serviceLogLastWriteUtc=$null;serviceLogActionCounts=(New-ServiceActionCounters);serviceLogPlaybackCounts=$playbackCounts;openA2dpStatus='not connected (synthetic)';renderEndpointPresent=$false;renderEndpointEnumerated=$false;renderEndpointActive=$false;renderEndpointState='AbsentFromMmdevice';renderEndpoints=@();source='Synthetic'},
      [ordered]@{eventType='SettingsAction';timestampUtc=$base.AddMilliseconds(510).UtcDateTime.ToString('o');timestampLocal=$base.AddMilliseconds(510).ToString('o');requestedState='Disconnect';settingsDisplayedState='Connected';markerSource='synthetic';note='Synthetic marker only; no UI input'},
      [ordered]@{eventType='Sample';timestampUtc=$base.AddMilliseconds(520).UtcDateTime.ToString('o');timestampLocal=$base.AddMilliseconds(520).ToString('o');requestedState='Disconnect';settingsDisplayedState='DisconnectError';bluetoothApiSuccess=$true;bluetoothConnected=$false;remembered=$true;authenticated=$true;serviceState='Stopped';servicePid=0;serviceProcessState='NotRunning';serviceLogLastWriteUtc=$null;serviceLogActionCounts=$testCounts;serviceLogPlaybackCounts=$playbackCounts;openA2dpStatus='not connected (synthetic)';renderEndpointPresent=$false;renderEndpointEnumerated=$false;renderEndpointActive=$false;renderEndpointState='AbsentFromMmdevice';renderEndpoints=@();source='Synthetic'}
    )
    foreach($row in $rows){Write-JsonLine $events $row}
    $read=@(Get-Content -LiteralPath $events | ForEach-Object { $_ | ConvertFrom-Json })
    if ($read.Count -ne 3 -or $read[0].settingsDisplayedState -ne 'Connected' -or $read[2].bluetoothConnected -ne $false -or $read[2].serviceState -ne 'Stopped' -or $read[2].renderEndpointPresent -ne $false -or $read[2].renderEndpointEnumerated -ne $false -or $read[2].renderEndpointActive -ne $false -or $read[2].renderEndpointState -ne 'AbsentFromMmdevice' -or $read[1].requestedState -ne 'Disconnect' -or $read[2].settingsDisplayedState -ne 'DisconnectError' -or $read[2].serviceLogActionCounts.settingsReconnectActions -ne 1 -or $read[2].serviceLogActionCounts.settingsDisconnectActions -ne 1 -or $read[2].serviceLogActionCounts.signallingOpenFailures -ne 1 -or $read[2].serviceLogPlaybackCounts.pcmStartWin32Last -ne 21 -or $read[2].serviceLogPlaybackCounts.mediaTxFailedPackets -ne 1) { throw 'Synthetic trace assertions failed.' }
    Write-Output "SYNTHETIC_TEST=PASS rows=$($read.Count) output=$events"
    exit 0
}

if (!$Capture) { throw 'Specify -Synthetic, -Capture or -Mark.' }
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$eventsPath=Join-Path $OutputDirectory 'events.jsonl'
$markersPath=Join-Path $OutputDirectory 'settings-markers.jsonl'
$svcForPath=Get-CimInstance Win32_Service -Filter "Name='oa2dpsvc'" -ErrorAction SilentlyContinue
$ctl=Resolve-Oa2dpCtlPath -ExplicitPath $Oa2dpCtlPath -ServicePathName $(if($svcForPath){$svcForPath.PathName}else{''}) -ProgramFilesRoot $env:ProgramFiles
$logPath=Join-Path $env:ProgramData 'OpenA2DP\oa2dpsvc.log'
$script:serviceLogByteOffset=if(Test-Path -LiteralPath $logPath -PathType Leaf){(Get-Item -LiteralPath $logPath).Length}else{0L}
$script:serviceLogPartialLine=''
$script:serviceLogActionCounters=New-ServiceActionCounters
$script:serviceLogPlaybackCounters=New-ServicePlaybackCounters

if (-not ('TraceHostOppo' -as [type])) {
    Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class TraceHostOppo {
 [StructLayout(LayoutKind.Explicit,Size=560)] public struct Info {
  [FieldOffset(0)] public uint size; [FieldOffset(8)] public ulong address;
  [FieldOffset(20)] public int connected; [FieldOffset(24)] public int remembered;
  [FieldOffset(28)] public int authenticated;
 }
 [DllImport("bthprops.cpl", SetLastError=false)] static extern uint BluetoothGetDeviceInfo(IntPtr radio,ref Info info);
 public static Info Read(string hex,out uint rc) {
  ulong address=Convert.ToUInt64(hex,16); Info i=new Info{size=560,address=address};
  rc=BluetoothGetDeviceInfo(IntPtr.Zero,ref i); return i;
 }
}
"@
}
if (-not ('TraceCoreAudio' -as [type])) {
    Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Security.Cryptography;
using System.Text;
using System.Runtime.InteropServices;
[StructLayout(LayoutKind.Sequential)] public struct TracePropertyKey { public Guid fmtid; public uint pid; }
[StructLayout(LayoutKind.Explicit,Size=24)] public struct TracePropVariant { [FieldOffset(0)] public ushort vt; [FieldOffset(8)] public IntPtr pwszVal; }
public static class TraceCoreAudio {
 [ComImport,Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class Enumerator {}
 [ComImport,Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface EnumApi { void EnumAudioEndpoints(int flow,uint states,out Collection c); }
 [ComImport,Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Collection { void GetCount(out uint n); void Item(uint i,out Device d); }
 [ComImport,Guid("D666063F-1587-4E43-81F1-B948E807363F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Device { void Activate(); void OpenPropertyStore(int stgm,out PropertyStore store); void GetId([MarshalAs(UnmanagedType.LPWStr)]out string id); void GetState(out uint state); }
 [ComImport,Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface PropertyStore { void GetCount(out uint c); void GetAt(uint i,out TracePropertyKey key); void GetValue(ref TracePropertyKey key,out TracePropVariant value); void SetValue(ref TracePropertyKey key,ref TracePropVariant value); void Commit(); }
 [DllImport("ole32.dll")] static extern int PropVariantClear(ref TracePropVariant value);
 public static string[] ReadAll() {
  EnumApi e=(EnumApi)new Enumerator(); Collection c=null; List<string> rows=new List<string>();
  try { e.EnumAudioEndpoints(0,15,out c); uint n; c.GetCount(out n); TracePropertyKey friendlyNameKey=new TracePropertyKey{fmtid=new Guid("A45C254E-DF1C-4EFD-8020-67D146A850E0"),pid=14};
   for(uint i=0;i<n;i++){Device d=null;PropertyStore store=null;TracePropVariant value=new TracePropVariant();try{c.Item(i,out d);string id;uint state;d.GetId(out id);d.GetState(out state);string name="Unknown";try{d.OpenPropertyStore(0,out store);store.GetValue(ref friendlyNameKey,out value);if(value.vt==31&&value.pwszVal!=IntPtr.Zero)name=Marshal.PtrToStringUni(value.pwszVal);else if(value.vt==8&&value.pwszVal!=IntPtr.Zero)name=Marshal.PtrToStringUni(value.pwszVal);}catch{}finally{if(store!=null)Marshal.ReleaseComObject(store);if(value.vt!=0)PropVariantClear(ref value);}using(SHA256 sha=SHA256.Create()){byte[] digest=sha.ComputeHash(Encoding.UTF8.GetBytes(id));StringBuilder hash=new StringBuilder(12);for(int j=0;j<6;j++)hash.Append(digest[j].ToString("X2"));rows.Add(state+"\t"+name+"\t"+hash.ToString());}}
    finally{if(d!=null)Marshal.ReleaseComObject(d);}}
   return rows.ToArray();
  } finally {if(c!=null)Marshal.ReleaseComObject(c);if(e!=null)Marshal.ReleaseComObject(e);}
 }
}
"@
}
$seenMarkers=0
$latestSettingsState='Unknown'
$deadline=[DateTime]::UtcNow.AddSeconds($DurationSeconds)
Write-Output "CAPTURE_START=$([DateTimeOffset]::Now.ToString('o')) OUTPUT=$OutputDirectory"
while([DateTime]::UtcNow -lt $deadline) {
    $utc=[DateTime]::UtcNow
    $apiRc=[uint32]0
    $bt=[TraceHostOppo]::Read($DeviceAddress,[ref]$apiRc)
    $svc=Get-CimInstance Win32_Service -Filter "Name='oa2dpsvc'" -ErrorAction SilentlyContinue
    $svcProcess=$null
    if($svc -and $svc.ProcessId -gt 0){$svcProcess=Get-Process -Id $svc.ProcessId -ErrorAction SilentlyContinue}
    $renderEndpoints=@([TraceCoreAudio]::ReadAll() | ForEach-Object { $parts=$_ -split "`t",3; if($parts.Count -eq 3){[ordered]@{state=(Convert-CoreAudioStateCode ([uint32]$parts[0]));name=$parts[1];idHash=$parts[2]}} })
    $targetEndpoints=@($renderEndpoints | Where-Object { $_.name -match 'OpenA2DP|OPPO' })
    $endpointState=if($targetEndpoints.Count -gt 0){(@($targetEndpoints | ForEach-Object state | Sort-Object -Unique) -join ',')}else{'AbsentFromMmdevice'}
    $endpointActive=[bool](@($targetEndpoints | Where-Object state -eq 'Active').Count -gt 0)
    $ctlStatus='unavailable'
    if(-not [string]::IsNullOrWhiteSpace($ctl) -and (Test-Path -LiteralPath $ctl)){try{$ctlStatus=((& $ctl status $DeviceAddress 2>&1 | Out-String).Trim()).Replace($DeviceAddress,'<redacted>')}catch{$ctlStatus='error: '+$_.Exception.Message}}
    $logWrite=$null
    if(Test-Path -LiteralPath $logPath){$logWrite=(Get-Item -LiteralPath $logPath).LastWriteTimeUtc.ToString('o')}
    [void](Read-NewServiceLogLines -Path $logPath)
    $latestRequest='None'
    if(Test-Path -LiteralPath $markersPath){$allMarkers=@(Get-Content -LiteralPath $markersPath -ErrorAction SilentlyContinue); if($allMarkers.Count -gt $seenMarkers){for($i=$seenMarkers;$i -lt $allMarkers.Count;$i++){try{$m=$allMarkers[$i]|ConvertFrom-Json;Write-JsonLine $eventsPath $m;$latestRequest=$m.requestedState;$latestSettingsState=$m.settingsDisplayedState}catch{}};$seenMarkers=$allMarkers.Count}; if($seenMarkers -gt 0){try{$lastMarker=$allMarkers[-1]|ConvertFrom-Json;$latestRequest=$lastMarker.requestedState;$latestSettingsState=$lastMarker.settingsDisplayedState}catch{}}}
    $state=if($apiRc -eq 0){[bool]$bt.connected}else{$null}
    # Each record captures independent OS views under one timestamp so a stale
    # Settings label can be compared with ACL, service, endpoint and log timestamp.
    $row=[ordered]@{eventType='Sample';timestampUtc=$utc.ToString('o');timestampLocal=[DateTimeOffset]::Now.ToString('o');requestedState=$latestRequest;settingsDisplayedState=$latestSettingsState;bluetoothApiSuccess=($apiRc -eq 0);bluetoothApiResult=$apiRc;bluetoothConnected=$state;remembered=([bool]$bt.remembered);authenticated=([bool]$bt.authenticated);serviceState=if($svc){$svc.State}else{'Missing'};servicePid=if($svc){$svc.ProcessId}else{0};serviceProcessState=if($svcProcess){'Running'}else{'NotRunning'};serviceProcessStartUtc=if($svcProcess){$svcProcess.StartTime.ToUniversalTime().ToString('o')}else{$null};serviceLogLastWriteUtc=$logWrite;serviceLogActionCounts=$script:serviceLogActionCounters;serviceLogPlaybackCounts=$script:serviceLogPlaybackCounters;openA2dpStatus=$ctlStatus;renderEndpointPresent=($targetEndpoints.Count -gt 0);renderEndpointEnumerated=($targetEndpoints.Count -gt 0);renderEndpointActive=$endpointActive;renderEndpointState=$endpointState;renderEndpoints=$renderEndpoints;source='ReadOnlyHostSampler'}
    Write-JsonLine $eventsPath $row
    Start-Sleep -Milliseconds $IntervalMilliseconds
}
Write-Output "CAPTURE_END=$([DateTimeOffset]::Now.ToString('o')) EVENTS=$eventsPath MARKERS=$markersPath"

