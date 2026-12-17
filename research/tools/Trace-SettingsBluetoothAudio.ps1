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
    $dir=Join-Path $PSScriptRoot ('TRACE-SYNTHETIC-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
    New-Item -ItemType Directory -Path $dir | Out-Null
    $events=Join-Path $dir 'events.jsonl'
    $base=[DateTimeOffset]::Now
    $rows=@(
      [ordered]@{eventType='Sample';timestampUtc=$base.UtcDateTime.ToString('o');timestampLocal=$base.ToString('o');requestedState='None';settingsDisplayedState='Connected';bluetoothApiSuccess=$true;bluetoothConnected=$false;remembered=$true;authenticated=$true;serviceState='Stopped';servicePid=0;serviceProcessState='NotRunning';serviceLogLastWriteUtc=$null;openA2dpStatus='not connected (synthetic)';renderEndpointPresent=$false;renderEndpointState='Absent';source='Synthetic'},
      [ordered]@{eventType='SettingsAction';timestampUtc=$base.AddMilliseconds(510).UtcDateTime.ToString('o');timestampLocal=$base.AddMilliseconds(510).ToString('o');requestedState='Disconnect';settingsDisplayedState='Connected';markerSource='synthetic';note='Synthetic marker only; no UI input'},
      [ordered]@{eventType='Sample';timestampUtc=$base.AddMilliseconds(520).UtcDateTime.ToString('o');timestampLocal=$base.AddMilliseconds(520).ToString('o');requestedState='Disconnect';settingsDisplayedState='DisconnectError';bluetoothApiSuccess=$true;bluetoothConnected=$false;remembered=$true;authenticated=$true;serviceState='Stopped';servicePid=0;serviceProcessState='NotRunning';serviceLogLastWriteUtc=$null;openA2dpStatus='not connected (synthetic)';renderEndpointPresent=$false;renderEndpointState='Absent';source='Synthetic'}
    )
    foreach($row in $rows){Write-JsonLine $events $row}
    $read=@(Get-Content -LiteralPath $events | ForEach-Object { $_ | ConvertFrom-Json })
    if ($read.Count -ne 3 -or $read[0].settingsDisplayedState -ne 'Connected' -or $read[2].bluetoothConnected -ne $false -or $read[2].serviceState -ne 'Stopped' -or $read[2].renderEndpointPresent -ne $false -or $read[1].requestedState -ne 'Disconnect' -or $read[2].settingsDisplayedState -ne 'DisconnectError') { throw 'Synthetic trace assertions failed.' }
    Write-Output "SYNTHETIC_TEST=PASS rows=$($read.Count) output=$events"
    exit 0
}

if (!$Capture) { throw 'Specify -Synthetic, -Capture or -Mark.' }
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$eventsPath=Join-Path $OutputDirectory 'events.jsonl'
$markersPath=Join-Path $OutputDirectory 'settings-markers.jsonl'
$ctl=$Oa2dpCtlPath
if ([string]::IsNullOrWhiteSpace($ctl)) {
    $candidateRelative='_candidate-1.6.0.13-btaudio-request-trace-20261213\package-1.6.0.13-host-test-test-signed\service\oa2dpctl.exe'
    foreach($root in @($PSScriptRoot,(Split-Path -Parent $PSScriptRoot))) {
        $candidateCtl=Join-Path $root $candidateRelative
        if (Test-Path -LiteralPath $candidateCtl) { $ctl=$candidateCtl; break }
    }
}
if ([string]::IsNullOrWhiteSpace($ctl) -and -not [string]::IsNullOrWhiteSpace($env:ProgramFiles)) {
    $installedCtl=Join-Path $env:ProgramFiles 'OpenA2DP\oa2dpctl.exe'
    if (Test-Path -LiteralPath $installedCtl) { $ctl=$installedCtl }
}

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
using System.Runtime.InteropServices;
public static class TraceCoreAudio {
 [ComImport,Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class Enumerator {}
 [ComImport,Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface EnumApi { void EnumAudioEndpoints(int flow,uint states,out Collection c); }
 [ComImport,Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Collection { void GetCount(out uint n); void Item(uint i,out Device d); }
 [ComImport,Guid("D666063F-1587-4E43-81F1-B948E807363F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Device { void Activate(); void OpenPropertyStore(); void GetId([MarshalAs(UnmanagedType.LPWStr)]out string id); void GetState(out uint state); }
 public static string Read(Guid endpointGuid) {
  EnumApi e=(EnumApi)new Enumerator(); Collection c=null;
  try { e.EnumAudioEndpoints(0,15,out c); uint n; c.GetCount(out n);
   for(uint i=0;i<n;i++){Device d=null; try {c.Item(i,out d); string id; d.GetId(out id);
    if(id.EndsWith("{"+endpointGuid.ToString()+"}",StringComparison.OrdinalIgnoreCase)){uint s;d.GetState(out s);return s.ToString();}}
    finally {if(d!=null)Marshal.ReleaseComObject(d);}}
   return "Absent";
  } finally {if(c!=null)Marshal.ReleaseComObject(c); if(e!=null)Marshal.ReleaseComObject(e);}
 }
}
"@
}
$endpointGuid=[Guid]'0b2f5e98-577d-4db6-8d70-8348b1d35b13'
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
    $endpointState=[TraceCoreAudio]::Read($endpointGuid)
    $ctlStatus='unavailable'
    if(-not [string]::IsNullOrWhiteSpace($ctl) -and (Test-Path -LiteralPath $ctl)){try{$ctlStatus=((& $ctl status $DeviceAddress 2>&1 | Out-String).Trim()).Replace($DeviceAddress,'<redacted>')}catch{$ctlStatus='error: '+$_.Exception.Message}}
    $logPath=Join-Path $env:ProgramData 'OpenA2DP\oa2dpsvc.log'
    $logWrite=$null
    if(Test-Path -LiteralPath $logPath){$logWrite=(Get-Item -LiteralPath $logPath).LastWriteTimeUtc.ToString('o')}
    $latestRequest='None'
    if(Test-Path -LiteralPath $markersPath){$allMarkers=@(Get-Content -LiteralPath $markersPath -ErrorAction SilentlyContinue); if($allMarkers.Count -gt $seenMarkers){for($i=$seenMarkers;$i -lt $allMarkers.Count;$i++){try{$m=$allMarkers[$i]|ConvertFrom-Json;Write-JsonLine $eventsPath $m;$latestRequest=$m.requestedState;$latestSettingsState=$m.settingsDisplayedState}catch{}};$seenMarkers=$allMarkers.Count}; if($seenMarkers -gt 0){try{$lastMarker=$allMarkers[-1]|ConvertFrom-Json;$latestRequest=$lastMarker.requestedState;$latestSettingsState=$lastMarker.settingsDisplayedState}catch{}}}
    $state=if($apiRc -eq 0){[bool]$bt.connected}else{$null}
    # Each record captures independent OS views under one timestamp so a stale
    # Settings label can be compared with ACL, service, endpoint and log timestamp.
    $row=[ordered]@{eventType='Sample';timestampUtc=$utc.ToString('o');timestampLocal=[DateTimeOffset]::Now.ToString('o');requestedState=$latestRequest;settingsDisplayedState=$latestSettingsState;bluetoothApiSuccess=($apiRc -eq 0);bluetoothApiResult=$apiRc;bluetoothConnected=$state;remembered=([bool]$bt.remembered);authenticated=([bool]$bt.authenticated);serviceState=if($svc){$svc.State}else{'Missing'};servicePid=if($svc){$svc.ProcessId}else{0};serviceProcessState=if($svcProcess){'Running'}else{'NotRunning'};serviceProcessStartUtc=if($svcProcess){$svcProcess.StartTime.ToUniversalTime().ToString('o')}else{$null};serviceLogLastWriteUtc=$logWrite;openA2dpStatus=$ctlStatus;renderEndpointPresent=($endpointState -ne 'Absent');renderEndpointState=$endpointState;source='ReadOnlyHostSampler'}
    Write-JsonLine $eventsPath $row
    Start-Sleep -Milliseconds $IntervalMilliseconds
}
Write-Output "CAPTURE_END=$([DateTimeOffset]::Now.ToString('o')) EVENTS=$eventsPath MARKERS=$markersPath"

