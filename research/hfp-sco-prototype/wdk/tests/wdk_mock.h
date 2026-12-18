/* SPDX-License-Identifier: MIT */
/* Host behavioral test seam. Not a WDK header, binary ABI or target proof. */
#pragma once
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include <cstring>
using ULONG = uint32_t;
using USHORT = uint16_t;
using ULONG_PTR = uintptr_t;
using LONG = int32_t;
using NTSTATUS = LONG;
using BTH_ADDR = uint64_t;
using PVOID = void *;
using WDFCONTEXT = void *;
using KIRQL = int;
using BOOLEAN = bool;
constexpr KIRQL PASSIVE_LEVEL = 0, DISPATCH_LEVEL = 2;
constexpr NTSTATUS STATUS_SUCCESS = 0, STATUS_PENDING = 0x103, STATUS_CANCELLED = -1,
    STATUS_INVALID_PARAMETER = -2, STATUS_INSUFFICIENT_RESOURCES = -3,
    STATUS_DEVICE_PROTOCOL_ERROR = -4, STATUS_INVALID_DEVICE_STATE = -5,
    STATUS_DEVICE_BUSY = -6, STATUS_NOT_SUPPORTED = -7, STATUS_DEVICE_NOT_CONNECTED = -8;
constexpr bool FALSE = false;
constexpr ULONG IO_NO_INCREMENT = 0, POOL_FLAG_NON_PAGED = 0;
constexpr auto NotificationEvent = 0;
#define NT_SUCCESS(s) ((s) >= 0)
#define NT_ASSERT(s) assert(s)
#define UNREFERENCED_PARAMETER(a) (void)(a)
#define _IRQL_requires_(a)
inline thread_local KIRQL HfpMockIrql;
struct KSPIN_LOCK { bool held; };
struct KEVENT { bool set; };
inline KIRQL KeGetCurrentIrql() { return HfpMockIrql; }
inline void KeInitializeSpinLock(KSPIN_LOCK *l) { l->held = false; }
inline void KeAcquireSpinLock(KSPIN_LOCK *l, KIRQL *old) {
    assert(!l->held); *old = HfpMockIrql; HfpMockIrql = DISPATCH_LEVEL; l->held = true;
}
inline void KeReleaseSpinLock(KSPIN_LOCK *l, KIRQL old) {
    assert(l->held); l->held = false; HfpMockIrql = old;
}
inline void KeInitializeEvent(KEVENT *e, int, bool value) { e->set = value; }
inline void KeSetEvent(KEVENT *e, ULONG, bool) { e->set = true; }
inline void KeClearEvent(KEVENT *e) { e->set = false; }
struct MockDevice { int refs = 1; };
using PDEVICE_OBJECT = MockDevice *;
inline void ObReferenceObject(PDEVICE_OBJECT d) { ++d->refs; }
inline void ObDereferenceObject(PDEVICE_OBJECT d) { assert(d->refs > 1); --d->refs; }
inline void *ExAllocatePool2(ULONG, size_t bytes, ULONG) { return std::calloc(1,bytes); }
inline void ExFreePoolWithTag(void *p, ULONG) { std::free(p); }

enum BRB_TYPE { BRB_SCO_OPEN_CHANNEL, BRB_SCO_CLOSE_CHANNEL, BRB_SCO_TRANSFER, BRB_SCO_GET_SYSTEM_INFO };
enum SCO_INDICATION_CODE { ScoIndicationAddReference, ScoIndicationReleaseReference,
                           ScoIndicationRemoteConnect, ScoIndicationRemoteDisconnect };
using SCO_CHANNEL_HANDLE = void *;
enum SCO_RETRANSMISSION_EFFORT { MockRetryDefault };
struct SCO_INDICATION_PARAMETERS { SCO_CHANNEL_HANDLE ConnectionHandle; BTH_ADDR BtAddress; };
using PSCO_INDICATION_PARAMETERS = SCO_INDICATION_PARAMETERS *;
using PFNSCO_INDICATION_CALLBACK = void (*)(PVOID,SCO_INDICATION_CODE,PSCO_INDICATION_PARAMETERS);
constexpr ULONG SCO_FEATURE_SCO_LINKS = 1, SCO_FEATURE_ESCO_LINKS = 2, SCO_DATA_FORMAT_CVSD = 2,
    SCO_CALLBACK_DISCONNECT = 1, SCO_CF_LINK_AUTHENTICATED = 1, SCO_CF_LINK_ENCRYPTED = 2,
    SCO_TRANSFER_DIRECTION_IN = 1, SCO_TRANSFER_DIRECTION_OUT = 2;
constexpr USHORT SCO_VS_AIR_CODING_FORMAT_CVSD = 0, SCO_VS_IN_CODING_LINEAR = 0,
    SCO_VS_IN_DATA_FORMAT_2C = 0x40, SCO_VS_IN_SAMPLE_SIZE_16BIT = 0x20;
struct BRB_HEADER { ULONG Type; NTSTATUS Status; ULONG BtStatus; };
struct _BRB_SCO_OPEN_CHANNEL {
    BRB_HEADER Hdr;
    BTH_ADDR BtAddress;
    ULONG TransmitBandwidth, ReceiveBandwidth;
    USHORT MaxLatency, PacketType, ContentFormat;
    SCO_RETRANSMISSION_EFFORT RetransmissionEffort;
    ULONG ChannelFlags, CallbackFlags;
    PFNSCO_INDICATION_CALLBACK Callback;
    PVOID CallbackContext, ReferenceObject;
    SCO_CHANNEL_HANDLE ChannelHandle;
};
struct _BRB_SCO_CLOSE_CHANNEL { BRB_HEADER Hdr; BTH_ADDR BtAddress; SCO_CHANNEL_HANDLE ChannelHandle; };
struct _BRB_SCO_TRANSFER {
    BRB_HEADER Hdr; BTH_ADDR BtAddress; SCO_CHANNEL_HANDLE ChannelHandle;
    ULONG TransferFlags, BufferSize; PVOID Buffer, BufferMDL; uint64_t DataTag;
};
struct _BRB_SCO_GET_SYSTEM_INFO {
    BRB_HEADER Hdr; ULONG Features, MaxChannels, TransferUnit;
    USHORT PacketTypes, DataFormats; ULONG Reserved;
};
union BRB {
    BRB_HEADER BrbHeader;
    _BRB_SCO_OPEN_CHANNEL BrbScoOpenChannel;
    _BRB_SCO_CLOSE_CHANNEL BrbScoCloseChannel;
    _BRB_SCO_TRANSFER BrbScoTransfer;
    _BRB_SCO_GET_SYSTEM_INFO BrbScoGetSystemInfo;
};
using PBRB = BRB *;
struct MOCK_INTERFACE { PVOID Context; void (*InterfaceReference)(PVOID); void (*InterfaceDereference)(PVOID); };
struct BTH_PROFILE_DRIVER_INTERFACE {
    MOCK_INTERFACE Interface;
    PBRB (*BthAllocateBrb)(BRB_TYPE, ULONG);
    void (*BthFreeBrb)(PBRB);
    void (*BthInitializeBrb)(PBRB, BRB_TYPE);
};

struct MockRequest;
struct MockTarget {
    int refs = 1;
    unsigned query_count = 0, fail_send = 0, fail_format = 0, cancel_count = 0;
    bool cancel_inline = true, open_inline = false;
    std::vector<MockRequest *> pending;
    PFNSCO_INDICATION_CALLBACK indication{};
    void *cookie{};
    BTH_ADDR peer{};
    SCO_CHANNEL_HANDLE channel = reinterpret_cast<SCO_CHANNEL_HANDLE>(uintptr_t{0x500});
    NTSTATUS query_status = STATUS_SUCCESS;
};
using WDFREQUEST = MockRequest *;
using WDFIOTARGET = MockTarget *;
struct WDF_REQUEST_COMPLETION_PARAMS { struct { NTSTATUS Status; ULONG_PTR Information; } IoStatus; };
using PWDF_REQUEST_COMPLETION_PARAMS = WDF_REQUEST_COMPLETION_PARAMS *;
using PFN_COMPLETION = void (*)(WDFREQUEST,WDFIOTARGET,PWDF_REQUEST_COMPLETION_PARAMS,WDFCONTEXT);
struct FakeMemory { PVOID data; size_t bytes; };
using WDFMEMORY = FakeMemory *;
struct WDF_OBJECT_ATTRIBUTES { WDFREQUEST ParentObject; };
struct MockRequest {
    MockTarget *target;
    int refs = 1;
    bool deleted = false;
    NTSTATUS status = STATUS_SUCCESS;
    WDFMEMORY memory{};
    PBRB brb{};
    PFN_COMPLETION complete{};
    WDFCONTEXT cookie{};
    explicit MockRequest(MockTarget *dest) : target(dest) {}
};
inline unsigned MockLiveBrb, MockLiveRequest, MockLiveMemory;
inline void MockInitBrb(PBRB p,BRB_TYPE type) { *p = {}; p->BrbHeader.Type = type; }
inline PBRB MockAllocateBrb(BRB_TYPE type,ULONG) {
    assert(KeGetCurrentIrql()==PASSIVE_LEVEL); ++MockLiveBrb;
    auto *p = new BRB; MockInitBrb(p,type); return p;
}
inline void MockFreeBrb(PBRB p) { assert(MockLiveBrb); --MockLiveBrb; delete p; }
inline void MockProfileRef(PVOID v) { ++*static_cast<int *>(v); }
inline void MockProfileUnref(PVOID v) { --*static_cast<int *>(v); }
inline void WDF_OBJECT_ATTRIBUTES_INIT(WDF_OBJECT_ATTRIBUTES *a) { a->ParentObject=nullptr; }
constexpr auto WDF_NO_OBJECT_ATTRIBUTES=nullptr;
constexpr auto WDF_NO_SEND_OPTIONS=nullptr;
constexpr ULONG IOCTL_INTERNAL_BTH_SUBMIT_BRB = 1, WDF_REQUEST_SEND_OPTION_TIMEOUT = 1;
inline void WdfObjectReference(WDFIOTARGET r) { ++r->refs; }
inline void WdfObjectReference(WDFREQUEST r) { assert(!r->deleted); ++r->refs; }
inline void WdfObjectDereference(WDFIOTARGET r) { assert(r->refs>1); --r->refs; }
inline void WdfObjectDereference(WDFREQUEST r) {
    assert(r->refs>0);
    if (--r->refs==0) {
        assert(r->deleted && MockLiveRequest);
        if (r->memory) { delete r->memory; --MockLiveMemory; }
        delete r; --MockLiveRequest;
    }
}
inline void WdfObjectDelete(WDFREQUEST r) { assert(!r->deleted); r->deleted=true; WdfObjectDereference(r); }
inline NTSTATUS WdfRequestCreate(std::nullptr_t, WDFIOTARGET t,WDFREQUEST *out) {
    assert(KeGetCurrentIrql()==PASSIVE_LEVEL); *out=new MockRequest(t); ++MockLiveRequest;
    return STATUS_SUCCESS;
}
inline NTSTATUS WdfMemoryCreatePreallocated(const WDF_OBJECT_ATTRIBUTES *a,PVOID p,size_t n,WDFMEMORY *out) {
    assert(a->ParentObject && !a->ParentObject->memory);
    *out=new FakeMemory{p,n}; a->ParentObject->memory=*out; ++MockLiveMemory;
    return STATUS_SUCCESS;
}
inline NTSTATUS WdfIoTargetFormatRequestForInternalIoctlOthers(WDFIOTARGET t,WDFREQUEST q,
    ULONG code,WDFMEMORY m,std::nullptr_t,std::nullptr_t,std::nullptr_t,std::nullptr_t,std::nullptr_t) {
    assert(code==IOCTL_INTERNAL_BTH_SUBMIT_BRB && q->target==t);
    if (t->fail_format) { --t->fail_format; return STATUS_INVALID_PARAMETER; }
    q->brb=static_cast<PBRB>(m->data); return STATUS_SUCCESS;
}
inline void WdfRequestSetCompletionRoutine(WDFREQUEST r,PFN_COMPLETION cb,WDFCONTEXT cookie) {
    r->complete=cb; r->cookie=cookie;
}
inline void MockIndicate(MockTarget &t,SCO_INDICATION_CODE code,BTH_ADDR peer) {
    assert(t.indication);
    SCO_INDICATION_PARAMETERS p{t.channel,peer};
    const auto old=HfpMockIrql; HfpMockIrql=DISPATCH_LEVEL;
    t.indication(t.cookie,code,&p);
    HfpMockIrql=old;
}
inline void MockComplete(WDFREQUEST r,NTSTATUS status,ULONG_PTR info=0,int completed_size=-1,
                         NTSTATUS brb_status=STATUS_SUCCESS,ULONG bt_status=0) {
    auto *t=r->target;
    auto it=std::find(t->pending.begin(),t->pending.end(),r);
    assert(it!=t->pending.end());
    t->pending.erase(it);
    if (r->brb->BrbHeader.Type==BRB_SCO_OPEN_CHANNEL && status==STATUS_SUCCESS)
        r->brb->BrbScoOpenChannel.ChannelHandle=t->channel;
    if (r->brb->BrbHeader.Type==BRB_SCO_TRANSFER && completed_size>=0)
        r->brb->BrbScoTransfer.BufferSize=static_cast<ULONG>(completed_size);
    r->brb->BrbHeader.Status=brb_status;
    r->brb->BrbHeader.BtStatus=bt_status;
    WDF_REQUEST_COMPLETION_PARAMS params{{status,info}};
    const auto old=HfpMockIrql; HfpMockIrql=DISPATCH_LEVEL;
    r->complete(r,t,&params,r->cookie); // callback may delete r
    HfpMockIrql=old;
}
inline bool WdfRequestSend(WDFREQUEST r,WDFIOTARGET t,std::nullptr_t) {
    assert(KeGetCurrentIrql()==PASSIVE_LEVEL && r->brb && r->complete);
    if (t->fail_send) { --t->fail_send; r->status=STATUS_INVALID_DEVICE_STATE; return false; }
    t->pending.push_back(r);
    if (r->brb->BrbHeader.Type==BRB_SCO_OPEN_CHANNEL) {
        t->indication=r->brb->BrbScoOpenChannel.Callback;
        t->cookie=r->brb->BrbScoOpenChannel.CallbackContext;
        t->peer=r->brb->BrbScoOpenChannel.BtAddress;
        if (t->open_inline) MockComplete(r,STATUS_SUCCESS);
    }
    return true;
}
inline NTSTATUS WdfRequestGetStatus(WDFREQUEST r) { return r->status; }
inline bool WdfRequestCancelSentRequest(WDFREQUEST r) {
    assert(KeGetCurrentIrql()==PASSIVE_LEVEL && r->refs>1);
    auto *t=r->target;
    ++t->cancel_count;
    if (t->cancel_inline && !r->deleted) MockComplete(r,STATUS_CANCELLED);
    return true;
}
struct WDF_MEMORY_DESCRIPTOR { PVOID p; ULONG bytes; };
struct WDF_REQUEST_SEND_OPTIONS { int64_t timeout; };
inline void WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(WDF_MEMORY_DESCRIPTOR *d,PVOID p,ULONG size) { *d={p,size}; }
inline void WDF_REQUEST_SEND_OPTIONS_INIT(WDF_REQUEST_SEND_OPTIONS *o,ULONG) { o->timeout=0; }
inline void WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(WDF_REQUEST_SEND_OPTIONS *o,int64_t t) { o->timeout=t; }
inline int64_t WDF_REL_TIMEOUT_IN_MS(int64_t ms) { return -ms*10000; }
inline NTSTATUS WdfIoTargetSendInternalIoctlOthersSynchronously(WDFIOTARGET t,std::nullptr_t,ULONG,
    WDF_MEMORY_DESCRIPTOR *d,std::nullptr_t,std::nullptr_t,WDF_REQUEST_SEND_OPTIONS *options,std::nullptr_t) {
    ++t->query_count;
    assert(options->timeout<0 && d->bytes==sizeof(_BRB_SCO_GET_SYSTEM_INFO));
    auto &p=*static_cast<_BRB_SCO_GET_SYSTEM_INFO *>(d->p);
    assert(p.Hdr.Type==BRB_SCO_GET_SYSTEM_INFO);
    p.Features=SCO_FEATURE_SCO_LINKS;
    p.MaxChannels=1; p.TransferUnit=0xffff; p.PacketTypes=4; p.DataFormats=SCO_DATA_FORMAT_CVSD;
    return t->query_status;
}
