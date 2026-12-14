/*++

Copyright (c) Microsoft Corporation All Rights Reserved

Module Name:

    mintopo.cpp

Abstract:

    Implementation of topology miniport.

--*/
/*
 * Derived from the SYSVAD sample (Windows-driver-samples/audio/sysvad,
 * commit 2dc3fd3a, MS-PL — see LICENSE.MS-PL in this folder): mintopo.cpp
 * and basetopo.cpp. Modified for OpenA2DP: a fixed two-pin topology
 * (wave bridge in, headphones out) with no nodes; volume and mute are left
 * to the audio engine's software endpoint volume.
 */
#include "driver.h"
static NTSTATUS PropertyHandler_Topology(_In_ PPCPROPERTY_REQUEST Request);
static NTSTATUS EventHandler_Topology(_In_ PPCEVENT_REQUEST Request);
#include "toptable.h"

class CMiniportTopology : public IMiniportTopology, public CUnknown
{
public:
    DECLARE_STD_UNKNOWN();
    CMiniportTopology(_In_opt_ PUNKNOWN Outer, _In_ OA2DP_AUDIO_DEVICE *Device)
        : CUnknown(Outer), device_(Device), connected_(InterlockedCompareExchange(&Device->ProfileConnected, 0, 0)), portEvents_(NULL) {}
    ~CMiniportTopology() { SAFE_RELEASE(portEvents_); }

    IMP_IMiniportTopology;

    VOID SetConnected(_In_ BOOLEAN Connected)
    {
        LONG value = Connected ? 1 : 0;
        InterlockedExchange(&device_->ProfileConnected, value);
        if (InterlockedExchange(&connected_, value) != value && portEvents_)
            portEvents_->GenerateEventList((GUID *)&KSEVENTSETID_PinCapsChange,
                KSEVENT_PINCAPS_JACKINFOCHANGE, TRUE, OA2DP_TOPO_PIN_OUT, FALSE, MAXULONG);
    }

    VOID AddEvent(_In_ PKSEVENT_ENTRY Entry)
    {
        if (portEvents_)
            portEvents_->AddEventToEventList(Entry);
    }

    BOOLEAN IsConnected()
    {
        return InterlockedCompareExchange(&connected_, 0, 0) != 0;
    }

private:
    OA2DP_AUDIO_DEVICE *device_;
    volatile LONG connected_;
    PPORTEVENTS portEvents_;
};

#pragma code_seg("PAGE")
NTSTATUS CreateMiniportTopology(_Out_ PUNKNOWN *Out, _In_ OA2DP_AUDIO_DEVICE *Device)
{
    PAGED_CODE();

    CMiniportTopology *obj = new (POOL_FLAG_NON_PAGED, OA2DP_AUDIO_TAG) CMiniportTopology(NULL, Device);
    if (obj == NULL)
    {
        *Out = NULL;
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    obj->AddRef();
    *Out = PUNKNOWN(PMINIPORTTOPOLOGY(obj));
    return STATUS_SUCCESS;
}

#pragma code_seg("PAGE")
STDMETHODIMP_(NTSTATUS)
CMiniportTopology::NonDelegatingQueryInterface
(
    _In_ REFIID Interface,
    _COM_Outptr_ PVOID *Object
)
{
    PAGED_CODE();
    ASSERT(Object);

    if (IsEqualGUIDAligned(Interface, IID_IUnknown))
    {
        *Object = PVOID(PUNKNOWN(PMINIPORTTOPOLOGY(this)));
    }
    else if (IsEqualGUIDAligned(Interface, IID_IMiniport))
    {
        *Object = PVOID(PMINIPORT(this));
    }
    else if (IsEqualGUIDAligned(Interface, IID_IMiniportTopology))
    {
        *Object = PVOID(PMINIPORTTOPOLOGY(this));
    }
    else
    {
        *Object = NULL;
    }

    if (*Object)
    {
        PUNKNOWN(*Object)->AddRef();
        return STATUS_SUCCESS;
    }
    return STATUS_INVALID_PARAMETER;
}

#pragma code_seg("PAGE")
STDMETHODIMP_(NTSTATUS)
CMiniportTopology::Init
(
    _In_ PUNKNOWN       UnknownAdapter,
    _In_ PRESOURCELIST  ResourceList,
    _In_ PPORTTOPOLOGY  Port
)
{
    UNREFERENCED_PARAMETER(UnknownAdapter);
    UNREFERENCED_PARAMETER(ResourceList);
    PAGED_CODE();
    if (Port && NT_SUCCESS(Port->QueryInterface(IID_IPortEvents, (PVOID *)&portEvents_)))
        return STATUS_SUCCESS;
    portEvents_ = NULL;
    return STATUS_SUCCESS;
}

static NTSTATUS PropertyHandler_Topology(_In_ PPCPROPERTY_REQUEST Request)
{
    PAGED_CODE();
    if (!Request || !Request->PropertyItem ||
        !IsEqualGUIDAligned(*Request->PropertyItem->Set, KSPROPSETID_Jack) ||
        Request->InstanceSize < sizeof(ULONG) || !Request->Instance)
        return STATUS_INVALID_PARAMETER;
    ULONG pinId;
    RtlCopyMemory(&pinId, Request->Instance, sizeof(pinId));
    CMiniportTopology *mini = (CMiniportTopology *)Request->MajorTarget;
    if (pinId != OA2DP_TOPO_PIN_OUT || !mini)
        return STATUS_INVALID_PARAMETER;

    if (Request->Verb & KSPROPERTY_TYPE_BASICSUPPORT) {
        if (!Request->Value || Request->ValueSize < sizeof(ULONG)) {
            ULONG supplied = Request->ValueSize;
            Request->ValueSize = sizeof(ULONG);
            return supplied ? STATUS_BUFFER_TOO_SMALL : STATUS_BUFFER_OVERFLOW;
        }
        *(PULONG)Request->Value = KSPROPERTY_TYPE_GET | KSPROPERTY_TYPE_BASICSUPPORT;
        Request->ValueSize = sizeof(ULONG);
        return STATUS_SUCCESS;
    }
    if (!(Request->Verb & KSPROPERTY_TYPE_GET))
        return STATUS_INVALID_DEVICE_REQUEST;

    ULONG payload = Request->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION ?
        sizeof(KSJACK_DESCRIPTION) : Request->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION2 ?
        sizeof(KSJACK_DESCRIPTION2) : 0;
    if (!payload)
        return STATUS_INVALID_DEVICE_REQUEST;
    ULONG required = sizeof(KSMULTIPLE_ITEM) + payload;
    if (!Request->Value || Request->ValueSize < required) {
        ULONG supplied = Request->ValueSize;
        Request->ValueSize = required;
        return supplied ? STATUS_BUFFER_TOO_SMALL : STATUS_BUFFER_OVERFLOW;
    }

    KSMULTIPLE_ITEM *multiple = (KSMULTIPLE_ITEM *)Request->Value;
    multiple->Size = required;
    multiple->Count = 1;
    if (Request->PropertyItem->Id == KSPROPERTY_JACK_DESCRIPTION) {
        KSJACK_DESCRIPTION *jack = (KSJACK_DESCRIPTION *)(multiple + 1);
        RtlZeroMemory(jack, sizeof(*jack));
        jack->ChannelMapping = KSAUDIO_SPEAKER_STEREO;
        jack->ConnectionType = eConnTypeOtherDigital;
        jack->GeoLocation = eGeoLocNotApplicable;
        jack->GenLocation = eGenLocOther;
        jack->PortConnection = ePortConnUnknown;
        jack->IsConnected = mini->IsConnected();
    } else {
        KSJACK_DESCRIPTION2 *jack = (KSJACK_DESCRIPTION2 *)(multiple + 1);
        RtlZeroMemory(jack, sizeof(*jack));
        jack->JackCapabilities = JACKDESC2_PRESENCE_DETECT_CAPABILITY;
    }
    Request->ValueSize = required;
    return STATUS_SUCCESS;
}

static NTSTATUS EventHandler_Topology(_In_ PPCEVENT_REQUEST Request)
{
    // PortCls can query support or announce removal without a new event entry.
    // Only ADD registers an entry; PortCls owns removal from its event list.
    if (!Request || !Request->MajorTarget)
        return STATUS_INVALID_PARAMETER;
    switch (Request->Verb) {
    case PCEVENT_VERB_SUPPORT:
    case PCEVENT_VERB_REMOVE:
        return STATUS_SUCCESS;
    case PCEVENT_VERB_ADD:
        if (!Request->EventEntry)
            return STATUS_INVALID_PARAMETER;
        ((CMiniportTopology *)Request->MajorTarget)->AddEvent(Request->EventEntry);
        return STATUS_SUCCESS;
    default:
        return STATUS_INVALID_DEVICE_REQUEST;
    }
}

extern "C" VOID Oa2dpTopoSetConnected(_In_opt_ PVOID Miniport, _In_ BOOLEAN Connected)
{
    if (Miniport)
        ((CMiniportTopology *)Miniport)->SetConnected(Connected);
}

#pragma code_seg("PAGE")
STDMETHODIMP_(NTSTATUS)
CMiniportTopology::GetDescription
(
    _Out_ PPCFILTER_DESCRIPTOR *OutFilterDescriptor
)
{
    PAGED_CODE();
    ASSERT(OutFilterDescriptor);
    *OutFilterDescriptor = &Oa2dpTopoMiniportFilterDescriptor;
    return STATUS_SUCCESS;
}

#pragma code_seg("PAGE")
STDMETHODIMP_(NTSTATUS)
CMiniportTopology::DataRangeIntersection
(
    _In_        ULONG           PinId,
    _In_        PKSDATARANGE    ClientDataRange,
    _In_        PKSDATARANGE    MyDataRange,
    _In_        ULONG           OutputBufferLength,
    _Out_writes_bytes_to_opt_(OutputBufferLength, *ResultantFormatLength)
                PVOID           ResultantFormat,
    _Out_       PULONG          ResultantFormatLength
)
{
    UNREFERENCED_PARAMETER(PinId);
    UNREFERENCED_PARAMETER(ClientDataRange);
    UNREFERENCED_PARAMETER(MyDataRange);
    UNREFERENCED_PARAMETER(OutputBufferLength);
    UNREFERENCED_PARAMETER(ResultantFormat);
    UNREFERENCED_PARAMETER(ResultantFormatLength);
    PAGED_CODE();
    // Bridge pins only: let the class handler do it.
    return STATUS_NOT_IMPLEMENTED;
}
#pragma code_seg()
