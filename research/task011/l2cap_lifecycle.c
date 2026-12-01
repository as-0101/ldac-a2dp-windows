/* SPDX-License-Identifier: MIT
 * TASK-011 R2 portable channel ownership prototype and exhaustive host probe.
 * All transitions require the caller's channel lock. No WDF calls here.
 * A successful lower close (or separately proven lower-stack rundown) is
 * required before reusing a channel. Cancel is not a completion.
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
enum phase { CLOSED, OPENING, OPEN, DRAINING, CLOSING, FAULT };
enum result { IGNORED, ACCEPTED, PUBLISH_OPEN, ABORT_OPEN, RETIRED, CLOSE_READY };
enum { SLOTS = 2 };
typedef struct {
    uint64_t phase, generation, stopped, want_close, handle, next_token, close_token;
    uint64_t active[SLOTS];
} channel;
static bool drained(const channel *c) {
    for (unsigned i=0;i<SLOTS;i++) if(c->active[i]) return false;
    return true;
}
static enum result begin(channel *c) {
    if(c->stopped || c->phase!=CLOSED || c->generation==UINT64_MAX) return IGNORED;
    c->generation++; c->phase=OPENING; c->want_close=0; c->next_token=0; c->close_token=0;
    return ACCEPTED;
}
static enum result ask_close(channel *c, uint64_t gen) {
    if(gen!=c->generation || c->phase==CLOSED) return IGNORED;
    c->want_close=1;
    if(c->phase==OPEN) c->phase=DRAINING;
    return ACCEPTED;
}
static enum result stop(channel *c) {
    c->stopped=1; (void)ask_close(c,c->generation); return ACCEPTED;
}
static enum result open_done(channel *c,uint64_t gen,uint64_t handle) {
    if(gen!=c->generation || c->phase!=OPENING) return IGNORED;
    if(!handle) { c->phase=CLOSED; c->want_close=0; return RETIRED; }
    c->handle=handle;
    if(c->want_close || c->stopped) { c->phase=DRAINING; return ABORT_OPEN; }
    c->phase=OPEN; return PUBLISH_OPEN;
}
static enum result reserve(channel *c,unsigned slot) {
    if(slot>=SLOTS || c->phase!=OPEN || c->stopped || c->active[slot] || c->next_token==UINT64_MAX) return IGNORED;
    c->active[slot]=++c->next_token; return ACCEPTED;
}
static enum result complete(channel *c,uint64_t gen,unsigned slot,uint64_t token) {
    if(gen!=c->generation || slot>=SLOTS || !token || c->active[slot]!=token) return IGNORED;
    c->active[slot]=0; return RETIRED;
}
static enum result claim_close(channel *c,uint64_t gen) {
    if(gen!=c->generation || c->phase!=DRAINING || !drained(c) || c->close_token==UINT64_MAX) return IGNORED;
    c->close_token++; c->phase=CLOSING; return CLOSE_READY;
}
static enum result close_done(channel *c,uint64_t gen,uint64_t token,bool ok) {
    if(gen!=c->generation || c->phase!=CLOSING || !token || token!=c->close_token) return IGNORED;
    if(!ok) { c->phase=FAULT; return ACCEPTED; }
    c->phase=CLOSED; c->handle=0; c->want_close=0; return RETIRED;
}
/* Explicit recovery policy, never automatic reuse on close failure. */
static enum result retry_close(channel *c,uint64_t gen) {
    if(gen!=c->generation || c->phase!=FAULT) return IGNORED;
    c->phase=DRAINING; return ACCEPTED;
}
static bool releasable(const channel *c) {
    return c->stopped && c->phase==CLOSED && drained(c);
}
static void check(const channel *c) {
    assert(c->phase<=FAULT);
    if(c->phase==CLOSING || c->phase==FAULT) assert(c->close_token);
    assert((c->phase==CLOSED || c->phase==OPENING)==(c->handle==0));
    if(c->phase==CLOSED || c->phase==OPENING || c->phase==CLOSING || c->phase==FAULT) assert(drained(c));
    if(c->phase==OPEN) assert(!c->stopped && !c->want_close);
    if(c->phase>=DRAINING) assert(c->want_close);
    if(c->active[0] && c->active[1]) assert(c->active[0]!=c->active[1]);
    for(unsigned i=0;i<SLOTS;i++) assert(c->active[i]<=c->next_token);
}
/* Exhaust reachable bounded state space: up to 3 channel generations,
 * 4 unique transfers and 3 close attempts per generation, 2 request slots. Stale
 * completions and duplicate closes included at every reachable state. */
enum { CAP=1<<18 };
static channel nodes[CAP];
static unsigned table[CAP];
static unsigned used;
static uint64_t edges, stale, published, aborts, releases, faults;
static void insert(channel c) {
    check(&c);
    uint64_t h=1469598103934665603ULL;
    const unsigned char *p=(const unsigned char*)&c;
    for(size_t i=0;i<sizeof c;i++){h^=p[i];h*=1099511628211ULL;}
    unsigned i=(unsigned)h&(CAP-1);
    while(table[i]) {
        if(!memcmp(&nodes[table[i]-1],&c,sizeof c)) return;
        i=(i+1)&(CAP-1);
    }
    assert(used<CAP/2); nodes[used++]=c; table[i]=used;
}
static void edge(channel before,channel after,enum result r) {
    edges++; check(&after);
    if(r==IGNORED){assert(!memcmp(&before,&after,sizeof before));stale++;}
    if(r==PUBLISH_OPEN){assert(!before.want_close&&!before.stopped);published++;}
    if(r==ABORT_OPEN){assert(before.want_close||before.stopped);assert(after.phase==DRAINING);aborts++;}
    if(before.stopped) assert(after.stopped);
    if(before.phase==CLOSING && after.phase==FAULT){assert(after.handle==before.handle);faults++;}
    if(releasable(&after)) releases++;
    insert(after);
}
#define TRY(expr) do { channel n=c; enum result r=(expr); edge(c,n,r); } while(0)
int main(void) {
    /* Three source-derived traces that the original state rules violate. */
    channel c={0}; assert(begin(&c)==ACCEPTED); uint64_t g=c.generation;
    assert(ask_close(&c,g)==ACCEPTED); assert(open_done(&c,g,7)==ABORT_OPEN);
    assert(claim_close(&c,g)==CLOSE_READY); assert(claim_close(&c,g)==IGNORED);
    assert(close_done(&c,g,c.close_token,false)==ACCEPTED); assert(begin(&c)==IGNORED);
    assert(retry_close(&c,g)==ACCEPTED);assert(claim_close(&c,g)==CLOSE_READY);assert(close_done(&c,g,1,true)==IGNORED);assert(close_done(&c,g,c.close_token,true)==RETIRED);
    assert(begin(&c)==ACCEPTED);assert(open_done(&c,c.generation,7)==PUBLISH_OPEN);
    assert(ask_close(&c,g)==IGNORED);assert(reserve(&c,0)==ACCEPTED);uint64_t t=c.active[0];
    assert(stop(&c)==ACCEPTED);assert(!releasable(&c));assert(claim_close(&c,c.generation)==IGNORED);
    assert(complete(&c,c.generation,0,t)==RETIRED);assert(claim_close(&c,c.generation)==CLOSE_READY);
    assert(close_done(&c,c.generation,c.close_token,true)==RETIRED);assert(releasable(&c));assert(begin(&c)==IGNORED);
    puts("explicit traces PASS: close-during-open, double close, failed close, stale generation, stale close attempt, remove/drain");
    insert((channel){0});
    for(unsigned i=0;i<used;i++) {
        c=nodes[i]; uint64_t g0=c.generation;
        if(g0<3) TRY(begin(&n));
        TRY(stop(&n));
        for(uint64_t k=0;k<=g0+1;k++) {
            TRY(ask_close(&n,k)); TRY(open_done(&n,k,0)); TRY(open_done(&n,k,7));
            if(c.close_token<3) { TRY(claim_close(&n,k)); }
            for(uint64_t ct=0;ct<=4;ct++) { TRY(close_done(&n,k,ct,true));TRY(close_done(&n,k,ct,false)); }
            TRY(retry_close(&n,k));
            for(unsigned s=0;s<=SLOTS;s++) for(uint64_t t0=0;t0<=5;t0++) TRY(complete(&n,k,s,t0));
        }
        if(c.next_token<4) for(unsigned s=0;s<=SLOTS;s++) TRY(reserve(&n,s));
    }
    printf("reachable states=%u transitions=%llu rejected/unchanged=%llu published=%llu aborted=%llu failed-close=%llu releasable=%llu\n",used,(unsigned long long)edges,(unsigned long long)stale,(unsigned long long)published,(unsigned long long)aborts,(unsigned long long)faults,(unsigned long long)releases);
    puts("all invariants PASS (bounded single-channel model, NOT a Windows driver test)");
}
