/* SPDX-License-Identifier: MIT */
/* Portable reference for a fixed-format, bounded A2DP PCM queue.
 * Not a Windows driver; C11 atomics must be mapped to WDK primitives.
 * Kernel-private producer geometry; share only PCM and consumer cursor.
 * Reset is permitted only after both participants have stopped. */
#include <stdint.h>
#include <stddef.h>
#include <stdatomic.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#define CAP 1024u
#define N 1000000u
typedef struct { int32_t l,r; } frame;
typedef struct { _Atomic uint64_t read, published; frame pcm[CAP]; } shared;
typedef struct { shared *s; uint64_t write, accepted_read; } producer;
typedef struct { shared *s; uint64_t read; } consumer;
static void init(shared *s, producer *p, consumer *c, uint64_t base) {
    atomic_init(&s->read,base); atomic_init(&s->published,base);
    *p=(producer){s,base,base}; *c=(consumer){s,base};
}
static size_t put(producer *p,const frame *src,size_t n) {
    uint64_t r=atomic_load_explicit(&p->s->read,memory_order_acquire);
    /* Only accept consumer advances within already published data. */
    if(r-p->accepted_read > p->write-p->accepted_read) return 0;
    p->accepted_read=r;
    size_t room=CAP-(size_t)(p->write-r);
    if(n>room)n=room;
    for(size_t i=0;i<n;i++)p->s->pcm[(p->write+i)&(CAP-1)]=src[i];
    p->write+=n;
    atomic_store_explicit(&p->s->published,p->write,memory_order_release);
    return n;
}
static size_t get(consumer *c,frame *dst,size_t n) {
    uint64_t w=atomic_load_explicit(&c->s->published,memory_order_acquire);
    uint64_t avail=w-c->read;
    if(avail>CAP)return 0;
    if(n>avail)n=(size_t)avail;
    for(size_t i=0;i<n;i++)dst[i]=c->s->pcm[(c->read+i)&(CAP-1)];
    c->read+=n;
    atomic_store_explicit(&c->s->read,c->read,memory_order_release);
    return n;
}
static void *produce(void *arg) {
    producer *p=arg; uint32_t i=0;
    while(i<N){frame f[31];size_t n=N-i<31?N-i:31;
        for(size_t j=0;j<n;j++){f[j].l=(int32_t)(i+j);f[j].r=~f[j].l;}
        size_t k=put(p,f,n);i+=(uint32_t)k;if(!k)sched_yield();}
    return NULL;
}
static void *consume(void *arg) {
    consumer *c=arg; uint32_t i=0;
    while(i<N){frame f[47];size_t n=get(c,f,47);
        for(size_t j=0;j<n;j++){assert(f[j].l==(int32_t)i);assert(f[j].r==~f[j].l);i++;}
        if(!n)sched_yield();}
    return NULL;
}
int main(void) {
    shared *s=calloc(1,sizeof *s);assert(s);producer p;consumer c;frame f[CAP+1]={{0}};frame out[CAP];
    init(s,&p,&c,0);assert(put(&p,f,CAP+1)==CAP);assert(put(&p,f,1)==0);
    assert(get(&c,out,CAP)==CAP);assert(get(&c,out,1)==0);
    assert(put(&p,f,0)==0); /* synchronize last legitimate consumer cursor */
    /* Invalid read cursors must not alter producer geometry/state. */
    atomic_store(&s->read,p.write+1);assert(put(&p,f,1)==0);
    atomic_store(&s->read,p.write-1);assert(put(&p,f,1)==0);
    atomic_store(&s->read,p.write);assert(put(&p,f,1)==1);
    assert(get(&c,out,1)==1);
    puts("full/empty and invalid cursor tests PASS");
    for(int run=0;run<4;run++){
        uint64_t base=run&1?UINT64_MAX-512:0;
        init(s,&p,&c,base);pthread_t a,b;
        assert(!pthread_create(&a,NULL,produce,&p));assert(!pthread_create(&b,NULL,consume,&c));
        assert(!pthread_join(a,NULL));assert(!pthread_join(b,NULL));
        assert(p.write==base+N&&c.read==base+N);assert(get(&c,out,1)==0);
        printf("run %d: %u stereo frames, counter wrap=%s PASS\n",run+1,N,run&1?"yes":"no");
    }
    /* Reset only while producer and consumer are stopped. */
    init(s,&p,&c,0);assert(get(&c,out,1)==0);assert(put(&p,f,1)==1);assert(get(&c,out,1)==1);
    puts("quiesced session reset PASS"); free(s); return 0;
}
