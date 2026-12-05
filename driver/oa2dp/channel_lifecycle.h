/* SPDX-License-Identifier: MIT */
/* R2: state transitions only. Caller holds channel spin lock. */
#pragma once

typedef enum _OA2DP_CHANNEL_STATE {
    ChannelClosed = 0,
    ChannelOpening,
    ChannelOpen,
    ChannelClosePending,
    ChannelClosing,
    ChannelDraining
} OA2DP_CHANNEL_STATE;

typedef struct _OA2DP_LIFECYCLE {
    OA2DP_CHANNEL_STATE State;
    unsigned long long Generation;
    unsigned long Pending;
    int CloseRequested;
} OA2DP_LIFECYCLE;

static inline int Oa2dpLifeBegin(OA2DP_LIFECYCLE *l)
{
    if (l->State != ChannelClosed || l->Pending || l->Generation == ~0ULL)
        return 0;
    ++l->Generation;
    l->CloseRequested = 0;
    l->State = ChannelOpening;
    return 1;
}

/* Returns 1 when a successful open must be closed, not published. */
static inline int Oa2dpLifeOpenDone(OA2DP_LIFECYCLE *l, int ok, int stopping)
{
    if (!ok) {
        l->State = ChannelClosed;
        l->CloseRequested = 0;
        return 0;
    }
    l->CloseRequested = l->CloseRequested || stopping;
    l->State = l->CloseRequested ? ChannelClosePending : ChannelOpen;
    return l->CloseRequested;
}

static inline void Oa2dpLifeWantClose(OA2DP_LIFECYCLE *l)
{
    if (l->State == ChannelOpening || l->State == ChannelOpen ||
        l->State == ChannelClosePending) {
        l->CloseRequested = 1;
        if (l->State == ChannelOpen)
            l->State = ChannelClosePending;
    }
}

/* The PASSIVE_LEVEL submit lock serializes claim/submission/close completion. */
static inline int Oa2dpLifeClaimClose(OA2DP_LIFECYCLE *l)
{
    Oa2dpLifeWantClose(l);
    if (l->State != ChannelClosePending)
        return 0;
    l->State = ChannelClosing;
    return 1;
}

static inline void Oa2dpLifeCloseDone(OA2DP_LIFECYCLE *l, int ok)
{
    if (!ok) {
        l->State = ChannelClosePending;
        return;
    }
    l->State = l->Pending ? ChannelDraining : ChannelClosed;
    if (!l->Pending)
        l->CloseRequested = 0;
}

static inline int Oa2dpLifeReserveTransfer(OA2DP_LIFECYCLE *l)
{
    if (l->State != ChannelOpen || l->Pending >= 64)
        return 0;
    ++l->Pending;
    return 1;
}

static inline void Oa2dpLifeRetireTransfer(OA2DP_LIFECYCLE *l)
{
    /* Exactly one completion or send-failure owns each reservation. */
    if (l->Pending)
        --l->Pending;
    if (!l->Pending && l->State == ChannelDraining) {
        l->State = ChannelClosed;
        l->CloseRequested = 0;
    }
}
