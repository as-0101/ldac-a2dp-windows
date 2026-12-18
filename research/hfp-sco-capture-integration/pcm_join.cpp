/* SPDX-License-Identifier: MIT */
#include "pcm_join.h"

namespace hfp_join {
void Init(Pcm *p)
{
    RtlZeroMemory(p, sizeof(*p));
    p->State = Phase::Down;
    KeInitializeSpinLock(&p->Gate);
    hfp::InitCapture(&p->Mic);
}

bool Start(Pcm *p, uint64_t gen, hfp_sco_state transport)
{
    if (!p || !gen || transport != HFP_SCO_RUNNING) return false;
    KIRQL old;
    KeAcquireSpinLock(&p->Gate, &old);
    bool ok = p->State == Phase::Down && gen > p->Generation && hfp::StartCapture(&p->Mic, gen);
    if (ok) {
        p->Generation = gen;
        p->State = Phase::Live;
        p->Read = p->Write = p->Ready = 0;
    }
    KeReleaseSpinLock(&p->Gate, old);
    return ok;
}

void Stop(Pcm *p, uint64_t gen)
{
    if (!p) return;
    KIRQL old;
    KeAcquireSpinLock(&p->Gate, &old);
    if (p->State == Phase::Live && p->Generation == gen) {
        p->State = Phase::Draining;
        p->Ready = 0;
        hfp::StopCapture(&p->Mic, gen);
    }
    KeReleaseSpinLock(&p->Gate, old);
}

bool ConfirmDrained(Pcm *p, uint64_t gen, bool transport, bool wave)
{
    if (!p || !transport || !wave) return false;
    KIRQL old;
    KeAcquireSpinLock(&p->Gate, &old);
    const bool ok = p->State == Phase::Draining && p->Generation == gen;
    if (ok) p->State = Phase::Down;
    KeReleaseSpinLock(&p->Gate, old);
    return ok;
}

size_t QueueRender(Pcm *p, uint64_t gen, const int16_t *src, size_t samples)
{
    if (!p || !src || samples > RenderFrames) return 0;
    KIRQL old;
    KeAcquireSpinLock(&p->Gate, &old);
    size_t accepted = 0;
    if (p->State == Phase::Live && p->Generation == gen) {
        const size_t room = RenderFrames - p->Ready;
        accepted = samples < room ? samples : room;
        for (size_t i = 0; i < accepted; ++i) {
            p->Render[p->Write] = src[i];
            p->Write = (p->Write + 1u) % RenderFrames;
        }
        p->Ready += static_cast<unsigned>(accepted);
    }
    KeReleaseSpinLock(&p->Gate, old);
    return accepted;
}

static size_t Playback(void *ctx, uint64_t gen, int16_t *dst, size_t samples)
{
    if (!ctx || !dst || samples > HFP_SCO_FRAME_SAMPLES_MAX) return 0;
    auto *p = static_cast<Pcm *>(ctx);
    KIRQL old;
    KeAcquireSpinLock(&p->Gate, &old);
    size_t got = 0;
    if (p->State == Phase::Live && p->Generation == gen) {
        got = samples < p->Ready ? samples : p->Ready;
        for (size_t i = 0; i < got; ++i) {
            dst[i] = p->Render[p->Read];
            p->Read = (p->Read + 1u) % RenderFrames;
        }
        p->Ready -= static_cast<unsigned>(got);
    }
    KeReleaseSpinLock(&p->Gate, old);
    return got;
}

static size_t Capture(void *ctx, uint64_t gen, const int16_t *src, size_t samples)
{
    if (!ctx || !src || samples > HFP_SCO_FRAME_SAMPLES_MAX) return 0;
    auto *p = static_cast<Pcm *>(ctx);
    KIRQL old;
    KeAcquireSpinLock(&p->Gate, &old);
    const size_t n = p->State == Phase::Live && p->Generation == gen
        ? hfp::WriteMic(&p->Mic, gen, src, static_cast<ULONG>(samples)) : 0;
    KeReleaseSpinLock(&p->Gate, old);
    return n;
}

hfp_sco_pump_ops TransportOps(Pcm *p) { return {p, Playback, Capture}; }
bool CaptureToDma(Pcm *p, uint64_t gen, int16_t *dst, ULONG frames, uint64_t end,
                  hfp::CaptureCommit *written)
{
    if (!p) return false;
    KIRQL old;
    KeAcquireSpinLock(&p->Gate, &old);
    const bool ok = p->State == Phase::Live && p->Generation == gen &&
        hfp::AdvanceCapture(&p->Mic, gen, dst, frames, end, written);
    KeReleaseSpinLock(&p->Gate, old);
    return ok;
}
}
