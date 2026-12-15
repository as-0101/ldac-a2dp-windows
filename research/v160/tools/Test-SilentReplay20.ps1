# Run only inside the isolated single-render VM. Opening a shared stream
# may resume AVDTP, even though the probe supplies only silent frames.
$ErrorActionPreference='Stop'
if($env:COMPUTERNAME -ne 'WIN2022-CODEX'){throw 'guest only'}
Set-Location C:\A2DP-Research\AB-child-161214
# Use Core Audio's own all-state enumeration, including unplugged outputs.
# Read the property store instead of assuming the registry mirrors it.
@'
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public class RenderIdentity {
 // Only the leading vtable slots through GetState and GetValue are used.
 // OpenPropertyStore receives STGM_READ and the process owns all RCWs.
 [ComImport,Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]class Enumerator {}
 [ComImport,Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface EnumApi {void EnumAudioEndpoints(int flow,uint states,out Collection c);}
 [ComImport,Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Collection {void GetCount(out uint n); void Item(uint i,out Device d);}
 [ComImport,Guid("D666063F-1587-4E43-81F1-B948E807363F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Device {void Activate(ref Guid iid,uint ctx,IntPtr param,[MarshalAs(UnmanagedType.IUnknown)]out object obj);void OpenPropertyStore(uint mode,out Store store);void GetId([MarshalAs(UnmanagedType.LPWStr)]out string id);void GetState(out uint state);}
 [ComImport,Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Store {void GetCount();void GetAt();void GetValue(ref Key key,out Variant value);}
 // PROPVARIANT contains a pointer at offset eight for VT_CLSID.
 // Always clear the native allocation after copying its GUID.
 [StructLayout(LayoutKind.Sequential)]struct Key{public Guid format;public uint pid;}
 [StructLayout(LayoutKind.Explicit,Size=24)]struct Variant{[FieldOffset(0)] public ushort vt;[FieldOffset(8)] public IntPtr ptr;}
 [DllImport("ole32.dll")]static extern int PropVariantClear(ref Variant value);
 // Query the peak meter without altering volume or creating a stream.
 // Sample only active outputs. An unplugged device cannot supply a meter.
 [ComImport,Guid("C02216F6-8C67-4B5B-9D00-D008E73E0064"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface Meter{void GetPeakValue(out float peak);}
 // Read the Windows audio engine's selected format before any playback.
 // Preserve the actual HRESULT rather than coercing failure into silence.
 [ComImport,Guid("1CB9AD4C-DBFA-4c32-B178-C2F568A703B2"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface Client{
 [PreserveSig]int Init(int mode,uint flags,long duration,long period,IntPtr fmt,IntPtr guid);void Buffer(out uint frames);void Latency();void Padding(out uint frames);void Supported();[PreserveSig]int GetMixFormat(out IntPtr fmt);
 [PreserveSig]int Period(out long normal,out long min);void Start();void Stop();void Reset();void Event();void Service(ref Guid iid,[MarshalAs(UnmanagedType.IUnknown)]out object obj);}
 // Render only AUDCLNT_BUFFERFLAGS_SILENT frames for a short interval.
 // No waveform, volume changes or persistent session settings are involved.
 [ComImport,Guid("F294ACFC-3146-4483-A7BF-ADDCA7C260E2"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface Render{
 void GetBuffer(uint frames,out IntPtr data);void ReleaseBuffer(uint frames,uint flags);}
 public static void Inspect(){
 Collection c;((EnumApi)new Enumerator()).EnumAudioEndpoints(0,15,out c);
 uint n;c.GetCount(out n);Console.WriteLine("outputs="+n);if(n!=1)throw new Exception("Expected one render endpoint");
 // Match each endpoint independently so an old disconnected entry
 // cannot be mistaken for the present OPPO Bluetooth profile.
 for(uint i=0;i<n;i++){Device d;c.Item(i,out d);string id;d.GetId(out id);uint state;d.GetState(out state);
 // Record negotiation separately from initialization so an unsupported mix
 // format cannot be reported as a failed transition to RUN.
 if(state==1){try{Guid iid=typeof(Client).GUID;object o;d.Activate(ref iid,23,IntPtr.Zero,out o);Console.WriteLine("activated");
 IntPtr f;int hr=((Client)o).GetMixFormat(out f);Console.WriteLine("mix hr="+hr.ToString("X8"));
 // Use the engine mix format with the default shared period. Log the
 // actual frame stride and timing before asking the engine for a buffer.
 if(hr==0){Console.WriteLine("rate="+Marshal.ReadInt32(f,4)+" bits="+Marshal.ReadInt16(f,14));Client client=(Client)o;long normal,min;int ph=client.Period(out normal,out min);Console.WriteLine("period={0:X8} normal={1} min={2} align={3} bytes={4}",ph,normal,min,Marshal.ReadInt16(f,12),Marshal.ReadInt32(f,8));int result=client.Init(0,0,0,0,f,IntPtr.Zero);Marshal.FreeCoTaskMem(f);
 Console.WriteLine("init="+result.ToString("X8"));
 // Feed a bounded shared stream and verify its buffer is actually consumed.
 // Stop on any failure and release COM handles when the probe exits.
 if(result==0){uint frames;client.Buffer(out frames);Guid r=typeof(Render).GUID;object obj;client.Service(ref r,out obj);Render renderer=(Render)obj;
 // Prime with silence, then count only frames accepted after Start.
 // A successful initialization alone does not establish buffer consumption.
 IntPtr buf;renderer.GetBuffer(frames,out buf);renderer.ReleaseBuffer(frames,2);client.Start();uint written=0;
 try{for(int tick=0;tick<80;tick++){System.Threading.Thread.Sleep(20);uint pad;client.Padding(out pad);if(pad<frames){renderer.GetBuffer(frames-pad,out buf);renderer.ReleaseBuffer(frames-pad,2);written+=frames-pad;}}}finally{client.Stop();}Console.WriteLine("replenished="+written);}}
 }catch(Exception ex){Console.WriteLine("failure="+ex.HResult.ToString("X8"));}}
 Store s;d.OpenPropertyStore(0,out s);Key k=new Key{format=new Guid("8c7ed206-3f8a-4827-b3ab-ae9e1faefc6c"),pid=2};Variant v;s.GetValue(ref k,out v);
 try{Console.WriteLine("id={0} state={1} type={2} cid={3}",id,state,v.vt,v.vt==72?Marshal.PtrToStructure(v.ptr,typeof(Guid)):null);}finally{PropVariantClear(ref v);}
 }}}
"@
[RenderIdentity]::Inspect()
'@ | Set-Content -Encoding UTF8 SilentReview20.ps1
# Isolate the query in a bounded child process.
# Keep output on the guest for comparison after a reboot.
$p=Start-Process powershell.exe -WindowStyle Hidden -ArgumentList "-NoProfile -File .\SilentReview20.ps1" -PassThru -RedirectStandardOutput silentReview20.txt -RedirectStandardError silentReview20.err
if(!$p.WaitForExit(6000)){$p.Kill();throw 'timeout'}
Get-Content silentReview20.txt,silentReview20.err
if(($null -ne $p.ExitCode -and $p.ExitCode -ne 0) -or !(Get-Item silentReview20.txt).Length -or (Get-Item silentReview20.err).Length){throw 'probe failed'}