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

/* Report the same BASIC_SUPPORT contract used by the WaveRT handlers:
 * callers with a full description buffer receive KSPROPERTY_DESCRIPTION;
 * callers with only an ULONG buffer receive the access flags. */
static NTSTATUS TopologyBasicSupport(_Inout_ PPCPROPERTY_REQUEST Request)
{
    PAGED_CODE();
    const ULONG flags = Request->PropertyItem->Flags;

    if (Request->ValueSize >= sizeof(KSPROPERTY_DESCRIPTION)) {
        if (!Request->Value)
            return STATUS_INVALID_PARAMETER;
        PKSPROPERTY_DESCRIPTION desc = (PKSPROPERTY_DESCRIPTION)Request->Value;
        RtlZeroMemory(desc, sizeof(*desc));
        desc->AccessFlags = flags;
        desc->DescriptionSize = sizeof(KSPROPERTY_DESCRIPTION);
        desc->PropTypeSet.Set = KSPROPTYPESETID_General;
        desc->PropTypeSet.Id = VT_ILLEGAL;
        desc->PropTypeSet.Flags = 0;
        desc->MembersListCount = 0;
        desc->Reserved = 0;
        Request->ValueSize = sizeof(KSPROPERTY_DESCRIPTION);
        return STATUS_SUCCESS;
    }

    if (Request->ValueSize >= sizeof(ULONG)) {
        if (!Request->Value)
            return STATUS_INVALID_PARAMETER;
        *(PULONG)Request->Value = flags;
        Request->ValueSize = sizeof(ULONG);
        return STATUS_SUCCESS;
    }

    const ULONG supplied = Request->ValueSize;
    Request->ValueSize = sizeof(ULONG);
    return supplied ? STATUS_BUFFER_TOO_SMALL : STATUS_BUFFER_OVERFLOW;
}

class CMiniportTopology : public IMiniportTopology, public CUnknown
{
public:
    DECLARE_STD_UNKNOWN();
    CMiniportTopology(_In_opt_ PUNKNOWN Outer, _In_ OA2DP_AUDIO_DEVICE *Device)
        : CUnknown(Outer), device_(Device), portEvents_(NULL) {}
    ~CMiniportTopology() { SAFE_RELEASE(portEvents_); }

    IMP_IMiniportTopology;

    VOID SetConnected(_In_ BOOLEAN Connected)
    {
        LONG value = Connected ? 1 : 0;
        // Commit before notification so the next jack GET observes this edge.
        // All topology instances serving this headset share the device state.
        if (InterlockedExchange(&device_->ProfileConnected, value) != value && portEvents_)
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
        // Read the current per-headset value even on an older filter reference.
        // A constructor-time snapshot can miss a connection during registration.
        return InterlockedCompareExchange(&device_->ProfileConnected, 0, 0) != 0;
    }

    NTSTATUS RequestBtAction(_In_ ULONG action)
    {
        /* Keep the KS callback nonblocking and share the same one-shot slot
         * with WaveRT so Settings' direct and topology routes are equivalent. */
        return Oa2dpQueueBtAction(device_, action, 2);
    }

    OA2DP_AUDIO_DEVICE *Device() { return device_; }

private:
    OA2DP_AUDIO_DEVICE *device_;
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
    if (!Request || !Request->PropertyItem || !Request->PropertyItem->Set)
        return STATUS_INVALID_PARAMETER;
    CMiniportTopology *mini = (CMiniportTopology *)Request->MajorTarget;
    if (!mini)
        return STATUS_INVALID_PARAMETER;

    if (IsEqualGUIDAligned(*Request->PropertyItem->Set, KSPROPSETID_BtAudio)) {
        const ULONG propertyId = Request->PropertyItem->Id;
        const ULONG verb = Request->Verb;
        const ULONG instanceSize = Request->InstanceSize;
        const ULONG valueSize = Request->ValueSize;
        ULONG action = propertyId == KSPROPERTY_ONESHOT_RECONNECT ?
            Oa2dpBtActionReconnect : Request->PropertyItem->Id == KSPROPERTY_ONESHOT_DISCONNECT ?
            Oa2dpBtActionDisconnect : Oa2dpBtActionNone;
        NTSTATUS status;
        if (action == Oa2dpBtActionNone)
            status = STATUS_INVALID_DEVICE_REQUEST;
        else if (verb & KSPROPERTY_TYPE_BASICSUPPORT)
            status = TopologyBasicSupport(Request);
        else if (!(verb & KSPROPERTY_TYPE_GET) || valueSize != 0)
            status = STATUS_INVALID_DEVICE_REQUEST;
        else {
            Request->ValueSize = 0;
            status = mini->RequestBtAction(action);
        }
        Oa2dpRecordBtProperty(mini->Device(), 2, propertyId, verb,
                              instanceSize, valueSize, status);
        return status;
    }

    if (!IsEqualGUIDAligned(*Request->PropertyItem->Set, KSPROPSETID_Jack) ||
        Request->InstanceSize < sizeof(ULONG) || !Request->Instance)
        return STATUS_INVALID_PARAMETER;
    const ULONG pinId = *(const ULONG *)Request->Instance;
    if (pinId != OA2DP_TOPO_PIN_OUT)
        return STATUS_INVALID_PARAMETER;

    if (Request->Verb & KSPROPERTY_TYPE_BASICSUPPORT) {
        return TopologyBasicSupport(Request);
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

#pragma code_seg()
static NTSTATUS EventHandler_Topology(_In_ PPCEVENT_REQUEST Request)
{
    // Support queries do not supply a subscription entry. PortCls owns
    // removal, so only a new subscription needs an entry and target.
    if (!Request)
        return STATUS_INVALID_PARAMETER;
    switch (Request->Verb) {
    case PCEVENT_VERB_SUPPORT:
    case PCEVENT_VERB_REMOVE:
        return STATUS_SUCCESS;
    case PCEVENT_VERB_ADD:
        if (!Request->MajorTarget || !Request->EventEntry)
            return STATUS_INVALID_PARAMETER;
        ((CMiniportTopology *)Request->MajorTarget)->AddEvent(Request->EventEntry);
        return STATUS_SUCCESS;
    default:
        return STATUS_INVALID_DEVICE_REQUEST;
    }
}

#pragma code_seg("PAGE")
extern "C" VOID Oa2dpTopoSetConnected(_In_opt_ PVOID Miniport, _In_ BOOLEAN Connected)
{
    if (Miniport)
        ((CMiniportTopology *)Miniport)->SetConnected(Connected);
}

extern "C" PVOID Oa2dpTopoReference(_In_opt_ PVOID Miniport)
{
    if (Miniport)
        static_cast<PUNKNOWN>(Miniport)->AddRef();
    return Miniport;
}

extern "C" VOID Oa2dpTopoRelease(_In_opt_ PVOID Miniport)
{
    if (Miniport)
        static_cast<PUNKNOWN>(Miniport)->Release();
}

extern "C" NTSTATUS Oa2dpTopoRequestBtAction(_In_opt_ PVOID Miniport, _In_ ULONG Action)
{
    return Miniport ? ((CMiniportTopology *)Miniport)->RequestBtAction(Action) :
        STATUS_DEVICE_NOT_READY;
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
