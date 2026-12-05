# SPDX-License-Identifier: MIT
"""Exercise exact Session methods with real AVDTP core, mocked peer and encoder.
Run: python3 probe.py SOURCE_ROOT [--expect-old]
No Windows/driver/radio execution.
"""
import pathlib, subprocess, tempfile, sys
root=pathlib.Path(sys.argv[1]).resolve(); old='--expect-old' in sys.argv
s=(root/'service/src/session.cpp').read_text()
methods=s[s.index('bool Session::start_stream()'):s.index('void Session::reconfigure_rate(')]
harness=r'''
#include <cassert>
#include <cstdio>
#include <deque>
#include "oa2dp/avdtp.h"
#define LOGW(...) ((void)0)
struct Session {
 oa2dp_avdtp av_{}; uint8_t local_seid_=1;
 bool media_open_=true,sig_open_=true,audio_ready_=true,streaming_=true,stopping_=false;
 unsigned sends=0,starts=0,stops=0; uint8_t signal=0; uint32_t clock=1;
 std::deque<int> answers; oa2dp_avdtp_event event{};
 static int send(void* u,const uint8_t* p,size_t n){auto& s=*static_cast<Session*>(u);assert(n>=2);s.signal=p[1]&63;s.sends++;return 0;}
 static uint32_t now(void* u){return static_cast<Session*>(u)->clock;}
 static void ev(void* u,const oa2dp_avdtp_event* e){static_cast<Session*>(u)->event=*e;}
 Session(){oa2dp_avdtp_callbacks cb{send,now,ev,nullptr,nullptr};oa2dp_avdtp_init(&av_,&cb,this,672);oa2dp_avdtp_caps caps{};assert(oa2dp_avdtp_add_sep(&av_,OA2DP_AVDTP_TSEP_SRC,0,&caps)==1);auto* sep=oa2dp_avdtp_sep_get(&av_,1);sep->state=OA2DP_SEP_STREAMING;sep->remote_seid=3;}
 bool request(int label,oa2dp_avdtp_event& out){if(label<0)return false;assert(!answers.empty());int a=answers.front();answers.pop_front();if(a==0){clock+=100000;oa2dp_avdtp_check_timeouts(&av_);out=event;return false;}uint8_t p[]={uint8_t((label<<4)|(a==1?OA2DP_AVDTP_MSG_ACCEPT:OA2DP_AVDTP_MSG_REJECT)),signal,12,OA2DP_AVDTP_BAD_STATE};assert(oa2dp_avdtp_input(&av_,p,a==1?2:4)==OA2DP_OK);out=event;return a==1;}
 void begin_streaming(){if(!streaming_&&media_open_&&audio_ready_){streaming_=true;starts++;}}
 void end_streaming(){if(streaming_)stops++;streaming_=false;}
 void publish(const char*){}
 bool start_stream();void suspend_stream();
};
'''
main=r'''
int main(){
 {Session s;s.answers={1,1};s.suspend_stream();assert(!s.streaming_);assert(s.start_stream());assert(s.streaming_&&s.sends==2);}
 for(int failure:{0,2}){Session s;s.answers={failure,1,1};s.suspend_stream();assert(!s.streaming_);assert(oa2dp_avdtp_sep_get(&s.av_,1)->state==OA2DP_SEP_STREAMING);bool ok=s.start_stream();
#ifdef EXPECT_OLD
 assert(!ok&&!s.streaming_&&s.sends==1);printf("old: SUSPEND %s -> no recovery\n",failure?"reject":"timeout");
#else
 assert(ok&&s.streaming_&&s.sends==3);printf("candidate: SUSPEND %s -> retry accepted, START accepted\n",failure?"reject":"timeout");
#endif
 }
#ifndef EXPECT_OLD
 {Session s;s.answers={2,2};s.suspend_stream();assert(!s.start_stream());assert(!s.streaming_&&s.sends==2);}
 {Session s;s.streaming_=false;s.stopping_=true;assert(!s.start_stream()&&s.sends==0);}
 {Session s;s.streaming_=false;s.sig_open_=false;assert(!s.start_stream()&&s.sends==0);}
 {Session s;s.streaming_=false;s.media_open_=false;assert(!s.start_stream()&&s.sends==0);}
 {Session s;s.streaming_=false;s.audio_ready_=false;assert(!s.start_stream()&&s.sends==0);}
 {Session s;assert(s.start_stream()&&s.sends==0&&s.starts==0);}
#endif
 puts("PASS");}
'''
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d); (p/'test.cpp').write_text(harness+methods+main)
 objs=[]
 for f in ['avdtp','a2dp_codecs']:
  obj=p/(f+'.o');subprocess.run(['cc','-std=c99','-g','-fsanitize=address,undefined','-I'+str(root/'core/include'),'-c',str(root/'core/src'/ (f+'.c')),'-o',str(obj)],check=True);objs.append(str(obj))
 subprocess.run(['c++','-std=c++17','-g','-fsanitize=address,undefined','-I'+str(root/'core/include'),*(['-DEXPECT_OLD'] if old else []),str(p/'test.cpp'),*objs,'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
