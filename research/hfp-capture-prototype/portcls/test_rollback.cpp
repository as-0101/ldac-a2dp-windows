#include "rollback.h"
#include <cassert>
int main() {
  constexpr auto ok=[](int s){return s==0;};
  bool t=true,w=false; // second registration failed, only topo registered
  int calls=0;
  int r=hfp::UndoPair(t,w,0,[&](bool wave){++calls;assert(!wave);return -3;},ok);
  assert(r==-3 && t && !w && calls==1);
  r=hfp::UndoPair(t,w,0,[&](bool wave){++calls;assert(!wave);return 0;},ok);
  assert(r==0 && !t && !w && calls==2);
  t=w=true; calls=0;
  r=hfp::UndoPair(t,w,0,[&](bool wave){++calls;assert(wave==(calls==1));return wave?-9:0;},ok);
  assert(r==-9 && !t && w && calls==2);
}
