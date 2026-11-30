/* TASK-011: regression for shared ring format transitions.
 * Run against upstream pcm_ring.c, not a Windows kernel test. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "oa2dp/pcm_ring.h"
int main(void) {
    const size_t bytes = oa2dp_ring_bytes(8, 2);
    oa2dp_pcm_ring *r = calloc(1, bytes);
    assert(r);
    const int32_t stereo[] = {101, 102, 201, 202};
    const int32_t mono[] = {301, 401};
    int32_t out[8] = {0};
    assert(oa2dp_ring_init(r, 8, 48000, 2, OA2DP_RING_FMT_S32) == OA2DP_OK);
    assert(oa2dp_ring_write(r, stereo, 2) == 2);
    /* Mirrors upstream ring.c format update, without consuming old frames. */
    r->channels = 1;
    r->flags |= OA2DP_RING_FLAG_FORMAT_CHANGED;
    assert(oa2dp_ring_validate(r, bytes) == OA2DP_OK);
    assert(oa2dp_ring_write(r, mono, 2) == 2);
    assert(oa2dp_ring_read(r, out, 4) == 4);
    printf("uncoordinated transition: [%d,%d,%d,%d]\n", out[0], out[1], out[2], out[3]);
    assert(out[0] == 101 && out[1] == 102 && out[2] == 301 && out[3] == 401);
    /* Offline quiesced reset demonstrates the needed semantics; not a live fix. */
    assert(oa2dp_ring_init(r, 8, 48000, 1, OA2DP_RING_FMT_S32) == OA2DP_OK);
    assert(oa2dp_ring_write(r, mono, 2) == 2);
    assert(oa2dp_ring_read(r, out, 4) == 2);
    assert(out[0] == 301 && out[1] == 401);
    puts("quiesced reset: PASS; coordinated live reset still required");
    free(r);
    return 0;
}
