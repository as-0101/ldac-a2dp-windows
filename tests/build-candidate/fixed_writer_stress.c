/* SPDX-License-Identifier: MIT */
/* Stress exact patched portable writer/reader used by the driver candidate. */
#include "oa2dp/pcm_ring.h"
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define CAPACITY 1024u
#define FRAMES 1000000u
typedef struct { int32_t l, r; } frame;
typedef struct { oa2dp_pcm_ring *r; oa2dp_ring_writer w; } fixture;
static void *producer(void *arg) {
    fixture *f = arg; uint32_t i = 0;
    while (i < FRAMES) {
        frame data[31]; uint32_t n = FRAMES-i < 31 ? FRAMES-i : 31;
        for (uint32_t j=0;j<n;j++){data[j].l=(int32_t)(i+j);data[j].r=~data[j].l;}
        uint32_t written=oa2dp_ring_writer_write(&f->w,data,n);
        i+=written;if (!written)sched_yield();
    }
    return NULL;
}
static void *consumer(void *arg) {
    fixture *f = arg; uint32_t i=0;
    while (i < FRAMES) {
        frame data[47]; uint32_t n=oa2dp_ring_read(f->r,data,47);
        for(uint32_t j=0;j<n;j++){assert(data[j].l==(int32_t)i);assert(data[j].r==~data[j].l);i++;}
        if (!n)sched_yield();
    }
    return NULL;
}
int main(void) {
    const size_t bytes=oa2dp_ring_bytes(CAPACITY,2); fixture f={0}; f.r=calloc(1,bytes);assert(f.r);
    for(unsigned run=0;run<4;run++){
        assert(oa2dp_ring_writer_init(&f.w,f.r,bytes,CAPACITY,OA2DP_MVP_RATE,2,OA2DP_RING_FMT_S32)==OA2DP_OK);
        uint64_t base=run&1 ? UINT64_MAX-512 : 0;
        f.w.write_pos=f.w.accepted_read=f.r->write_pos=f.r->read_pos=base;
        pthread_t a,b; assert(!pthread_create(&a,NULL,producer,&f));assert(!pthread_create(&b,NULL,consumer,&f));
        assert(!pthread_join(a,NULL));assert(!pthread_join(b,NULL));
        assert(f.w.write_pos==base+FRAMES&&f.r->read_pos==base+FRAMES);assert(!oa2dp_ring_readable(f.r));
        printf("rate=%u run=%u exact frames=%u wrap=%s PASS\n",OA2DP_MVP_RATE,run+1,FRAMES,run&1?"yes":"no");
    }
    free(f.r);return 0;
}
