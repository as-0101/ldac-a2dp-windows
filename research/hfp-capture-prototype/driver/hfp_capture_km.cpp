#include "hfp_capture_km.h"
#pragma code_seg()
namespace hfp {
void InitCapture(CapturePipe* p) {
    RtlZeroMemory(p,sizeof(*p)); KeInitializeSpinLock(&p->Lock);
}
bool StartCapture(CapturePipe* p, UINT64 epoch) {
    KIRQL irql; KeAcquireSpinLock(&p->Lock,&irql);
    bool ok=!p->Running && epoch>p->Epoch;
    if(ok) {p->Epoch=epoch;p->Produced=0;p->Read=p->Write=p->Ready=0;p->Running=TRUE;}
    KeReleaseSpinLock(&p->Lock,irql);return ok;
}
void StopCapture(CapturePipe* p, UINT64 epoch) {
    KIRQL irql; KeAcquireSpinLock(&p->Lock,&irql);
    if(p->Epoch==epoch) {p->Running=FALSE;p->Ready=0;}
    KeReleaseSpinLock(&p->Lock,irql);
}
ULONG WriteMic(CapturePipe* p, UINT64 epoch, const SHORT* src, ULONG count) {
    if(!src) return 0;
    KIRQL irql; KeAcquireSpinLock(&p->Lock,&irql);
    ULONG n=0;
    if(p->Running && p->Epoch==epoch) {
        const ULONG free=CaptureRingFrames-p->Ready;
        n=count<free?count:free;
        for(ULONG i=0;i<n;++i) {
            p->Ring[p->Write++]=src[i];
            if(p->Write==CaptureRingFrames) p->Write=0;
        }
        p->Ready+=n;
    }
    KeReleaseSpinLock(&p->Lock,irql);return n;
}
bool AdvanceCapture(CapturePipe* p, UINT64 epoch, SHORT* dma, ULONG cap,
                    UINT64 target, CaptureCommit* out) {
    // Cap at two ring periods; large scheduling stalls do not extend the loop.
    if(!dma || !out || !cap || cap>2*CaptureRingFrames) return false;
    KIRQL irql; KeAcquireSpinLock(&p->Lock,&irql);
    if(!p->Running || p->Epoch!=epoch || target<p->Produced) {
        KeReleaseSpinLock(&p->Lock,irql);return false;
    }
    UINT64 pos=p->Produced, delta=target-pos;
    const UINT64 skip=delta>cap?delta-cap:0;
    const ULONG drop=skip<p->Ready?static_cast<ULONG>(skip):p->Ready;
    p->Read=(p->Read+drop)%CaptureRingFrames;p->Ready-=drop;pos+=skip;
    const ULONG frames=static_cast<ULONG>(target-pos);
    const ULONG live=frames<p->Ready?frames:p->Ready;
    ULONG idx=static_cast<ULONG>(pos%cap);
    for(ULONG i=0;i<frames;++i) {
        if(i<live) {
            dma[idx]=p->Ring[p->Read++];
            if(p->Read==CaptureRingFrames) p->Read=0;
        } else dma[idx]=0;
        if(++idx==cap) idx=0;
    }
    p->Ready-=live;p->Produced=target;
    KeMemoryBarrier();
    out->FreshFrames=live;out->StarvedFrames=frames-live;out->DroppedFrames=skip;out->EndFrame=target;
    KeReleaseSpinLock(&p->Lock,irql);return true;
}
}
