// WDK source-only: no DriverEntry, AddDevice or installation target.
#include <ntddk.h>
#include <portcls.h>
#include <ks.h>
#include <ksmedia.h>
#include "hfp_capture_registration.h"
#include "rollback.h"
namespace hfp {
enum : ULONG { PhysicalMic=0, TopologyOut=1, WaveBridgeIn=0, WaveHostCapture=1 };
static KSDATARANGE bridge={sizeof(KSDATARANGE),0,0,0,
    STATICGUIDOF(KSDATAFORMAT_TYPE_AUDIO),STATICGUIDOF(KSDATAFORMAT_SUBTYPE_ANALOG),
    STATICGUIDOF(KSDATAFORMAT_SPECIFIER_NONE)};
static KSDATARANGE_AUDIO pcm={{sizeof(KSDATARANGE_AUDIO),0,0,0,
    STATICGUIDOF(KSDATAFORMAT_TYPE_AUDIO),STATICGUIDOF(KSDATAFORMAT_SUBTYPE_PCM),
    STATICGUIDOF(KSDATAFORMAT_SPECIFIER_WAVEFORMATEX)},1,16,16,8000,8000};
static PKSDATARANGE bridge_ranges[]={&bridge};
static PKSDATARANGE host_ranges[]={&pcm.DataRange};
static PCPIN_DESCRIPTOR topo_pins[]={
    {0,0,0,nullptr,{0,nullptr,0,nullptr,1,bridge_ranges,
        KSPIN_DATAFLOW_IN,KSPIN_COMMUNICATION_NONE,&KSNODETYPE_MICROPHONE,nullptr,0}},
    {0,0,0,nullptr,{0,nullptr,0,nullptr,1,bridge_ranges,
        KSPIN_DATAFLOW_OUT,KSPIN_COMMUNICATION_NONE,&KSCATEGORY_AUDIO,nullptr,0}}
};
static PCPIN_DESCRIPTOR wave_pins[]={
    {0,0,0,nullptr,{0,nullptr,0,nullptr,1,bridge_ranges,
        KSPIN_DATAFLOW_IN,KSPIN_COMMUNICATION_NONE,&KSCATEGORY_AUDIO,nullptr,0}},
    {1,1,0,nullptr,{0,nullptr,0,nullptr,1,host_ranges,
        KSPIN_DATAFLOW_OUT,KSPIN_COMMUNICATION_SINK,&KSCATEGORY_AUDIO,&KSAUDFNAME_RECORDING_CONTROL,0}}
};
static PCNODE_DESCRIPTOR wave_nodes[]={{0,nullptr,&KSNODETYPE_ADC,nullptr}};
static PCCONNECTION_DESCRIPTOR topology_links[]={{PCFILTER_NODE,PhysicalMic,PCFILTER_NODE,TopologyOut}};
static PCCONNECTION_DESCRIPTOR wave_links[]={{PCFILTER_NODE,WaveBridgeIn,0,1},{0,0,PCFILTER_NODE,WaveHostCapture}};
static GUID categories[]={STATICGUIDOF(KSCATEGORY_AUDIO),STATICGUIDOF(KSCATEGORY_CAPTURE)};
PCFILTER_DESCRIPTOR TopologyDescription={
    0,nullptr,sizeof(PCPIN_DESCRIPTOR),RTL_NUMBER_OF(topo_pins),topo_pins,
    sizeof(PCNODE_DESCRIPTOR),0,nullptr,RTL_NUMBER_OF(topology_links),topology_links,0,nullptr
};
PCFILTER_DESCRIPTOR CaptureDescription={
    0,nullptr,sizeof(PCPIN_DESCRIPTOR),RTL_NUMBER_OF(wave_pins),wave_pins,
    sizeof(PCNODE_DESCRIPTOR),RTL_NUMBER_OF(wave_nodes),wave_nodes,
    RTL_NUMBER_OF(wave_links),wave_links,RTL_NUMBER_OF(categories),categories
};
static void ReleaseResolved(CaptureRegistration* s) {
    if(!s->WaveRegistered && s->Wave) {
        s->UndoWave->Release(); s->Wave->Release();
        s->UndoWave=nullptr; s->Wave=nullptr;
    }
    if(!s->TopologyRegistered && s->Topology) {
        s->UndoTopology->Release(); s->Topology->Release();
        s->UndoTopology=nullptr; s->Topology=nullptr;
    }
}
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS RetryCaptureRollback(PDEVICE_OBJECT fdo, CaptureRegistration* s) {
    if(!fdo || !s || s->Fdo!=fdo || s->Connected) return STATUS_INVALID_PARAMETER;
    const NTSTATUS rollback=UndoPair(s->TopologyRegistered,s->WaveRegistered,
        static_cast<NTSTATUS>(STATUS_SUCCESS),[&](bool wave)->NTSTATUS {
            return wave?s->UndoWave->UnregisterSubdevice(fdo,s->Wave):
                s->UndoTopology->UnregisterSubdevice(fdo,s->Topology);
        },[](NTSTATUS status){return NT_SUCCESS(status);});
    ReleaseResolved(s);return rollback;
}
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS RegisterCapturePair(PDEVICE_OBJECT fdo, PPORT topology, PPORT wave,
                             CaptureRegistration* s, NTSTATUS* firstRollback) {
    if(!fdo || !topology || !wave || topology==wave || !s || !firstRollback ||
       s->Fdo || s->Connected || s->Wave || s->Topology) return STATUS_INVALID_PARAMETER;
    *firstRollback=STATUS_SUCCESS;
    IUnregisterSubdevice* ut=nullptr;
    IUnregisterSubdevice* uw=nullptr;
    NTSTATUS rc=topology->QueryInterface(IID_IUnregisterSubdevice,reinterpret_cast<PVOID*>(&ut));
    if(!NT_SUCCESS(rc)) return rc;
    rc=wave->QueryInterface(IID_IUnregisterSubdevice,reinterpret_cast<PVOID*>(&uw));
    if(!NT_SUCCESS(rc)) {ut->Release();return rc;}
    topology->AddRef(); wave->AddRef();
    s->Fdo=fdo; s->Topology=topology; s->Wave=wave; s->UndoTopology=ut; s->UndoWave=uw;
    rc=PcRegisterSubdevice(fdo,L"HfpCaptureTopology",topology);
    if(NT_SUCCESS(rc)) {
        s->TopologyRegistered=true;
        rc=PcRegisterSubdevice(fdo,L"HfpCaptureWave",wave);
        if(NT_SUCCESS(rc)) {
            s->WaveRegistered=true;
            rc=PcRegisterPhysicalConnection(fdo,topology,TopologyOut,wave,WaveBridgeIn);
        }
    }
    if(NT_SUCCESS(rc)) {s->Connected=true;return rc;}
    *firstRollback=RetryCaptureRollback(fdo,s);
    return rc;
}
}
