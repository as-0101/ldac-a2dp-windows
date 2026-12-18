#pragma once
#include <ntddk.h>
namespace hfp {
constexpr ULONG PcmSamplesPerSecond = 8000;
constexpr ULONG CaptureRingFrames = 640; // 80 ms, separate allocation per endpoint
struct CapturePipe {
    KSPIN_LOCK Lock;
    UINT64 Epoch, Produced;
    ULONG Read, Write, Ready;
    BOOLEAN Running;
    SHORT Ring[CaptureRingFrames];
};
struct CaptureCommit {
    ULONG FreshFrames, StarvedFrames;
    UINT64 DroppedFrames; // old timeline frames, not new signal
    UINT64 EndFrame;
};
// All objects (including DMA and result) resident during calls <= DISPATCH_LEVEL.
// Allocate pipe from NonPagedPoolNx. Transport and timer hold lifetime references
// until cancel/drain; no reverse acquisition of Stream Position → Pipe lock.
void InitCapture(CapturePipe* pipe);
bool StartCapture(CapturePipe* pipe, UINT64 epoch);
void StopCapture(CapturePipe* pipe, UINT64 epoch);
ULONG WriteMic(CapturePipe* pipe, UINT64 epoch, const SHORT* source, ULONG frames);
// On failure, no DMA write, caller must not advance published capture position.
bool AdvanceCapture(CapturePipe* pipe, UINT64 epoch, SHORT* dma, ULONG dmaFrames,
                    UINT64 targetFrame, CaptureCommit* result);
}
