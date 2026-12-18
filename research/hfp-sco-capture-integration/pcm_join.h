/* SPDX-License-Identifier: MIT */
#pragma once
#include "../hfp-capture-prototype/driver/hfp_capture_km.h"
#include "../hfp-sco-prototype/hfp_sco.h"

namespace hfp_join {
constexpr unsigned RenderFrames = 640;
enum class Phase { Down, Live, Draining };

// Resident and pinned until both actual transport and host wave rundown.
// Gate -> capture Lock is the only lock order; no callbacks or waits at either.
struct Pcm {
    KSPIN_LOCK Gate;
    hfp::CapturePipe Mic;
    uint64_t Generation;
    Phase State;
    unsigned Read, Write, Ready;
    int16_t Render[RenderFrames];
};
void Init(Pcm *);
bool Start(Pcm *, uint64_t gen, hfp_sco_state provenTransportState);
void Stop(Pcm *, uint64_t gen);
bool ConfirmDrained(Pcm *, uint64_t gen, bool requestsAndNativeCallbacksQuiesced,
                    bool waveCallbacksQuiesced);
hfp_sco_pump_ops TransportOps(Pcm *);
size_t QueueRender(Pcm *, uint64_t gen, const int16_t *, size_t samples);
bool CaptureToDma(Pcm *, uint64_t gen, int16_t *dma, ULONG dmaFrames, uint64_t endFrame,
                  hfp::CaptureCommit *);
}
