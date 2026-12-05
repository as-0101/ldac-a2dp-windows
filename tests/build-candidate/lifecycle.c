#ifdef NDEBUG
#undef NDEBUG
#endif
/* SPDX-License-Identifier: MIT */
#include "channel_lifecycle.h"
#include <assert.h>
#include <stdio.h>
static unsigned long long transitions;
static void explore(OA2DP_LIFECYCLE l, int depth) {
    assert(l.State>=ChannelClosed && l.State<=ChannelDraining);
    assert(l.Pending<=64);
    if(l.State==ChannelClosed || l.State==ChannelOpening) assert(!l.Pending);
    if(l.State==ChannelOpen) assert(!l.CloseRequested);
    if(l.State>=ChannelClosePending) assert(l.CloseRequested);
    if(l.State==ChannelDraining) assert(l.Pending);
    if(!depth)return;
    for(int action=0;action<9;action++) {
        OA2DP_LIFECYCLE n=l;
        switch(action) {
        case 0: if(l.Generation<3) Oa2dpLifeBegin(&n); break;
        case 1: Oa2dpLifeWantClose(&n); break;
        case 2: if(l.State==ChannelOpening)Oa2dpLifeOpenDone(&n,1,0);break;
        case 3: if(l.State==ChannelOpening)Oa2dpLifeOpenDone(&n,0,0);break;
        case 4: if(l.State==ChannelOpening)Oa2dpLifeOpenDone(&n,1,1);break;
        case 5: if(l.Pending<3) Oa2dpLifeReserveTransfer(&n);break;
        case 6: if(l.Pending)Oa2dpLifeRetireTransfer(&n);break;
        case 7: Oa2dpLifeClaimClose(&n);break;
        case 8: if(l.State==ChannelClosing){Oa2dpLifeCloseDone(&n,1);explore(n,depth-1); n=l;Oa2dpLifeCloseDone(&n,0);}break;
        }
        if(n.State!=l.State||n.Pending!=l.Pending||n.Generation!=l.Generation||n.CloseRequested!=l.CloseRequested) {++transitions;explore(n,depth-1);}
    }
}
int main(void){
    OA2DP_LIFECYCLE l={0};assert(Oa2dpLifeBegin(&l)); assert(!Oa2dpLifeClaimClose(&l));assert(l.CloseRequested); assert(Oa2dpLifeOpenDone(&l,1,0));assert(l.State==ChannelClosePending); assert(Oa2dpLifeClaimClose(&l)); assert(!Oa2dpLifeClaimClose(&l));Oa2dpLifeCloseDone(&l,0);assert(l.State==ChannelClosePending);assert(!Oa2dpLifeBegin(&l));assert(Oa2dpLifeClaimClose(&l));Oa2dpLifeCloseDone(&l,1);assert(Oa2dpLifeBegin(&l));assert(!Oa2dpLifeOpenDone(&l,1,0));for(int i=0;i<64;i++)assert(Oa2dpLifeReserveTransfer(&l));assert(!Oa2dpLifeReserveTransfer(&l));assert(Oa2dpLifeClaimClose(&l));Oa2dpLifeCloseDone(&l,1);assert(l.State==ChannelDraining);assert(!Oa2dpLifeBegin(&l));for(int i=0;i<64;i++)Oa2dpLifeRetireTransfer(&l);assert(l.State==ChannelClosed);assert(Oa2dpLifeBegin(&l));assert(l.Generation==3);
    explore((OA2DP_LIFECYCLE){0},13);printf("actual integrated lifecycle header: %llu state-changing transitions PASS\n",transitions);return 0;
}
