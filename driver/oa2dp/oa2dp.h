/* SPDX-License-Identifier: MIT */
/*
 * oa2dp.sys — KMDF Bluetooth profile driver. Installed (per device, by
 * oa2dpctl) on the A2DP Audio Sink service node that BTHENUM creates for a
 * paired headset. It only moves L2CAP SDUs between the headset and
 * oa2dpsvc.exe; all AVDTP logic lives in user mode.
 *
 * Built from Microsoft's public Bluetooth profile driver documentation and
 * the MS-PL "bthecho" WDK sample structure.
 */
#pragma once

#include <ntddk.h>
#include <wdf.h>
#include <initguid.h>
#include <ntintsafe.h>
#include <ntstrsafe.h>
#include <bthdef.h>
#include <bthguid.h>
#include <bthioctl.h>
#include <bthddi.h>

#include "../common/oa2dp_ioctl.h"

#define OA2DP_POOL_TAG 'pd2A'
#define OA2DP_AVDTP_PSM 0x0019
#define OA2DP_DEFAULT_SIGNALING_MTU 672
#define OA2DP_DEFAULT_MEDIA_MTU 1005
#define OA2DP_INCOMING_QUEUE_DEPTH 50

typedef struct _OA2DP_DEVICE_CONTEXT OA2DP_DEVICE_CONTEXT;

#include "channel_lifecycle.h"

typedef struct _OA2DP_CHANNEL {
    OA2DP_DEVICE_CONTEXT *Dev;
    OA2DP_CHANNEL_KIND Kind;
    OA2DP_LIFECYCLE Life;
    L2CAP_CHANNEL_HANDLE Handle;
    USHORT OutMtu;
    USHORT InMtu;
} OA2DP_CHANNEL;

struct _OA2DP_DEVICE_CONTEXT {
    WDFDEVICE Device;
    WDFIOTARGET IoTarget;
    BTH_PROFILE_DRIVER_INTERFACE Profile;
    BTH_ADDR LocalAddress;
    BTH_ADDR RemoteAddress;

    WDFSPINLOCK Lock;              /* protects Channels[] state */
    WDFWAITLOCK SubmitLock;        /* PASSIVE: serialize transfer submission and CLOSE */
    BOOLEAN Stopping;
    OA2DP_CHANNEL Channels[Oa2dpChannelCount];

    WDFQUEUE DefaultQueue;
    WDFQUEUE EventQueue;           /* pended WAIT_EVENT requests */

    BOOLEAN PsmRegistered;
    L2CAP_SERVER_HANDLE ServerHandle;

    volatile LONG TxQueuedPackets;
    volatile LONG TxQueuedBytes;
    volatile LONG64 TxSent;
    volatile LONG64 TxFailed;

    /* These objects belong to the transport and survive PDO removal.
     * Never cache a child handle after marking the description missing. */
    WDFWAITLOCK RenderLock;
    WDFWORKITEM RenderWork;
};

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(OA2DP_DEVICE_CONTEXT, Oa2dpGetDevice)

/* Per-request context for BRB-backed transfers. */
typedef struct _OA2DP_REQUEST_CONTEXT {
    struct _BRB *Brb;
    OA2DP_CHANNEL *Channel;
    ULONG Bytes;
    OA2DP_CHANNEL_INFO *OpenOut; /* valid until the original request completes */
} OA2DP_REQUEST_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(OA2DP_REQUEST_CONTEXT, Oa2dpGetRequest)

typedef struct _OA2DP_WORKITEM_CONTEXT {
    OA2DP_CHANNEL *Channel;
    ULONGLONG Generation;
} OA2DP_WORKITEM_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(OA2DP_WORKITEM_CONTEXT, Oa2dpGetWorkItem)

DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD Oa2dpEvtDeviceAdd;
EVT_WDF_DEVICE_PREPARE_HARDWARE Oa2dpEvtPrepareHardware;
EVT_WDF_DEVICE_RELEASE_HARDWARE Oa2dpEvtReleaseHardware;
EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL Oa2dpEvtIoDeviceControl;

/* l2cap.c */
NTSTATUS Oa2dpSubmitBrbSync(_In_ OA2DP_DEVICE_CONTEXT *dev, _In_ struct _BRB *brb, _In_ ULONG size);
NTSTATUS Oa2dpQueryLocalAddress(_In_ OA2DP_DEVICE_CONTEXT *dev);
NTSTATUS Oa2dpQueryRemoteAddress(_In_ OA2DP_DEVICE_CONTEXT *dev);
NTSTATUS Oa2dpRegisterServer(_In_ OA2DP_DEVICE_CONTEXT *dev);
VOID Oa2dpUnregisterServer(_In_ OA2DP_DEVICE_CONTEXT *dev);
VOID Oa2dpOpenChannel(_In_ OA2DP_DEVICE_CONTEXT *dev, _In_ WDFREQUEST request,
                      _In_ const OA2DP_OPEN_CHANNEL_IN *in);
NTSTATUS Oa2dpCloseChannel(_In_ OA2DP_DEVICE_CONTEXT *dev, _In_ OA2DP_CHANNEL_KIND kind);
VOID Oa2dpCloseAllChannels(_In_ OA2DP_DEVICE_CONTEXT *dev);
VOID Oa2dpTransfer(_In_ OA2DP_DEVICE_CONTEXT *dev, _In_ WDFREQUEST request,
                   _In_ OA2DP_CHANNEL_KIND kind, _In_ BOOLEAN send);

/* driver.c */
VOID Oa2dpPostEvent(_In_ OA2DP_DEVICE_CONTEXT *dev, _In_ ULONG type, _In_ OA2DP_CHANNEL *ch);
/* Zero the full description before comparison, including padding.
 * Address is stable across media suspend and reconnect. */
typedef struct {
    WDF_CHILD_IDENTIFICATION_DESCRIPTION_HEADER Header;
    ULONGLONG Address;
} OA2DP_RENDER_ID;
EVT_WDF_CHILD_LIST_CREATE_DEVICE Oa2dpCreateAudioChild;
EVT_WDF_WORKITEM Oa2dpSyncRender;
