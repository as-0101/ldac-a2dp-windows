#include "hfp_capture_km.h"
#include <cassert>
int main(){
 hfp::CapturePipe p; hfp::InitCapture(&p);
 short dma[4]={-1,-1,-1,-1}, src[]={1,2,3,4,5,6}; hfp::CaptureCommit y{};
 assert(hfp::StartCapture(&p,23));
 assert(hfp::WriteMic(&p,23,src,6)==6);
 assert(!hfp::AdvanceCapture(&p,22,dma,4,6,&y) && dma[0]==-1);
 assert(hfp::AdvanceCapture(&p,23,dma,4,6,&y));
 assert(dma[2]==3 && dma[3]==4 && dma[0]==5 && dma[1]==6);
 assert(y.EndFrame==6 && y.FreshFrames==4 && y.DroppedFrames==2);
 assert(hfp::AdvanceCapture(&p,23,dma,4,8,&y)&&y.StarvedFrames==2);
 hfp::StopCapture(&p,22); assert(hfp::WriteMic(&p,23,src,1)==1);
 hfp::StopCapture(&p,23);
 assert(!hfp::AdvanceCapture(&p,23,dma,4,9,&y));
 assert(!hfp::StartCapture(&p,23)&&hfp::StartCapture(&p,24));
 assert(hfp::AdvanceCapture(&p,24,dma,4,1,&y) && y.FreshFrames==0);
}
