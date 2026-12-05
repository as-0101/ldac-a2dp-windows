/* SPDX-License-Identifier: MIT */
/* Offline randomized protocol/parser regression; no radio or Windows I/O. */
#include "oa2dp/avdtp.h"
#include "oa2dp/a2dp_codecs.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define CASES 200000u
static uint32_t rng=0x20348a2du;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
typedef struct{uint32_t now;unsigned sends,events,expired;int fail;} fixture;
static int send(void *u,const uint8_t *p,size_t n){fixture *f=u;assert(p&&n>0&&n<=48);f->sends++;return f->fail;}
static uint32_t now(void *u){return ((fixture*)u)->now;}
static void event(void *u,const oa2dp_avdtp_event *ev){fixture *f=u;assert(ev->sep_count<=OA2DP_AVDTP_MAX_SEPS);f->events++;if(ev->timed_out)f->expired++;}
static void setup(oa2dp_avdtp *a,fixture *f){
    oa2dp_avdtp_callbacks cb={send,now,event,0,0};oa2dp_avdtp_caps c={0};oa2dp_codec_caps codec;
    oa2dp_codec_local_caps(OA2DP_CODEC_SBC,&codec);int n=oa2dp_codec_build(&codec,c.codec,sizeof c.codec);
    assert(n>0);c.codec_len=(uint8_t)n;c.media_transport=c.media_codec=true;
    oa2dp_avdtp_init(a,&cb,f,48);assert(oa2dp_avdtp_add_sep(a,OA2DP_AVDTP_TSEP_SRC,0,&c)==1);
}
static unsigned pending(const oa2dp_avdtp *a){unsigned n=0;for(int i=0;i<16;i++)n+=a->pending[i].used;return n;}
int main(void){
    oa2dp_avdtp a;fixture f={0};setup(&a,&f);uint8_t p[1100],out[128];unsigned rejects=0,valid=0;
    for(unsigned i=0;i<CASES;i++){
        size_t n=next()%sizeof p;for(size_t j=0;j<n;j++)p[j]=(uint8_t)next();
        if(i%8==0&&n>=3){p[0]&=0xf0;p[1]=(uint8_t)(1+next()%13);p[2]=4;}
        if(i%32==0)oa2dp_avdtp_discover(&a);
        int rc=oa2dp_avdtp_input(&a,p,n);if(rc<0)rejects++;else valid++;
        oa2dp_avdtp_caps c;uint8_t ec=0,cat=0;
        if(oa2dp_avdtp_caps_parse(p,n,(i&1)!=0,&c,&ec,&cat)==0){
            int k=oa2dp_avdtp_caps_build(&c,false,out,sizeof out);assert(k<=0||(size_t)k<=sizeof out);
        }
        oa2dp_codec_caps cc;if(oa2dp_codec_parse(p,n,&cc)==0){
            int k=oa2dp_codec_build(&cc,out,sizeof out);assert(k<=0||(size_t)k<=sizeof out);
        }
        assert(a.sep_count==1);assert(a.rx_len<=sizeof a.rx_buf);assert(a.seps[0].state<=OA2DP_SEP_ABORTING);
        f.now+=next()%20;oa2dp_avdtp_check_timeouts(&a);
        if(i%127==0){oa2dp_avdtp_reset(&a);assert(!pending(&a)&&!a.rx_active&&a.seps[0].state==OA2DP_SEP_IDLE);}
    }
    printf("%u input sequences: %u accepted/dispatched, %u returned errors; %u send callbacks, %u events\n",CASES,valid,rejects,f.sends,f.events);
    oa2dp_avdtp_reset(&a);f.now=UINT32_MAX-1000;f.expired=0;
    for(int i=0;i<16;i++)assert(oa2dp_avdtp_discover(&a)>=0);
    assert(pending(&a)==16);assert(oa2dp_avdtp_discover(&a)==OA2DP_ERR_BUSY);
    f.now+=OA2DP_AVDTP_TIMEOUT_MS-1;oa2dp_avdtp_check_timeouts(&a);assert(pending(&a)==16);
    f.now++;oa2dp_avdtp_check_timeouts(&a);assert(!pending(&a)&&f.expired==16);
    f.fail=1;assert(oa2dp_avdtp_discover(&a)==OA2DP_ERR_IO);assert(!pending(&a));
    f.fail=0;assert(oa2dp_avdtp_discover(&a)>=0);oa2dp_avdtp_reset(&a);assert(!pending(&a));
    puts("transaction exhaustion, timer wrap, I/O failure and reset: PASS");return 0;
}
