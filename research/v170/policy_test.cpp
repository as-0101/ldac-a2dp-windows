#include "profile_policy.h"
#include <cassert>
#include <cstdio>
using namespace oa2dp::v170;
int main(){
 Policy p; p.apply(Event::Pair); p.apply(Event::RadioOn);
 assert(p.apply(Event::Connect)==Action::Open); auto t=p.generation;
 assert(p.apply(Event::Opened,t)==Action::None && p.connected());
 assert(p.apply(Event::Disconnect)==Action::Close && !p.connected()); auto c=p.generation;
 assert(p.apply(Event::Opened,t)==Action::None && p.phase==Phase::Closing);
 assert(p.apply(Event::CloseFailed,c)==Action::Reconcile && p.phase==Phase::Unknown);
 assert(p.apply(Event::Closed,c)==Action::None);
 assert(p.apply(Event::AclUp)==Action::None && p.apply(Event::Run)==Action::None);
 assert(p.apply(Event::RadioOff)==Action::None && p.apply(Event::RadioOn)==Action::None);
 assert(p.apply(Event::Connect)==Action::Open); t=p.generation;
 assert(p.apply(Event::Opened,t)==Action::None && p.connected());
 assert(p.apply(Event::Quiesce)==Action::Close); c=p.generation;
 assert(p.apply(Event::Connect)==Action::None && p.quiescing);
 assert(p.apply(Event::Closed,c)==Action::None);
 assert(p.apply(Event::CancelQuiesce)==Action::None);
 assert(p.apply(Event::Connect)==Action::Open); t=p.generation;
 assert(p.apply(Event::OpenFailed,t)==Action::Reconcile);
 assert(p.apply(Event::Closed,t)==Action::None);
 assert(p.apply(Event::Retry)==Action::Open); t=p.generation;
 assert(p.apply(Event::Unpair)==Action::Close); c=p.generation;
 assert(p.apply(Event::Opened,t)==Action::None && !p.connected());
 assert(p.apply(Event::Closed,c)==Action::None);
 assert(p.apply(Event::Run)==Action::None);
 // Independent second device, blocked first unaffected.
 Policy q; q.apply(Event::Pair); q.apply(Event::RadioOn); assert(q.apply(Event::Connect)==Action::Open);
 assert(q.apply(Event::Opened,q.generation)==Action::None && q.connected());
 assert(!p.connected());
 // Model exploration with deterministic PRNG. This checks policy safety, not physical channels.
 uint32_t seed=0x170; unsigned opens=0,closes=0,steps=0;
 for(unsigned run=0;run<1000;run++){
   Policy a;
   for(unsigned i=0;i<200;i++){
     seed=seed*1664525u+1013904223u;
     Event e=static_cast<Event>((seed>>16)%17);
     uint64_t token=a.generation; if(seed&1)token+=1;
     auto before=a; auto act=a.apply(e,token); ++steps;
     if(act==Action::Open){++opens;assert(a.allowed()&&a.phase==Phase::Opening&&before.phase==Phase::Down);}
     if(act==Action::Close){++closes;assert(a.phase==Phase::Closing&&!a.allowed());}
     assert(!a.connected()||a.allowed());
     if(e==Event::Opened && token!=before.generation)assert(a.phase==before.phase && act==Action::None);
     if(a.blocked)assert(act!=Action::Open);
   }
 }
 std::printf("PASS: deterministic scenarios; %u generated steps, %u open, %u close\n",steps,opens,closes);
}
