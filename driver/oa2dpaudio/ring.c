/* SPDX-License-Identifier: MIT */
/* Kernel-private PCM ring. All producer/consumer operations share Lock.
 * No user-mode mapping, no process attachment, no exposed cursor. */
#include <ntifs.h>
#include "oa2dpaudio.h"
#define RING_FRAMES 32768u

NTSTATUS Oa2dpRingCreate(_Inout_ OA2DP_AUDIO_RING *r, _In_ ULONG rate, _In_ USHORT channels,
                         _In_ USHORT format)
{
    SIZE_T bytes = oa2dp_ring_bytes(RING_FRAMES, OA2DP_MVP_CHANNELS);
    oa2dp_pcm_ring *ring;
    if (rate != OA2DP_MVP_RATE || channels != OA2DP_MVP_CHANNELS ||
        format != OA2DP_RING_FMT_FLOAT32)
        return STATUS_INVALID_PARAMETER;
    RtlZeroMemory(r, sizeof(*r));
    KeInitializeSpinLock(&r->Lock);
    ring = (oa2dp_pcm_ring *)ExAllocatePool2(POOL_FLAG_NON_PAGED, bytes, OA2DP_AUDIO_TAG);
    if (!ring) return STATUS_INSUFFICIENT_RESOURCES;
    if (oa2dp_ring_writer_init(&r->Writer, ring, bytes, RING_FRAMES, rate, channels, format) != OA2DP_OK) {
        ExFreePoolWithTag(ring, OA2DP_AUDIO_TAG);
        return STATUS_INVALID_PARAMETER;
    }
    r->Ring = ring;
    return STATUS_SUCCESS;
}

VOID Oa2dpRingDestroy(_Inout_ OA2DP_AUDIO_RING *r)
{
    KIRQL irql;
    oa2dp_pcm_ring *ring;
    KeAcquireSpinLock(&r->Lock, &irql);
    ring = r->Ring;
    r->Ring = NULL;
    r->Writer.ring = NULL;
    r->Active = FALSE;
    KeReleaseSpinLock(&r->Lock, irql);
    if (ring) ExFreePoolWithTag(ring, OA2DP_AUDIO_TAG);
}

NTSTATUS Oa2dpRingStart(_Inout_ OA2DP_AUDIO_RING *r, _Out_ OA2DP_PCM_INFO *out)
{
    KIRQL irql;
    NTSTATUS status = STATUS_DEVICE_NOT_READY;
    RtlZeroMemory(out, sizeof(*out));
    KeAcquireSpinLock(&r->Lock, &irql);
    if (r->Ring) {
        (void)oa2dp_ring_discard(r->Ring);
        r->Active = TRUE;
        out->Version = OA2DP_IOCTL_VERSION;
        out->SampleRate = OA2DP_MVP_RATE;
        out->FrameBytes = OA2DP_PCM_FRAME_BYTES;
        out->MaxFrames = OA2DP_PCM_MAX_FRAMES;
        status = STATUS_SUCCESS;
    }
    KeReleaseSpinLock(&r->Lock, irql);
    return status;
}

VOID Oa2dpRingStop(_Inout_ OA2DP_AUDIO_RING *r)
{
    KIRQL irql;
    KeAcquireSpinLock(&r->Lock, &irql);
    r->Active = FALSE;
    if (r->Ring) (void)oa2dp_ring_discard(r->Ring);
    KeReleaseSpinLock(&r->Lock, irql);
}

NTSTATUS Oa2dpRingRead(_Inout_ OA2DP_AUDIO_RING *r, _Out_writes_bytes_(bytes) PVOID out,
                      _In_ ULONG bytes, _Out_ ULONG_PTR *copied)
{
    KIRQL irql;
    NTSTATUS status = STATUS_DEVICE_NOT_READY;
    ULONG frames;
    *copied = 0;
    if (!out || !bytes || bytes % OA2DP_PCM_FRAME_BYTES ||
        bytes > OA2DP_PCM_MAX_FRAMES * OA2DP_PCM_FRAME_BYTES)
        return STATUS_INVALID_BUFFER_SIZE;
    frames = bytes / OA2DP_PCM_FRAME_BYTES;
    KeAcquireSpinLock(&r->Lock, &irql);
    if (r->Ring && r->Active) {
        if (oa2dp_ring_readable(r->Ring) >= frames)
            *copied = oa2dp_ring_read(r->Ring, out, frames) * OA2DP_PCM_FRAME_BYTES;
        status = STATUS_SUCCESS;
    }
    KeReleaseSpinLock(&r->Lock, irql);
    return status;
}

NTSTATUS Oa2dpRingReserveStream(_Inout_ OA2DP_AUDIO_RING *r, _In_ ULONG rate,
                                _In_ USHORT channels, _In_ USHORT format)
{
    KIRQL irql;
    NTSTATUS status = STATUS_SUCCESS;
    if (rate != OA2DP_MVP_RATE || channels != OA2DP_MVP_CHANNELS ||
        format != OA2DP_RING_FMT_FLOAT32) return STATUS_NOT_SUPPORTED;
    KeAcquireSpinLock(&r->Lock, &irql);
    if (!r->Ring) status = STATUS_DEVICE_NOT_READY;
    else if (r->StreamReserved) status = STATUS_DEVICE_BUSY;
    else r->StreamReserved = TRUE;
    KeReleaseSpinLock(&r->Lock, irql);
    return status;
}

VOID Oa2dpRingReleaseStream(_Inout_ OA2DP_AUDIO_RING *r)
{
    KIRQL irql;
    KeAcquireSpinLock(&r->Lock, &irql);
    r->StreamReserved = FALSE;
    r->Running = FALSE;
    if (r->Ring) InterlockedAnd((volatile LONG *)&r->Ring->flags, ~(LONG)OA2DP_RING_FLAG_RUNNING);
    KeReleaseSpinLock(&r->Lock, irql);
}

VOID Oa2dpRingSetRunning(_Inout_ OA2DP_AUDIO_RING *r, _In_ BOOLEAN running)
{
    KIRQL irql;

    KeAcquireSpinLock(&r->Lock, &irql);
    r->Running = running;
    if (r->Ring) {
        if (running)
            InterlockedOr((volatile LONG *)&r->Ring->flags, OA2DP_RING_FLAG_RUNNING);
        else
            InterlockedAnd((volatile LONG *)&r->Ring->flags, ~(LONG)OA2DP_RING_FLAG_RUNNING);
    }
    KeReleaseSpinLock(&r->Lock, irql);
}

/* DISPATCH_LEVEL: fixed stereo float geometry. Never trust mapped fields. */
VOID Oa2dpRingPump(_Inout_ OA2DP_AUDIO_RING *r, _In_reads_bytes_(cyclicBytes) const UCHAR *cyclic,
                   _In_ ULONG cyclicBytes, _In_ ULONG pos, _In_ ULONG frames, _In_ USHORT channels,
                   _In_ USHORT bits)
{
    KIRQL irql;
    const ULONG frameBytes = OA2DP_MVP_CHANNELS * 4;
    if (!cyclic || channels != OA2DP_MVP_CHANNELS || bits != 32 ||
        cyclicBytes < frameBytes || cyclicBytes % frameBytes || pos >= cyclicBytes ||
        pos % frameBytes || frames > cyclicBytes / frameBytes)
        return;
    KeAcquireSpinLock(&r->Lock, &irql);
    if (r->Ring && r->Active && r->StreamReserved) {
        ULONG first = (cyclicBytes - pos) / frameBytes;
        if (first > frames) first = frames;
        ULONG written = oa2dp_ring_writer_write(&r->Writer, cyclic + pos, first);
        /* Once full, drop the remaining old PCM instead of skipping into new data. */
        if (written == first && frames > first)
            (void)oa2dp_ring_writer_write(&r->Writer, cyclic, frames - first);
    }
    KeReleaseSpinLock(&r->Lock, irql);
}
