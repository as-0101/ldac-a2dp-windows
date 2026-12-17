[CmdletBinding(SupportsShouldProcess = $true, ConfirmImpact = 'High')]
param(
    [ValidateSet('Status', 'BasicSupport', 'Reconnect', 'Disconnect')]
    [string] $Action = 'Status'
)

$ErrorActionPreference = 'Stop'

# Direct KSCATEGORY_AUDIO fallback for the case where Core Audio has removed its
# MMDevice endpoint. It selects only an interface whose path identifies the
# OpenA2DP topology filter. Status is enumeration only; BasicSupport is a
# no-payload capability query; the two one-shot actions are sent once only.

$source = @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

[StructLayout(LayoutKind.Sequential)]
public struct A2BSPDeviceInterfaceData { public int cbSize; public Guid InterfaceClassGuid; public int Flags; public IntPtr Reserved; }
[StructLayout(LayoutKind.Sequential)]
public struct A2BKSPROPERTY_DIRECT { public Guid Set; public uint Id; public uint Flags; }

public static class A2BDirectFilterProperty {
    const uint DIGCF_PRESENT = 0x2, DIGCF_DEVICEINTERFACE = 0x10;
    const uint OPEN_EXISTING = 3, FILE_ATTRIBUTE_NORMAL = 0x80;
    const uint GENERIC_READ = 0x80000000, GENERIC_WRITE = 0x40000000;
    const uint FILE_SHARE_READ = 1, FILE_SHARE_WRITE = 2;
    const uint IOCTL_KS_PROPERTY = 0x002F0003; // CTL_CODE(FILE_DEVICE_KS, 0, METHOD_NEITHER, FILE_ANY_ACCESS)
    static readonly Guid KsAudioCategory = new Guid("6994AD04-93EF-11D0-A3CC-00A0C9223196");
    static readonly Guid BtAudioSet = new Guid("7FA06C40-B8F6-4C7E-8556-E8C33A12E54D");

    [DllImport("setupapi.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern IntPtr SetupDiGetClassDevs(ref Guid classGuid, IntPtr enumerator, IntPtr hwndParent, uint flags);
    [DllImport("setupapi.dll", SetLastError=true)]
    static extern bool SetupDiEnumDeviceInterfaces(IntPtr set, IntPtr deviceInfo, ref Guid classGuid, uint index, ref A2BSPDeviceInterfaceData data);
    [DllImport("setupapi.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern bool SetupDiGetDeviceInterfaceDetail(IntPtr set, ref A2BSPDeviceInterfaceData data, IntPtr detail, uint detailSize, out uint requiredSize, IntPtr deviceInfo);
    [DllImport("setupapi.dll", SetLastError=true)] static extern bool SetupDiDestroyDeviceInfoList(IntPtr set);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern IntPtr CreateFile(string path, uint access, uint share, IntPtr security, uint creation, uint flags, IntPtr template);
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool DeviceIoControl(IntPtr file, uint code, IntPtr input, uint inputSize, IntPtr output, uint outputSize, out uint bytes, IntPtr overlapped);
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool CloseHandle(IntPtr handle);

    static List<string> FindTargets(out int enumError) {
        var result = new List<string>(); enumError = 0;
        Guid category = KsAudioCategory;
        IntPtr set = SetupDiGetClassDevs(ref category, IntPtr.Zero, IntPtr.Zero, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (set == new IntPtr(-1)) { enumError = Marshal.GetLastWin32Error(); return result; }
        try {
            for (uint i = 0; ; i++) {
                var data = new A2BSPDeviceInterfaceData { cbSize = Marshal.SizeOf(typeof(A2BSPDeviceInterfaceData)) };
                if (!SetupDiEnumDeviceInterfaces(set, IntPtr.Zero, ref category, i, ref data)) {
                    int error = Marshal.GetLastWin32Error(); if (error != 259) enumError = error; break;
                }
                uint required;
                SetupDiGetDeviceInterfaceDetail(set, ref data, IntPtr.Zero, 0, out required, IntPtr.Zero);
                if (required < (uint)(IntPtr.Size == 8 ? 8 : 6)) continue;
                IntPtr detail = Marshal.AllocHGlobal((int)required);
                try {
                    Marshal.WriteInt32(detail, IntPtr.Size == 8 ? 8 : 6);
                    if (!SetupDiGetDeviceInterfaceDetail(set, ref data, detail, required, out required, IntPtr.Zero)) continue;
                    string path = Marshal.PtrToStringUni(IntPtr.Add(detail, 4));
                    if (!String.IsNullOrEmpty(path) && path.IndexOf("TopologyOa2dp", StringComparison.OrdinalIgnoreCase) >= 0)
                        result.Add(path);
                } finally { Marshal.FreeHGlobal(detail); }
            }
        } finally { SetupDiDestroyDeviceInfoList(set); }
        return result;
    }

    public static string Run(string action) {
        int enumError; List<string> paths = FindTargets(out enumError);
        if (enumError != 0) return "ENUM_ERROR=" + enumError + " MATCHES=" + paths.Count;
        if (paths.Count != 1) return "TOPOLOGY_MATCHES=" + paths.Count;
        if (action == "Status") return "TOPOLOGY_MATCHES=1 PATH_ENUMERATION=OK";
        IntPtr file = CreateFile(paths[0], GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, IntPtr.Zero, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, IntPtr.Zero);
        if (file == new IntPtr(-1)) return "TOPOLOGY_MATCHES=1 OPEN_ERROR=" + Marshal.GetLastWin32Error();
        try {
            uint id = action == "Disconnect" ? 1u : 0u;
            uint flags = action == "BasicSupport" ? 0x200u : 0x1u;
            var property = new A2BKSPROPERTY_DIRECT { Set = BtAudioSet, Id = id, Flags = flags };
            IntPtr input = Marshal.AllocHGlobal(Marshal.SizeOf(typeof(A2BKSPROPERTY_DIRECT)));
            IntPtr output = IntPtr.Zero; uint outputSize = action == "BasicSupport" ? 64u : 0u; uint bytes;
            if (outputSize != 0) output = Marshal.AllocHGlobal((int)outputSize);
            try {
                Marshal.StructureToPtr(property, input, false);
                bool ok = DeviceIoControl(file, IOCTL_KS_PROPERTY, input, (uint)Marshal.SizeOf(typeof(A2BKSPROPERTY_DIRECT)), output, outputSize, out bytes, IntPtr.Zero);
                int error = ok ? 0 : Marshal.GetLastWin32Error();
                return "TOPOLOGY_MATCHES=1 ACTION=" + action + " IOCTL_OK=" + (ok ? "1" : "0") + " WIN32=" + error + " BYTES=" + bytes;
            } finally { if (output != IntPtr.Zero) Marshal.FreeHGlobal(output); Marshal.FreeHGlobal(input); }
        } finally { CloseHandle(file); }
    }
}
'@

Add-Type -TypeDefinition $source -Language CSharp

if ($Action -ne 'Status') {
    $operation = if ($Action -eq 'BasicSupport') {
        'Send a no-payload BtAudio BASIC_SUPPORT query (increments diagnostics counters only)'
    } else {
        "Send exactly one BtAudio $Action GET directly to the OpenA2DP topology filter"
    }
    if (-not $PSCmdlet.ShouldProcess('OpenA2DP topology filter', $operation)) { return }
}

[A2BDirectFilterProperty]::Run($Action)
