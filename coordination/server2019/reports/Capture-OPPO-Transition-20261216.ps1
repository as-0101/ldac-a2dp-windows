param(
    [ValidateRange(2,180)][int]$DurationSeconds = 90,
    [string]$OutputPath = 'C:\A2DP-Research\TRACE-OPPO-TRANSITION.jsonl'
)

# This read-only native probe selects the already paired OPPO by its exact friendly name.
# It reads BluetoothGetDeviceInfo flags only; it never issues connect, disconnect, or inquiry commands.
$native = @"
using System;
using System.Runtime.InteropServices;
public static class DotOppoBtState {
  [StructLayout(LayoutKind.Sequential)] public struct SYSTEMTIME { public ushort Year,Month,DayOfWeek,Day,Hour,Minute,Second,Milliseconds; }
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] public struct INFO {
    public uint dwSize; public ulong Address; public uint ClassOfDevice;
    [MarshalAs(UnmanagedType.Bool)] public bool Connected;
    [MarshalAs(UnmanagedType.Bool)] public bool Remembered;
    [MarshalAs(UnmanagedType.Bool)] public bool Authenticated;
    public SYSTEMTIME LastSeen; public SYSTEMTIME LastUsed;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst=248)] public string Name;
  }
  [StructLayout(LayoutKind.Sequential)] public struct SEARCH {
    public uint dwSize;
    [MarshalAs(UnmanagedType.Bool)] public bool Authenticated, Remembered, Unknown, Connected, Inquiry;
    public byte TimeoutMultiplier; public IntPtr Radio;
  }
  [DllImport("bthprops.cpl", SetLastError=true, CharSet=CharSet.Unicode)] static extern IntPtr BluetoothFindFirstDevice(ref SEARCH s, ref INFO i);
  [DllImport("bthprops.cpl", SetLastError=true, CharSet=CharSet.Unicode)] static extern bool BluetoothFindNextDevice(IntPtr h, ref INFO i);
  [DllImport("bthprops.cpl", SetLastError=true)] static extern bool BluetoothFindDeviceClose(IntPtr h);
  [DllImport("bthprops.cpl", SetLastError=true, CharSet=CharSet.Unicode)] static extern uint BluetoothGetDeviceInfo(IntPtr radio, ref INFO i);
  public static string Read() {
    SEARCH s = new SEARCH(); s.dwSize=(uint)Marshal.SizeOf(typeof(SEARCH)); s.Authenticated=true; s.Remembered=true; s.Connected=true;
    INFO i = new INFO(); i.dwSize=(uint)Marshal.SizeOf(typeof(INFO)); IntPtr h=BluetoothFindFirstDevice(ref s, ref i);
    if (h==IntPtr.Zero) return "ENUM_ERROR:"+Marshal.GetLastWin32Error();
    try { do {
      if (!String.Equals(i.Name,"OPPO Enco Buds2",StringComparison.OrdinalIgnoreCase)) continue;
      uint rc=BluetoothGetDeviceInfo(IntPtr.Zero,ref i);
      return rc==0 ? (i.Connected.ToString()+":"+i.Remembered.ToString()+":"+i.Authenticated.ToString()) : "API_ERROR:"+rc.ToString();
    } while(BluetoothFindNextDevice(h,ref i)); return "NO_MATCH"; }
    finally { BluetoothFindDeviceClose(h); }
  }
}
"@
Add-Type -TypeDefinition $native -ErrorAction Stop

# Each sample joins the Bluetooth ACL flag with PnP endpoint presence and service liveness.
# Only booleans, counts, timestamps, and log metadata are persisted; no address or raw log text is emitted.
$dir = Split-Path -Parent $OutputPath
if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
$utf8 = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText($OutputPath, ('{"kind":"start","utc":"' + [DateTime]::UtcNow.ToString('o') + '"}' + [Environment]::NewLine), $utf8)
Write-Output ("READY " + [DateTime]::UtcNow.ToString('o') + " duration=" + $DurationSeconds)

# Sampling is bounded and appends each observation immediately so interruption does not erase prior evidence.
# The loop performs status queries only and leaves Settings, pairing, adapters, drivers, and services untouched.
$deadline = [DateTime]::UtcNow.AddSeconds($DurationSeconds)
while ([DateTime]::UtcNow -lt $deadline) {
    $captured = [DateTime]::UtcNow
    $devices = @(Get-PnpDevice -ErrorAction SilentlyContinue)
    $present = @($devices | Where-Object { $_.Present -and $_.Class -eq 'AudioEndpoint' -and $_.FriendlyName -match 'OPPO Enco Buds2|OpenA2DP Bluetooth Headphones' }).Count
    $media = @($devices | Where-Object { $_.Present -and $_.Class -eq 'MEDIA' -and $_.FriendlyName -like '*OpenA2DP*' }).Count
    $btPresent = @($devices | Where-Object { $_.Present -and $_.Class -eq 'Bluetooth' -and $_.FriendlyName -eq 'OPPO Enco Buds2' }).Count
    $service = (Get-Service -Name oa2dpsvc -ErrorAction SilentlyContinue).Status.ToString()
    $log = Get-Item -LiteralPath "$env:ProgramData\OpenA2DP\oa2dpsvc.log" -ErrorAction SilentlyContinue
    $row = [ordered]@{
        utc=$captured.ToString('o'); bt=[DotOppoBtState]::Read()
        oppoBluetoothPresent=($btPresent -gt 0); audioEndpointPresent=($present -gt 0)
        audioEndpointCount=$present; mediaPresent=($media -gt 0); service=$service
        logBytes=if($log){$log.Length}else{$null}
        logLastWriteUtc=if($log){$log.LastWriteTimeUtc.ToString('o')}else{$null}
    }
    [IO.File]::AppendAllText($OutputPath, (($row | ConvertTo-Json -Compress) + [Environment]::NewLine), $utf8)
    Start-Sleep -Milliseconds 900
}
Write-Output ("DONE " + [DateTime]::UtcNow.ToString('o') + " file=" + $OutputPath)
