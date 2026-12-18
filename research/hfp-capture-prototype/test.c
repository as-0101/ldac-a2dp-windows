#include "pcm_bridge.h"
#include <assert.h>
int main(void) {
    hfp_pcm_ring r; int16_t s[3], a[]={1,-2,3,4}, b[4]={0};
    assert(!hfp_pcm_init(&r,s,0)); assert(hfp_pcm_init(&r,s,3));
    assert(!hfp_pcm_start(&r,0)); assert(hfp_pcm_start(&r,7));
    assert(!hfp_pcm_start(&r,8));
    assert(!hfp_pcm_push(&r,6,a,4)); assert(hfp_pcm_push(&r,7,a,4)==3);
    assert(hfp_pcm_pop(&r,7,b,2)==2 && b[0]==1 && b[1]==-2);
    assert(hfp_pcm_push(&r,7,a+2,2)==2);
    assert(hfp_pcm_pop(&r,7,b,4)==3 && b[0]==3 && b[1]==3 && b[2]==4 && b[3]==0);
    assert(hfp_pcm_push(&r,7,a,1)==1); hfp_pcm_stop(&r);
    assert(!hfp_pcm_pop(&r,7,b,4) && !hfp_pcm_push(&r,7,a,1));
    assert(!hfp_pcm_start(&r,7) && hfp_pcm_start(&r,8)); assert(!hfp_pcm_pop(&r,8,b,4));
    assert(!hfp_pcm_push(&r,7,a,1)); return 0;
}
