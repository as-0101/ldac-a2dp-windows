#ifdef NDEBUG
#undef NDEBUG
#endif
/* SPDX-License-Identifier: MIT */
/* Offline regression against actual AVDTP implementation, not radio I/O. */
#include "oa2dp/avdtp.h"
#include "oa2dp/a2dp_codecs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned lost;
static int tx(void *u, const uint8_t *p, size_t n){(void)u;(void)p;(void)n;return 0;}
static void event(void *u,const oa2dp_avdtp_event *e){(void)u;if(e->timed_out)lost++;}
static int reply(oa2dp_avdtp *a,int l,uint8_t sig){uint8_t p[]={ (uint8_t)((l<<4)|OA2DP_AVDTP_MSG_ACCEPT),sig};return oa2dp_avdtp_input(a,p,sizeof p);}
int main(void){
 oa2dp_avdtp a; oa2dp_avdtp_callbacks cb={tx,0,event,0,0}; oa2dp_avdtp_caps c={0}; oa2dp_codec_caps codec;
 oa2dp_codec_local_caps(OA2DP_CODEC_SBC,&codec); c.media_transport=c.media_codec=true;
 c.codec_len=(uint8_t)oa2dp_codec_build(&codec,c.codec,sizeof c.codec);
 oa2dp_avdtp_init(&a,&cb,0,672); assert(oa2dp_avdtp_add_sep(&a,OA2DP_AVDTP_TSEP_SRC,0,&c)==1);
 assert(oa2dp_avdtp_add_sep(&a,OA2DP_AVDTP_TSEP_SRC,0,&c)==2);
 const uint8_t sig[]={OA2DP_AVDTP_SET_CONFIGURATION,OA2DP_AVDTP_OPEN,OA2DP_AVDTP_START,OA2DP_AVDTP_SUSPEND,OA2DP_AVDTP_RECONFIGURE,OA2DP_AVDTP_CLOSE,OA2DP_AVDTP_ABORT,OA2DP_AVDTP_DELAYREPORT};
 unsigned bad=0;
 for(unsigned i=0;i<sizeof sig;i++){
   oa2dp_avdtp_reset(&a); oa2dp_avdtp_sep *s=oa2dp_avdtp_sep_get(&a,1); s->remote_seid=3;s->state=OA2DP_SEP_OPEN;
   int l=-1;switch(sig[i]){
    case OA2DP_AVDTP_SET_CONFIGURATION:s->state=OA2DP_SEP_IDLE;l=oa2dp_avdtp_set_configuration(&a,1,3,&c);break;
    case OA2DP_AVDTP_OPEN:s->state=OA2DP_SEP_CONFIGURED;l=oa2dp_avdtp_open(&a,1);break;
    case OA2DP_AVDTP_START:l=oa2dp_avdtp_start(&a,1);break;
    case OA2DP_AVDTP_SUSPEND:s->state=OA2DP_SEP_STREAMING;l=oa2dp_avdtp_suspend(&a,1);break;
    case OA2DP_AVDTP_RECONFIGURE:l=oa2dp_avdtp_reconfigure(&a,1,&c);break;
    case OA2DP_AVDTP_CLOSE:l=oa2dp_avdtp_close(&a,1);break;
    case OA2DP_AVDTP_ABORT:l=oa2dp_avdtp_abort(&a,1);break;
    case OA2DP_AVDTP_DELAYREPORT:l=oa2dp_avdtp_delay_report(&a,1,100);break;
   }
   assert(l>=0); int unrelated=oa2dp_avdtp_discover(&a);assert(unrelated>=0);
   unsigned before=lost;oa2dp_avdtp_media_closed(&a,1);int ret=reply(&a,l,sig[i]);
   int ok=ret==OA2DP_ERR_PROTO&&s->state==OA2DP_SEP_IDLE&&!s->config.media_codec&&lost==before+1&&a.pending[unrelated].used;
   printf("%s: late response rc=%d state=%s canceled=%u %s\n",oa2dp_avdtp_signal_name(sig[i]),ret,oa2dp_sep_state_name(s->state),lost-before,ok?"PASS":"FAIL");bad+=!ok;
   assert(reply(&a,unrelated,OA2DP_AVDTP_DISCOVER)==OA2DP_OK);
   int new_label=oa2dp_avdtp_set_configuration(&a,1,3,&c);if(ok){assert(new_label>=0);assert(reply(&a,new_label,OA2DP_AVDTP_SET_CONFIGURATION)==OA2DP_OK);assert(s->state==OA2DP_SEP_CONFIGURED);}
 }
 printf("%u cases, %u failures\n",(unsigned)sizeof sig,bad);return bad?1:0;
}
