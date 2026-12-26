#include "../firmware/MoveCharm/Motion.h"
#include <cassert>
#include <cstdio>
using namespace charm;
int main() {
  Profile p{};
  Motion m;
  assert(!m.stand(p) && !m.start(1));
  for(int i=0;i<8;i++) p.axes[i]={7-i,1150,1450+10*i,1850,i%2?-1:1,10,160};
  p.swing=6; p.lift=8; p.limitMA=1000;
  assert(p.valid());
  Profile bad=p;
  bad.axes[0].channel=0;
  assert(!bad.valid());
  bad=p; bad.axes[0].low=1440; assert(!bad.valid());
  bad=p; bad.axes[0].sign=0; assert(!bad.valid());
  assert(m.stand(p) && !m.start(0) && !m.start(4));
  bad=p; bad.axes[1].degreesPerSecond=1; assert(!m.canWalk(bad,1));
  int out[8];
  assert(m.pulses(p,out) && out[7]==1450 && out[0]==1520);
  for(int n=1;n<=3;n++) {
    assert(m.canWalk(p,n) && m.start(n) && !m.start(1));
    for(int t=0;t<160*n;t++) {
      assert(m.state==Walk);
      Motion stopped=m;
      stopped.stop();
      for(int k=0;k<20;k++) {
        stopped.tick(p);
        for(int i=0;i<8;i+=2) {
          assert(stopped.angle[i]==m.angle[i]);
          assert(stopped.angle[i+1]<=m.angle[i+1]);
        }
      }
      assert(stopped.state==Stand);
      for(int i=1;i<8;i+=2) assert(stopped.angle[i]==0);
      m.tick(p);
      int raised=0;
      for(int i=1;i<8;i+=2) raised+=m.angle[i]>0;
      assert(raised<=1 && m.pulses(p,out));
      if(t==9) assert(out[2]==1420);
    }
    assert(m.state==Stand);
    for(float v:m.angle) assert(v==0);
  }
  m.fail("test"); assert(!m.start(1) && !m.stand(p) && !m.pulses(p,out));
  puts("PASS: validation, mapping, 960 gait frames and stop points, fault latch");
}
