/* SPDX-License-Identifier: MIT */
#pragma once

#ifdef HFP_WDK_HOST_MOCK
#include "tests/wdk_mock.h" // test build only
#else
#include <ntddk.h>
#include <wdf.h>
#include <bthdef.h>
#include <bthioctl.h>
#include <bthddi.h>
#endif
#include "../hfp_sco.h"

struct HFP_WDK;
enum HFP_WDK_LENGTH { HfpWdkLengthUnverified, HfpWdkLengthIoInformation, HfpWdkLengthBrbSize };

struct HFP_WDK_CONFIG {
    WDFIOTARGET Target;
    PDEVICE_OBJECT ReferenceObject;
    BTH_PROFILE_DRIVER_INTERFACE Profile;
    BTH_ADDR Peer;
    // Opt in only with evidence for this exact controller, stack and format.
    bool LocalPcmS16Verified;
    bool RxSubmissionOrderVerified;
    HFP_WDK_LENGTH RxLength, TxLength;
    USHORT PacketType, MaxLatency;
    SCO_RETRANSMISSION_EFFORT RetransmissionEffort;
    hfp_sco_codec Codec;
    hfp_sco_pump_ops Pcm;
    size_t FrameSamples, RxCapacity, TxCapacity;
};

struct HFP_WDK_TRACE {
    NTSTATUS IoStatus, BrbStatus;
    ULONG BluetoothStatus;
    ULONG_PTR Information;
    ULONG BufferSize;
    hfp_sco_token Token;
};

// Call only from the one serialized PASSIVE owner (no callback reentry).
// Profile lifetime is additionally referenced by Create through Destroy.
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS HfpWdkCreate(const HFP_WDK_CONFIG &Config, HFP_WDK **Out);
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS HfpWdkQueryCapabilities(HFP_WDK *, _BRB_SCO_GET_SYSTEM_INFO *Out);
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS HfpWdkStart(HFP_WDK *, uint64_t Generation);
_IRQL_requires_(PASSIVE_LEVEL)
void HfpWdkStop(HFP_WDK *, uint64_t Generation);
_IRQL_requires_(PASSIVE_LEVEL)
void HfpWdkBeginRemoval(HFP_WDK *); // stop & cancel; does not prove lower callback closure
_IRQL_requires_(PASSIVE_LEVEL)
void HfpWdkService(HFP_WDK *); // consume completed requests, then prime RX/TX
_IRQL_requires_(PASSIVE_LEVEL)
KEVENT *HfpWdkReadyEvent(HFP_WDK *); // borrowed until Destroy; no other waiter at Destroy
_IRQL_requires_(PASSIVE_LEVEL)
hfp_sco_state HfpWdkState(const HFP_WDK *);
_IRQL_requires_(PASSIVE_LEVEL)
HFP_WDK_TRACE HfpWdkLastTrace(const HFP_WDK *, hfp_sco_op);

// Call only after irreversible lower target removal and proven callback
// closure; timeout, disconnected status, target stop and Close failure do NOT
// qualify. One backend instance owns one OPEN generation, never recycles its
// native callback context. Return BUSY while requests/callback refs are live.
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS HfpWdkConfirmLowerGone(HFP_WDK *);
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS HfpWdkDestroy(HFP_WDK **);
