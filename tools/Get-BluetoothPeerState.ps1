[CmdletBinding()]
param(
    [string] $NameContains = 'OPPO Enco Buds2'
)

$ErrorActionPreference = 'Stop'

# Enumerates cached/remembered BR/EDR devices only. It does not issue inquiry,
# connect, disconnect, or pairing operations. The remote address is never printed.
$source = @'
using System;
using System.Runtime.InteropServices;

[StructLayout(LayoutKind.Sequential)]
public struct A2BSystemTime {
    public ushort Year, Month, DayOfWeek, Day, Hour, Minute, Second, Milliseconds;
}

[StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
public struct A2BBluetoothDeviceInfo {
    public uint dwSize;
    public ulong Address;
    public uint ulClassofDevice;
    [MarshalAs(UnmanagedType.Bool)] public bool fConnected;
    [MarshalAs(UnmanagedType.Bool)] public bool fRemembered;
    [MarshalAs(UnmanagedType.Bool)] public bool fAuthenticated;
    public A2BSystemTime stLastSeen;
    public A2BSystemTime stLastUsed;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 248)] public string szName;
}

[StructLayout(LayoutKind.Sequential)]
public struct A2BBluetoothSearchParams {
    public uint dwSize;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnAuthenticated;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnRemembered;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnUnknown;
    [MarshalAs(UnmanagedType.Bool)] public bool fReturnConnected;
    [MarshalAs(UnmanagedType.Bool)] public bool fIssueInquiry;
    public byte cTimeoutMultiplier;
    public IntPtr hRadio;
}

public static class A2BBluetoothReadOnlyState {
    [DllImport("bthprops.cpl", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern IntPtr BluetoothFindFirstDevice(ref A2BBluetoothSearchParams search, ref A2BBluetoothDeviceInfo info);
    [DllImport("bthprops.cpl", CharSet=CharSet.Unicode, SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    static extern bool BluetoothFindNextDevice(IntPtr find, ref A2BBluetoothDeviceInfo info);
    [DllImport("bthprops.cpl", SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    static extern bool BluetoothFindDeviceClose(IntPtr find);

    public static string Find(string contains) {
        var search = new A2BBluetoothSearchParams {
            dwSize = (uint)Marshal.SizeOf(typeof(A2BBluetoothSearchParams)),
            fReturnAuthenticated = true,
            fReturnRemembered = true,
            fReturnUnknown = false,
            fReturnConnected = true,
            fIssueInquiry = false,
            cTimeoutMultiplier = 0,
            hRadio = IntPtr.Zero
        };
        var info = new A2BBluetoothDeviceInfo { dwSize = (uint)Marshal.SizeOf(typeof(A2BBluetoothDeviceInfo)) };
        IntPtr find = BluetoothFindFirstDevice(ref search, ref info);
        if (find == IntPtr.Zero || find == new IntPtr(-1))
            return "MATCH_COUNT=0 ENUM_WIN32=" + Marshal.GetLastWin32Error();
        int matches = 0; bool connected = false, remembered = false, authenticated = false;
        try {
            do {
                if (!String.IsNullOrEmpty(info.szName) && info.szName.IndexOf(contains, StringComparison.OrdinalIgnoreCase) >= 0) {
                    matches++;
                    connected = info.fConnected;
                    remembered = info.fRemembered;
                    authenticated = info.fAuthenticated;
                }
                info = new A2BBluetoothDeviceInfo { dwSize = (uint)Marshal.SizeOf(typeof(A2BBluetoothDeviceInfo)) };
            } while (BluetoothFindNextDevice(find, ref info));
        } finally { BluetoothFindDeviceClose(find); }
        return "MATCH_COUNT=" + matches + (matches == 1 ? " CONNECTED=" + (connected ? 1 : 0) + " REMEMBERED=" + (remembered ? 1 : 0) + " AUTHENTICATED=" + (authenticated ? 1 : 0) : "");
    }
}
'@

Add-Type -TypeDefinition $source -Language CSharp
[A2BBluetoothReadOnlyState]::Find($NameContains)
