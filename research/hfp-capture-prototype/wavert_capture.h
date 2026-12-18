#ifndef OA_HFP_WAVERT_CAPTURE_H
#define OA_HFP_WAVERT_CAPTURE_H
#include "pcm_bridge.h"
typedef struct { size_t from_sco, silence, discarded; } hfp_capture_result;
/* Caller holds capture lock, uses resident aligned DMA, and reports discontinuity
 * on silence/discard. Inactive returns 0 without presenting an active stream. */
static inline int hfp_capture_write(hfp_pcm_ring *r, uint64_t epoch,
    int16_t *dma, size_t dma_bytes, uint64_t byte_position, size_t byte_delta,
    hfp_capture_result *out)
{
    if (!out) return 0;
    out->from_sco=out->silence=out->discarded=0;
    if (!r || !r->active || r->epoch!=epoch || !dma || !dma_bytes ||
        ((dma_bytes | byte_delta | byte_position) & 1u)) return 0;
    size_t offset=(size_t)(byte_position%dma_bytes)/2;
    const size_t cap=dma_bytes/2;
    size_t count=byte_delta/2;
    if (count>cap) {
        const size_t skip=count-cap;
        offset=(offset+skip%cap)%cap;
        out->discarded=skip;
        const size_t drop=skip<r->count?skip:r->count;
        r->read=(r->read+drop)%r->cap; r->count-=drop;
        count=cap;
    }
    while (count) {
        const size_t n=count<cap-offset?count:cap-offset;
        const size_t received=hfp_pcm_pop(r,epoch,dma+offset,n);
        for(size_t i=received;i<n;++i) dma[offset+i]=0;
        out->from_sco+=received; out->silence+=n-received;
        count-=n; offset=0;
    }
    return 1;
}
#endif
