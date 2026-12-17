[CmdletBinding(SupportsShouldProcess = $true, ConfirmImpact = 'High')]
param(
    [ValidateSet('Status', 'BasicSupport', 'Reconnect', 'Disconnect')]
    [string] $Action = 'Status'
)

$ErrorActionPreference = 'Stop'

# This helper is intentionally limited to the OpenA2DP render endpoint. Status
# only reads Core Audio state. BasicSupport sends a no-payload KS capability
# query. Reconnect/Disconnect each send exactly one documented one-shot GET.
# Successful KS status means only that the driver accepted/made the attempt.

$interop = @'
using System;
using System.Runtime.InteropServices;

[StructLayout(LayoutKind.Sequential)]
public struct A2BPropertyKey { public Guid fmtid; public int pid; }

[StructLayout(LayoutKind.Explicit)]
public struct A2BPropVariant { [FieldOffset(0)] public ushort vt; [FieldOffset(8)] public IntPtr pwszVal; }

[StructLayout(LayoutKind.Sequential)]
public struct A2BKSPROPERTY { public Guid Set; public uint Id; public uint Flags; }

public enum A2BDataFlow { Render = 0, Capture = 1, All = 2 }

[ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]
public class A2BMMDeviceEnumerator { }

[ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIMMDeviceEnumerator {
    int EnumAudioEndpoints(A2BDataFlow flow, int mask, out A2BIMMDeviceCollection collection);
    int GetDefaultAudioEndpoint(A2BDataFlow flow, int role, out A2BIMMDevice device);
    [PreserveSig] int GetDevice([MarshalAs(UnmanagedType.LPWStr)] string id, out A2BIMMDevice device);
    int RegisterEndpointNotificationCallback(IntPtr callback);
    int UnregisterEndpointNotificationCallback(IntPtr callback);
}

[ComImport, Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIMMDeviceCollection { int GetCount(out int count); int Item(int index, out A2BIMMDevice device); }

[ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIMMDevice {
    [PreserveSig] int Activate(ref Guid iid, int clsctx, IntPtr activationParams, [MarshalAs(UnmanagedType.IUnknown)] out object result);
    int OpenPropertyStore(int access, out A2BIPropertyStore store);
    int GetId([MarshalAs(UnmanagedType.LPWStr)] out string id);
    int GetState(out int state);
}

[ComImport, Guid("886d8eeb-8cf2-4446-8d02-cdba1dbdcf99"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIPropertyStore {
    int GetCount(out int count); int GetAt(int index, out A2BPropertyKey key);
    int GetValue(ref A2BPropertyKey key, out A2BPropVariant value);
    int SetValue(ref A2BPropertyKey key, ref A2BPropVariant value); int Commit();
}

[ComImport, Guid("2A07407E-6497-4A18-9787-32F79BD0D98F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIDeviceTopology {
    int GetConnectorCount(out uint count); int GetConnector(uint index, out A2BIConnector connector);
    int GetSubunitCount(out uint count); int GetSubunit(uint index, out IntPtr subunit);
    int GetPartById(uint id, out IntPtr part); int GetDeviceId([MarshalAs(UnmanagedType.LPWStr)] out string id);
    int GetSignalPath(IntPtr from, IntPtr to, bool rejectMixed, out IntPtr parts);
}

[ComImport, Guid("9c2c4058-23f5-41de-877a-df3af236a09e"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIConnector {
    int GetType(out int type); int GetDataFlow(out int flow); int ConnectTo(A2BIConnector other); int Disconnect();
    int IsConnected(out bool connected); int GetConnectedTo(out A2BIConnector other);
    int GetConnectorIdConnectedTo([MarshalAs(UnmanagedType.LPWStr)] out string id, out IntPtr context);
    int GetDeviceIdConnectedTo([MarshalAs(UnmanagedType.LPWStr)] out string id);
}

[ComImport, Guid("AE2DE0E4-5BCA-4F2D-AA46-5D13F8FDB3A9"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIPart {
    int GetName([MarshalAs(UnmanagedType.LPWStr)] out string name); int GetLocalId(out uint id);
    int GetGlobalId([MarshalAs(UnmanagedType.LPWStr)] out string id); int GetPartType(out int type);
    int GetSubType(out Guid subtype); int GetControlInterfaceCount(out uint count);
    int GetControlInterface(uint index, out IntPtr control); int EnumPartsIncoming(out IntPtr parts);
    int EnumPartsOutgoing(out IntPtr parts); int GetTopologyObject(out A2BIDeviceTopology topology);
}

[ComImport, Guid("28F54685-06FD-11D2-B27A-00A0C9223196"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface A2BIKsControl {
    [PreserveSig] int KsProperty(ref A2BKSPROPERTY property, uint propertySize, IntPtr data, uint dataSize, out uint bytesReturned);
    [PreserveSig] int KsMethod(IntPtr method, uint methodSize, IntPtr data, uint dataSize, out uint bytesReturned);
    [PreserveSig] int KsEvent(IntPtr evt, uint eventSize, IntPtr data, uint dataSize, out uint bytesReturned);
}

public static class A2BEndpointProbe {
    const int AllDeviceStates = 0x1 | 0x2 | 0x4 | 0x8;
    const int ClsctxAll = 23;
    const int DeviceStateActive = 0x1;
    static readonly Guid TopologyIid = new Guid("2A07407E-6497-4A18-9787-32F79BD0D98F");
    static readonly Guid KsControlIid = new Guid("28F54685-06FD-11D2-B27A-00A0C9223196");
    static readonly Guid BtAudioSet = new Guid("7FA06C40-B8F6-4C7E-8556-E8C33A12E54D");
    static readonly A2BPropertyKey FriendlyNameKey = new A2BPropertyKey { fmtid = new Guid("a45c254e-df1c-4efd-8020-67d146a850e0"), pid = 14 };
    [DllImport("ole32.dll")] static extern int PropVariantClear(ref A2BPropVariant value);

    public static string Run(string action) {
        var enumerator = (A2BIMMDeviceEnumerator)new A2BMMDeviceEnumerator();
        A2BIMMDeviceCollection collection = null;
        try {
            int hr = enumerator.EnumAudioEndpoints(A2BDataFlow.Render, AllDeviceStates, out collection);
            if (hr < 0) return "ENUM_HR=0x" + hr.ToString("X8");
            int count; collection.GetCount(out count);
            A2BIMMDevice selected = null; int selectedState = 0; int matches = 0;
            for (int i = 0; i < count; i++) {
                A2BIMMDevice device; collection.Item(i, out device);
                string name = ReadFriendlyName(device); int state; device.GetState(out state);
                if (String.Equals(name, "OpenA2DP Bluetooth Headphones", StringComparison.OrdinalIgnoreCase)) {
                    matches++;
                    if (selected != null) Marshal.ReleaseComObject(selected);
                    selected = device; selectedState = state;
                } else Marshal.ReleaseComObject(device);
            }
            if (matches != 1) {
                if (selected != null) Marshal.ReleaseComObject(selected);
                return "MATCH_COUNT=" + matches + " RENDER_ENDPOINTS_ENUMERATED=" + count;
            }
            try {
                bool actionable = (selectedState & (DeviceStateActive | 0x8)) != 0;
                if (!actionable)
                    return "MATCH=1 STATE=" + StateName(selectedState) + " ACTIONABLE=0";
                Guid topologyIid = TopologyIid;
                object topoObject; hr = selected.Activate(ref topologyIid, ClsctxAll, IntPtr.Zero, out topoObject);
                if (hr < 0) return "MATCH=1 STATE=" + StateName(selectedState) + " TOPOLOGY_HR=0x" + hr.ToString("X8");
                var topology = (A2BIDeviceTopology)topoObject;
                string targetId = null; bool connectedTarget = false;
                try {
                    uint connectorCount; topology.GetConnectorCount(out connectorCount);
                    for (uint i = 0; i < connectorCount; i++) {
                        A2BIConnector connector; topology.GetConnector(i, out connector);
                        try {
                            bool connected; connector.IsConnected(out connected);
                            if (!connected) continue;
                            A2BIConnector other; connector.GetConnectedTo(out other);
                            try {
                                var part = (A2BIPart)other;
                                A2BIDeviceTopology targetTopology; part.GetTopologyObject(out targetTopology);
                                try { targetTopology.GetDeviceId(out targetId); connectedTarget = true; }
                                finally { Marshal.ReleaseComObject(targetTopology); }
                            } finally { Marshal.ReleaseComObject(other); }
                        } finally { Marshal.ReleaseComObject(connector); }
                    }
                } finally { Marshal.ReleaseComObject(topology); }
                if (!connectedTarget || String.IsNullOrEmpty(targetId))
                    return "MATCH=1 STATE=" + StateName(selectedState) + " CONNECTED_TOPOLOGY=0";
                if (targetId.IndexOf("TopologyOa2dp", StringComparison.OrdinalIgnoreCase) < 0)
                    return "MATCH=1 STATE=" + StateName(selectedState) + " CONNECTED_TOPOLOGY=1 TARGET_IS_OPENA2DP=0";
                A2BIMMDevice target; hr = enumerator.GetDevice(targetId, out target);
                if (hr < 0 || target == null)
                    return "MATCH=1 STATE=" + StateName(selectedState) + " CONNECTED_TOPOLOGY=1 TARGET_IS_OPENA2DP=1 TARGET_OPEN_HR=0x" + hr.ToString("X8");
                try {
                    Guid ksControlIid = KsControlIid;
                    object ksObject; hr = target.Activate(ref ksControlIid, ClsctxAll, IntPtr.Zero, out ksObject);
                    if (hr < 0) return "MATCH=1 STATE=" + StateName(selectedState) + " TARGET_IS_OPENA2DP=1 KS_ACTIVATE_HR=0x" + hr.ToString("X8");
                    var ks = (A2BIKsControl)ksObject;
                    try {
                        if (action == "Status") return "MATCH=1 STATE=" + StateName(selectedState) + " CONNECTED_TOPOLOGY=1 TARGET_IS_OPENA2DP=1 KS_ACTIVATE=OK";
                        uint bytes; int result;
                        uint id = action == "Disconnect" ? 1u : 0u;
                        uint flags = action == "BasicSupport" ? 0x200u : 0x1u;
                        var property = new A2BKSPROPERTY { Set = BtAudioSet, Id = id, Flags = flags };
                        IntPtr output = IntPtr.Zero; uint outputSize = 0;
                        if (action == "BasicSupport") { outputSize = 64; output = Marshal.AllocHGlobal((int)outputSize); }
                        try { result = ks.KsProperty(ref property, (uint)Marshal.SizeOf(typeof(A2BKSPROPERTY)), output, outputSize, out bytes); }
                        finally { if (output != IntPtr.Zero) Marshal.FreeHGlobal(output); }
                        return "MATCH=1 STATE=" + StateName(selectedState) + " TARGET_IS_OPENA2DP=1 ACTION=" + action + " KS_HR=0x" + result.ToString("X8") + " BYTES=" + bytes;
                    } finally { Marshal.ReleaseComObject(ks); }
                } finally { Marshal.ReleaseComObject(target); }
            } finally { Marshal.ReleaseComObject(selected); }
        } finally {
            if (collection != null) Marshal.ReleaseComObject(collection);
            Marshal.ReleaseComObject(enumerator);
        }
    }

    static string ReadFriendlyName(A2BIMMDevice device) {
        A2BIPropertyStore store; int hr = device.OpenPropertyStore(0, out store);
        if (hr < 0 || store == null) return null;
        try {
            A2BPropertyKey friendlyNameKey = FriendlyNameKey;
            A2BPropVariant value; hr = store.GetValue(ref friendlyNameKey, out value);
            if (hr < 0) return null;
            try { return value.vt == 31 && value.pwszVal != IntPtr.Zero ? Marshal.PtrToStringUni(value.pwszVal) : null; }
            finally { PropVariantClear(ref value); }
        } finally { Marshal.ReleaseComObject(store); }
    }
    static string StateName(int state) {
        if ((state & DeviceStateActive) != 0) return "ACTIVE";
        if ((state & 0x8) != 0) return "UNPLUGGED";
        if ((state & 0x4) != 0) return "NOTPRESENT";
        if ((state & 0x2) != 0) return "DISABLED";
        return "UNKNOWN_0x" + state.ToString("X");
    }
}
'@

Add-Type -TypeDefinition $interop -Language CSharp

if ($Action -ne 'Status') {
    $operation = if ($Action -eq 'BasicSupport') {
        'Send a no-payload BtAudio BASIC_SUPPORT query (increments diagnostics counters only)'
    } else {
        "Send exactly one BtAudio $Action GET to the OpenA2DP filter"
    }
    if (-not $PSCmdlet.ShouldProcess('OpenA2DP Bluetooth Headphones', $operation)) { return }
}

[A2BEndpointProbe]::Run($Action)
