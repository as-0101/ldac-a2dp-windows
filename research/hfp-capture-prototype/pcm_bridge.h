#ifndef OA_HFP_PCM_BRIDGE_H
#define OA_HFP_PCM_BRIDGE_H
#include <stddef.h>
#include <stdint.h>
typedef struct { int16_t *data; size_t cap, read, write, count; uint64_t epoch; int active; } hfp_pcm_ring;
/* Serialize all operations externally; aligned native int16_t samples on x64. */
static inline int hfp_pcm_init(hfp_pcm_ring *r, int16_t *data, size_t cap) {
    if (!r || !data || !cap || cap > SIZE_MAX / sizeof(*data)) return 0;
    *r = (hfp_pcm_ring){0}; r->data = data; r->cap = cap; return 1;
}
static inline int hfp_pcm_start(hfp_pcm_ring *r, uint64_t epoch) {
    if (!r || !r->cap || r->active || !epoch || epoch <= r->epoch) return 0;
    r->epoch = epoch; r->active = 1; r->read = r->write = r->count = 0; return 1;
}
static inline void hfp_pcm_stop(hfp_pcm_ring *r) { if (r) { r->active=0; r->count=0; } }
static inline size_t hfp_pcm_push(hfp_pcm_ring *r, uint64_t epoch, const int16_t *src, size_t n) {
    if (!r || !src || !r->active || !epoch || r->epoch != epoch) return 0;
    if (n > r->cap-r->count) n = r->cap-r->count;
    for (size_t i=0; i<n; ++i) { r->data[r->write] = src[i]; if (++r->write == r->cap) r->write=0; }
    r->count += n; return n;
}
static inline size_t hfp_pcm_pop(hfp_pcm_ring *r, uint64_t epoch, int16_t *dst, size_t n) {
    if (!r || !dst || !r->active || !epoch || r->epoch != epoch) return 0;
    if (n > r->count) n = r->count;
    for (size_t i=0; i<n; ++i) { dst[i] = r->data[r->read]; if (++r->read == r->cap) r->read=0; }
    r->count -= n; return n;
}
#endif
