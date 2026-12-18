/* SPDX-License-Identifier: MIT */
#include "hfp_wdk.h"
#include <new>

static constexpr ULONG Tag = 0x5046484Fu; // OHFP
static constexpr size_t SlotCount = HFP_SCO_RX_COUNT + 2; // RXx2, TX, control
static_assert(sizeof(uintptr_t) >= sizeof(SCO_CHANNEL_HANDLE), "opaque handle would truncate");

struct HFP_WDK_SLOT {
    HFP_WDK *Owner;
    WDFREQUEST Request;
    PBRB Brb;
    hfp_sco_token Token;
    size_t Capacity;
    bool Busy, Ready;
    hfp_sco_completion Completion;
    HFP_WDK_TRACE Trace;
};
struct HFP_WDK {
    HFP_WDK_CONFIG Config;
    KSPIN_LOCK Lock;
    KEVENT Ready;
    hfp_sco Engine;
    HFP_WDK_SLOT Slots[SlotCount];
    HFP_WDK_TRACE Last[4];
    BTH_ADDR ActivePeer;
    uint64_t Generation;
    uintptr_t ActiveHandle;
    LONG IndicatedRefs;
    bool EverSentOpen, RemoteGone, Removing, BadRef, LowerGone, HasCaps;
    _BRB_SCO_GET_SYSTEM_INFO Caps;
};

static bool Same(hfp_sco_token a, hfp_sco_token b)
{
    return a.generation == b.generation && a.serial == b.serial && a.op == b.op;
}
static bool Good(NTSTATUS io, NTSTATUS brb, ULONG bt)
{
    return io == STATUS_SUCCESS && brb == STATUS_SUCCESS && bt == 0;
}
static bool ValidLengthMode(HFP_WDK_LENGTH n)
{
    return n == HfpWdkLengthIoInformation || n == HfpWdkLengthBrbSize;
}
static size_t TransferBytes(HFP_WDK_LENGTH mode, ULONG_PTR info, ULONG size)
{
    return mode == HfpWdkLengthIoInformation ? static_cast<size_t>(info)
         : mode == HfpWdkLengthBrbSize ? static_cast<size_t>(size) : SIZE_MAX;
}

// Nonpageable, may run at DISPATCH. The single-generation context stays live
// independently of the lifetime of the OPEN request containing CallbackContext.
static void Indication(PVOID cookie, SCO_INDICATION_CODE indication,
                       PSCO_INDICATION_PARAMETERS p)
{
    auto *a = static_cast<HFP_WDK *>(cookie);
    KIRQL irql;
    // Reference the WDM object as directed by these documented SCO indications.
    if (indication == ScoIndicationAddReference) ObReferenceObject(a->Config.ReferenceObject);
    KeAcquireSpinLock(&a->Lock, &irql);
    if (indication == ScoIndicationAddReference) {
        ++a->IndicatedRefs;
    } else if (indication == ScoIndicationReleaseReference) {
        if (a->IndicatedRefs > 0) {
            // Hold the lock through the final native-object dereference: the
            // adapter's independent reference keeps the object alive here.
            ObDereferenceObject(a->Config.ReferenceObject);
            --a->IndicatedRefs;
        } else {
            a->BadRef = true;
        }
        KeSetEvent(&a->Ready, IO_NO_INCREMENT, FALSE);
    } else if (indication == ScoIndicationRemoteDisconnect && p &&
               a->ActivePeer == p->BtAddress &&
               (!a->ActiveHandle || a->ActiveHandle == (uintptr_t)p->ConnectionHandle)) {
        // The PASSIVE owner cancels/drains before its single explicit CLOSE.
        // Leave the provider's CloseNow field unchanged; if it retires first,
        // a failing CLOSE still requires an affirmative terminal removal gate.
        a->RemoteGone = true;
        KeSetEvent(&a->Ready, IO_NO_INCREMENT, FALSE);
    }
    KeReleaseSpinLock(&a->Lock, irql);
}

static void RequestDone(WDFREQUEST request, WDFIOTARGET target,
                        PWDF_REQUEST_COMPLETION_PARAMS params, WDFCONTEXT cookie)
{
    UNREFERENCED_PARAMETER(target);
    auto *slot = static_cast<HFP_WDK_SLOT *>(cookie);
    auto *a = slot->Owner;
    PBRB brb = slot->Brb;
    HFP_WDK_TRACE trace{};
    hfp_sco_completion c{};
    trace.Token = c.token = slot->Token;
    trace.IoStatus = params->IoStatus.Status;
    trace.Information = params->IoStatus.Information;
    trace.BrbStatus = brb->BrbHeader.Status;
    trace.BluetoothStatus = brb->BrbHeader.BtStatus;
    c.result = Good(trace.IoStatus, trace.BrbStatus, trace.BluetoothStatus)
        ? HFP_SCO_OK : (trace.IoStatus == STATUS_CANCELLED ? HFP_SCO_CANCELLED : HFP_SCO_ERROR);
    if (c.token.op == HFP_SCO_OPEN) {
        // Preserve unexpected nonzero failure handles for engine quarantine.
        c.opened_channel = (uintptr_t)brb->BrbScoOpenChannel.ChannelHandle;
    } else if (c.token.op == HFP_SCO_READ || c.token.op == HFP_SCO_WRITE) {
        trace.BufferSize = brb->BrbScoTransfer.BufferSize;
        if (c.result == HFP_SCO_OK) {
            c.bytes = TransferBytes(c.token.op == HFP_SCO_READ ? a->Config.RxLength
                                                             : a->Config.TxLength,
                                    trace.Information, trace.BufferSize);
            if (c.bytes > slot->Capacity) c.result = HFP_SCO_ERROR;
        }
    }
    KIRQL irql;
    KeAcquireSpinLock(&a->Lock, &irql);
    slot->Request = nullptr;  // prevents new cancellers from acquiring a reference
    slot->Brb = nullptr;
    KeReleaseSpinLock(&a->Lock, irql);

    // Hardware no longer uses the BRB or Audio buffer. WDFMEMORY is a non-owning
    // wrapper parented to the request; WDF may defer actual object deletion.
    WdfObjectDelete(request);
    a->Config.Profile.BthFreeBrb(brb);

    KeAcquireSpinLock(&a->Lock, &irql);
    if (c.token.op == HFP_SCO_OPEN && c.opened_channel) a->ActiveHandle = c.opened_channel;
    slot->Trace = trace;
    slot->Completion = c;
    slot->Ready = true;
    KeSetEvent(&a->Ready, IO_NO_INCREMENT, FALSE);
    KeReleaseSpinLock(&a->Lock, irql);
    // Do not touch a or slot after publishing Ready.
}

static int Submit(void *cookie, const hfp_sco_request *r)
{
    auto *a = static_cast<HFP_WDK *>(cookie);
    NT_ASSERT(KeGetCurrentIrql() == PASSIVE_LEVEL);
    if (r->peer != static_cast<uint64_t>(a->Config.Peer) ||
        r->token.generation != a->Generation || a->LowerGone ||
        (a->Removing && r->token.op != HFP_SCO_CLOSE)) return 0;
    BRB_TYPE type;
    size_t bytes;
    switch (r->token.op) {
    case HFP_SCO_OPEN:  type = BRB_SCO_OPEN_CHANNEL;  bytes = sizeof(_BRB_SCO_OPEN_CHANNEL); break;
    case HFP_SCO_CLOSE: type = BRB_SCO_CLOSE_CHANNEL; bytes = sizeof(_BRB_SCO_CLOSE_CHANNEL); break;
    case HFP_SCO_READ:
    case HFP_SCO_WRITE: type = BRB_SCO_TRANSFER; bytes = sizeof(_BRB_SCO_TRANSFER); break;
    default: return 0;
    }
    if (type == BRB_SCO_TRANSFER &&
        (!r->channel || !r->data || !r->bytes || r->bytes > HFP_SCO_PACKET_MAX)) return 0;

    HFP_WDK_SLOT *slot = nullptr;
    KIRQL irql;
    KeAcquireSpinLock(&a->Lock, &irql);
    for (auto &entry : a->Slots) {
        if (!entry.Busy) { slot = &entry; break; }
    }
    if (slot) {
        slot->Busy = true;
        slot->Token = r->token;
        slot->Capacity = r->bytes;
    }
    KeReleaseSpinLock(&a->Lock, irql);
    if (!slot) return 0;

    NTSTATUS status = STATUS_INSUFFICIENT_RESOURCES;
    PBRB brb = a->Config.Profile.BthAllocateBrb(type, Tag);
    WDFREQUEST request = nullptr;
    WDFMEMORY memory = nullptr;
    WDF_OBJECT_ATTRIBUTES attrs;
    bool openSubmitted = false;
    if (!brb) goto fail;
    if (type == BRB_SCO_OPEN_CHANNEL) {
        auto &o = brb->BrbScoOpenChannel;
        o.BtAddress = a->Config.Peer;
        o.TransmitBandwidth = 8000;
        o.ReceiveBandwidth = 8000;
        o.MaxLatency = a->Config.MaxLatency;
        o.PacketType = a->Config.PacketType;
        o.ContentFormat = SCO_VS_AIR_CODING_FORMAT_CVSD | SCO_VS_IN_CODING_LINEAR |
            SCO_VS_IN_DATA_FORMAT_2C | SCO_VS_IN_SAMPLE_SIZE_16BIT;
        o.RetransmissionEffort = a->Config.RetransmissionEffort;
        o.ChannelFlags = SCO_CF_LINK_AUTHENTICATED | SCO_CF_LINK_ENCRYPTED;
        o.CallbackFlags = SCO_CALLBACK_DISCONNECT;
        o.Callback = Indication;
        o.CallbackContext = a;
        o.ReferenceObject = a->Config.ReferenceObject;
        o.ChannelHandle = {};
    } else if (type == BRB_SCO_CLOSE_CHANNEL) {
        brb->BrbScoCloseChannel.BtAddress = a->Config.Peer;
        brb->BrbScoCloseChannel.ChannelHandle = (SCO_CHANNEL_HANDLE)r->channel;
    } else {
        auto &t = brb->BrbScoTransfer;
        t.BtAddress = a->Config.Peer;
        t.ChannelHandle = (SCO_CHANNEL_HANDLE)r->channel;
        t.TransferFlags = r->token.op == HFP_SCO_READ ?
            SCO_TRANSFER_DIRECTION_IN : SCO_TRANSFER_DIRECTION_OUT;
        t.BufferSize = static_cast<ULONG>(r->bytes);
        t.Buffer = r->data;        // allocated in the adapter's nonpaged engine
        t.BufferMDL = nullptr;     // a single backing store, never both fields
        t.DataTag = r->token.op == HFP_SCO_WRITE ? r->token.serial : 0;
    }
    status = WdfRequestCreate(WDF_NO_OBJECT_ATTRIBUTES, a->Config.Target, &request);
    if (!NT_SUCCESS(status)) goto fail;
    WDF_OBJECT_ATTRIBUTES_INIT(&attrs);
    attrs.ParentObject = request;
    status = WdfMemoryCreatePreallocated(&attrs, brb, bytes, &memory);
    if (!NT_SUCCESS(status)) goto fail;
    status = WdfIoTargetFormatRequestForInternalIoctlOthers(
        a->Config.Target, request, IOCTL_INTERNAL_BTH_SUBMIT_BRB,
        memory, nullptr, nullptr, nullptr, nullptr, nullptr);
    if (!NT_SUCCESS(status)) goto fail;
    WdfRequestSetCompletionRoutine(request, RequestDone, slot);

    KeAcquireSpinLock(&a->Lock, &irql);
    slot->Brb = brb;
    slot->Request = request;
    if (type == BRB_SCO_OPEN_CHANNEL) {
        a->EverSentOpen = true;   // Publish before Send: completion may be inline.
        a->ActivePeer = a->Config.Peer;
        openSubmitted = true;
    }
    KeReleaseSpinLock(&a->Lock, irql);
    if (WdfRequestSend(request, a->Config.Target, WDF_NO_SEND_OPTIONS)) return 1;
    // WDF guarantees no completion routine when Send returns false.
    status = WdfRequestGetStatus(request);
fail:
    if (request) WdfObjectDelete(request);
    if (brb) a->Config.Profile.BthFreeBrb(brb);
    KeAcquireSpinLock(&a->Lock, &irql);
    slot->Request = nullptr;
    slot->Brb = nullptr;
    slot->Busy = false;
    if (openSubmitted) a->EverSentOpen = false;
    a->Last[r->token.op] = {status, status, 0, 0, 0, r->token};
    KeReleaseSpinLock(&a->Lock, irql);
    return 0;
}

static void Cancel(void *cookie, hfp_sco_token token)
{
    auto *a = static_cast<HFP_WDK *>(cookie);
    WDFREQUEST request = nullptr;
    KIRQL irql;
    KeAcquireSpinLock(&a->Lock, &irql);
    for (const auto &slot : a->Slots) {
        if (slot.Busy && Same(slot.Token, token) && slot.Request) {
            request = slot.Request;
            WdfObjectReference(request);
            break;
        }
    }
    KeReleaseSpinLock(&a->Lock, irql);
    if (request) {
        (void)WdfRequestCancelSentRequest(request);
        WdfObjectDereference(request);
    }
}

NTSTATUS HfpWdkCreate(const HFP_WDK_CONFIG &cfg, HFP_WDK **out)
{
    if (!out) return STATUS_INVALID_PARAMETER;
    *out = nullptr;
    if (!cfg.Target || !cfg.ReferenceObject || !cfg.Peer ||
        (static_cast<uint64_t>(cfg.Peer) >> 48) || !cfg.Profile.BthAllocateBrb ||
        !cfg.Profile.BthFreeBrb || !cfg.Profile.BthInitializeBrb ||
        !cfg.Profile.Interface.InterfaceReference || !cfg.Profile.Interface.InterfaceDereference)
        return STATUS_INVALID_PARAMETER;
    void *storage = ExAllocatePool2(POOL_FLAG_NON_PAGED, sizeof(HFP_WDK), Tag);
    if (!storage) return STATUS_INSUFFICIENT_RESOURCES;
    // Placement-only construction; no C++ heap, exceptions or global objects.
    auto *a = ::new (storage) HFP_WDK{};
    a->Config = cfg;
    KeInitializeSpinLock(&a->Lock);
    KeInitializeEvent(&a->Ready, NotificationEvent, FALSE);
    for (auto &slot : a->Slots) slot.Owner = a;
    const hfp_sco_config engine = {
        {a, Submit, Cancel}, cfg.Codec, cfg.Pcm,
        cfg.FrameSamples, cfg.RxCapacity, cfg.TxCapacity
    };
    if (!hfp_sco_init(&a->Engine, &engine)) {
        ExFreePoolWithTag(a, Tag);
        return STATUS_INVALID_PARAMETER;
    }
    WdfObjectReference(a->Config.Target);
    ObReferenceObject(a->Config.ReferenceObject);
    a->Config.Profile.Interface.InterfaceReference(a->Config.Profile.Interface.Context);
    *out = a;
    return STATUS_SUCCESS;
}

NTSTATUS HfpWdkQueryCapabilities(HFP_WDK *a, _BRB_SCO_GET_SYSTEM_INFO *out)
{
    if (!a || !out || a->EverSentOpen || a->LowerGone) return STATUS_INVALID_DEVICE_STATE;
    *out = {};
    a->HasCaps = false;
    // Stack BRB is safe only for synchronous call, after its final completion.
    // Reserve full BRB storage as required by BthInitializeBrb(PBRB).
    BRB local{};
    a->Config.Profile.BthInitializeBrb(&local, BRB_SCO_GET_SYSTEM_INFO);
    auto &caps = local.BrbScoGetSystemInfo;
    WDF_MEMORY_DESCRIPTOR desc;
    WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(&desc, &caps, static_cast<ULONG>(sizeof caps));
    WDF_REQUEST_SEND_OPTIONS opts;
    WDF_REQUEST_SEND_OPTIONS_INIT(&opts, WDF_REQUEST_SEND_OPTION_TIMEOUT);
    WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(&opts, WDF_REL_TIMEOUT_IN_MS(1500));
    NTSTATUS status = WdfIoTargetSendInternalIoctlOthersSynchronously(
        a->Config.Target, nullptr, IOCTL_INTERNAL_BTH_SUBMIT_BRB,
        &desc, nullptr, nullptr, &opts, nullptr);
    if (!Good(status, caps.Hdr.Status, caps.Hdr.BtStatus))
        return NT_SUCCESS(status) ? STATUS_DEVICE_PROTOCOL_ERROR : status;
    a->Caps = caps;
    *out = caps;
    a->HasCaps = true;
    return STATUS_SUCCESS;
}

NTSTATUS HfpWdkStart(HFP_WDK *a, uint64_t gen)
{
    if (!a || !gen || a->EverSentOpen || a->Removing || a->LowerGone || !a->HasCaps)
        return STATUS_INVALID_DEVICE_STATE;
    const auto &cfg = a->Config;
    if (!cfg.LocalPcmS16Verified || !cfg.RxSubmissionOrderVerified ||
        !ValidLengthMode(cfg.RxLength) || !ValidLengthMode(cfg.TxLength) ||
        !(a->Caps.Features & (SCO_FEATURE_SCO_LINKS | SCO_FEATURE_ESCO_LINKS)) ||
        a->Caps.MaxChannels == 0 || !(a->Caps.DataFormats & SCO_DATA_FORMAT_CVSD) ||
        !cfg.PacketType || (cfg.PacketType & a->Caps.PacketTypes) != cfg.PacketType ||
        !cfg.MaxLatency || cfg.RxCapacity % sizeof(int16_t) ||
        cfg.TxCapacity < cfg.FrameSamples * sizeof(int16_t))
        return STATUS_NOT_SUPPORTED;
    a->Generation = gen;
    if (hfp_sco_start(&a->Engine, gen, static_cast<uint64_t>(cfg.Peer)))
        return STATUS_SUCCESS; // queued, NOT connected
    return a->Last[HFP_SCO_OPEN].IoStatus < 0 ?
        a->Last[HFP_SCO_OPEN].IoStatus : STATUS_DEVICE_PROTOCOL_ERROR;
}
void HfpWdkStop(HFP_WDK *a, uint64_t gen)
{
    if (a) hfp_sco_stop(&a->Engine, gen);
}
void HfpWdkBeginRemoval(HFP_WDK *a)
{
    if (!a) return;
    a->Removing = true;
    hfp_sco_stop(&a->Engine, a->Generation);
}
void HfpWdkService(HFP_WDK *a)
{
    if (!a) return;
    KIRQL irql;
    KeAcquireSpinLock(&a->Lock, &irql);
    KeClearEvent(&a->Ready); // completion uses same lock before setting event
    KeReleaseSpinLock(&a->Lock, irql);
    for (size_t i = 0; i < SlotCount + 1; ++i) {
        hfp_sco_completion result{};
        bool disconnected = false, complete = false;
        KeAcquireSpinLock(&a->Lock, &irql);
        disconnected = a->RemoteGone;
        a->RemoteGone = false;
        for (auto &slot : a->Slots) {
            if (slot.Ready) {
                result = slot.Completion;
                a->Last[result.token.op] = slot.Trace;
                slot.Ready = slot.Busy = false;
                complete = true;
                break;
            }
        }
        KeReleaseSpinLock(&a->Lock, irql);
        if (disconnected) hfp_sco_stop(&a->Engine, a->Generation);
        if (complete) hfp_sco_complete(&a->Engine, &result);
        else if (!disconnected) break;
    }
    hfp_sco_pump(&a->Engine, a->Generation);
}
KEVENT *HfpWdkReadyEvent(HFP_WDK *a) { return a ? &a->Ready : nullptr; }
hfp_sco_state HfpWdkState(const HFP_WDK *a)
{
    return a ? a->Engine.state : HFP_SCO_QUARANTINED;
}
HFP_WDK_TRACE HfpWdkLastTrace(const HFP_WDK *a, hfp_sco_op op)
{
    return a && op >= HFP_SCO_OPEN && op <= HFP_SCO_CLOSE ? a->Last[op] : HFP_WDK_TRACE{};
}

static bool Quiescent(HFP_WDK *a)
{
    KIRQL irql;
    KeAcquireSpinLock(&a->Lock, &irql);
    bool quiet = !a->IndicatedRefs && !a->BadRef;
    for (const auto &s : a->Slots) if (s.Busy) quiet = false;
    KeReleaseSpinLock(&a->Lock, irql);
    return quiet;
}
NTSTATUS HfpWdkConfirmLowerGone(HFP_WDK *a)
{
    if (!a) return STATUS_INVALID_PARAMETER;
    // The caller positively established terminal removal. Explicitly stop
    // transfers now even if accepted WDF completions are still being delivered.
    a->LowerGone = true;
    HfpWdkBeginRemoval(a);
    if (!Quiescent(a)) return STATUS_DEVICE_BUSY;
    if (a->Engine.state == HFP_SCO_QUARANTINED &&
        !hfp_sco_confirm_provider_gone(&a->Engine, a->Generation))
        return STATUS_DEVICE_BUSY;
    if (!hfp_sco_releasable(&a->Engine)) return STATUS_DEVICE_BUSY;
    return STATUS_SUCCESS;
}
NTSTATUS HfpWdkDestroy(HFP_WDK **ptr)
{
    if (!ptr || !*ptr) return STATUS_INVALID_PARAMETER;
    auto *a = *ptr;
    if ((a->EverSentOpen && !a->LowerGone) || !hfp_sco_releasable(&a->Engine) || !Quiescent(a))
        return STATUS_DEVICE_BUSY;
    *ptr = nullptr;
    a->Config.Profile.Interface.InterfaceDereference(a->Config.Profile.Interface.Context);
    WdfObjectDereference(a->Config.Target);
    ObDereferenceObject(a->Config.ReferenceObject);
    a->~HFP_WDK();
    ExFreePoolWithTag(a, Tag);
    return STATUS_SUCCESS;
}
