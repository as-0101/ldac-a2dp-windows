#include "wavert_capture.h"
#include <assert.h>
int main(void) {
    hfp_pcm_ring r; int16_t q[10], dma[4]={-1,-1,-1,-1}, raw[]={11,22,33,44,55,66};
    hfp_capture_result m;
    assert(hfp_pcm_init(&r,q,10)&&hfp_pcm_start(&r,1));
    assert(hfp_pcm_push(&r,1,raw,2)==2);
    assert(!hfp_capture_write(&r,1,dma,8,1,6,&m) && dma[0]==-1);
    assert(hfp_capture_write(&r,1,dma,8,6,6,&m));
    assert(dma[3]==11 && dma[0]==22 && dma[1]==0 && dma[2]==-1);
    assert(m.from_sco==2 && m.silence==1 && !m.discarded);
    assert(hfp_pcm_push(&r,1,raw,6)==6);
    assert(hfp_capture_write(&r,1,dma,8,0,12,&m));
    assert(dma[2]==33 && dma[3]==44 && dma[0]==55 && dma[1]==66 && m.discarded==2);
    hfp_pcm_stop(&r);
    assert(!hfp_capture_write(&r,1,dma,8,0,8,&m) && dma[0]==55);
    return 0;
}
