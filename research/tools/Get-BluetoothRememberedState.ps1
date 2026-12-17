[CmdletBinding()]
param(
    [string] $DeviceName = 'OPPO Enco Buds2'
)

$ErrorActionPreference = 'Stop'

# Read-only enumeration of Windows' remembered BR/EDR device list. This does not
# issue an inquiry, connect, disconnect, pair, or unpair. It intentionally emits
# no device address or device name. A zero match is meaningful only when the
# enumeration reached ERROR_NO_MORE_ITEMS; other errors are reported as unknown.
$source = @'
using System;
using System.Runtime.InteropServices;

[StructLayout(LayoutKind.Sequential)]
public struct A2BRememberedSystemTime {
    public ushort Year, Month, DayOfWeek, Day, Hour, Minute, Second, Milliseconds;
}

[StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
public struct A2BRememberedDeviceInfo {
    public uint dwSize;
    public ulong Address;
    public uint ulClassofDevice;
    [MarshalAs(UnmanagedType.Bool)] public bool fConnected;
    [MarshalAs(UnmanagedType.Bool)] public bool fRemembered;
    [MarshalAs(UnmanagedType.Bool)] public bool fAuthenticated;
    public A2BRememberedSystemTime stLastSeen;
    public A2BRememberedSystemTime stLastUsed;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst=248)] public string szName;
}

[StructLayout(LayoutKind.Sequential)]
public struct A2BRememberedSearchParams {
    public uint dwSize;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnAuthenticated;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnRemembered;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnUnknown;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnConnected;
    [MarshalAs(UnmanagedType.Bool)] public bool fIssueInquiry;
    public byte cTimeoutMultiplier;
    public IntPtr hRadio;
}

public static class A2BRememberedDeviceProbe {
    [DllImport("bthprops.cpl", SetLastError=true)]
    static extern IntPtr BluetoothFindFirstDevice(ref A2BRememberedSearchParams search,
                                                   ref A2BRememberedDeviceInfo info);
    [DllImport("bthprops.cpl", SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    static extern bool BluetoothFindNextDevice(IntPtr find, ref A2BRememberedDeviceInfo info);
    [DllImport("bthprops.cpl", SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    static extern bool BluetoothFindDeviceClose(IntPtr find);

    public static string FindExactName(string targetName) {
        var search = new A2BRememberedSearchParams {
            dwSize = (uint)Marshal.SizeOf(typeof(A2BRememberedSearchParams)),
            fReturnAuthenticated = false,
            fReturnRemembered = true,
            fReturnUnknown = false,
            fReturnConnected = false,
            fIssueInquiry = false,
            cTimeoutMultiplier = 0,
            hRadio = IntPtr.Zero
        };
        var info = new A2BRememberedDeviceInfo {
            dwSize = (uint)Marshal.SizeOf(typeof(A2BRememberedDeviceInfo))
        };
        IntPtr find = BluetoothFindFirstDevice(ref search, ref info);
        if (find == IntPtr.Zero || find == new IntPtr(-1)) {
            int firstError = Marshal.GetLastWin32Error();
            return firstError == 259
                ? "ENUMERATION=COMPLETE MATCH_COUNT=0"
                : "ENUMERATION=ERROR WIN32=" + firstError;
        }

        int matches = 0;
        bool remembered = false, authenticated = false, connected = false;
        int terminalError = 0;
        try {
            do {
                if (!String.IsNullOrEmpty(info.szName) &&
                    String.Equals(info.szName, targetName, StringComparison.OrdinalIgnoreCase)) {
                    matches++;
                    remembered = info.fRemembered;
                    authenticated = info.fAuthenticated;
                    connected = info.fConnected;
                }
                info = new A2BRememberedDeviceInfo {
                    dwSize = (uint)Marshal.SizeOf(typeof(A2BRememberedDeviceInfo))
                };
            } while (BluetoothFindNextDevice(find, ref info));
            terminalError = Marshal.GetLastWin32Error();
        } finally {
            BluetoothFindDeviceClose(find);
        }

        if (terminalError != 259)
            return "ENUMERATION=ERROR WIN32=" + terminalError + " MATCH_COUNT=" + matches;
        if (matches != 1)
            return "ENUMERATION=COMPLETE MATCH_COUNT=" + matches;
        return "ENUMERATION=COMPLETE MATCH_COUNT=1 REMEMBERED=" + (remembered ? 1 : 0) +
               " AUTHENTICATED=" + (authenticated ? 1 : 0) + " CONNECTED=" + (connected ? 1 : 0);
    }
}
'@

if (-not ('A2BRememberedDeviceProbe' -as [type])) {
    Add-Type -TypeDefinition $source -Language CSharp
}

[A2BRememberedDeviceProbe]::FindExactName($DeviceName)
