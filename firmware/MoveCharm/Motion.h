#pragma once
#include <stdint.h>
#include <math.h>

namespace charm {
struct Axis {
  int channel, low, center, high, sign, usPerDegree, degreesPerSecond;
};
struct Profile {
  Axis axes[8];
  int swing, lift, limitMA;
  bool valid() const {
    if (swing<1 || swing>15 || lift<1 || lift>20 || limitMA<=0 || limitMA>10000) return false;
    unsigned used=0;
    for(int i=0;i<8;i++) {
      const Axis& a=axes[i];
      if(a.channel<0 || a.channel>7 || (used & (1u<<a.channel))) return false;
      used |= 1u<<a.channel;
      if((a.sign!=1 && a.sign!=-1) || a.usPerDegree<1 || a.usPerDegree>30 ||
         a.low<500 || a.high>2500 || a.center<=a.low || a.center>=a.high ||
         a.degreesPerSecond<1 || a.degreesPerSecond>360) return false;
      int span=(i%2 ? lift:swing)*a.usPerDegree;
      if(a.center-span<a.low || a.center+span>a.high) return false;
    }
    return true;
  }
};

enum State { Off, Stand, Walk, Landing, Fault };
struct Motion {
  State state=Off;
  const char* error="";
  int frame=0, total=0, landing=0;
  float angle[8]={}, raised[4]={}, initial[4]={};
  static float ease(float x) {
    return x<=0 ? 0 : x>=1 ? 1 : x*x*(3-2*x);
  }
  void fail(const char* why) { state=Fault; error=why; }
  bool stand(const Profile& p) {
    if(state!=Off || !p.valid()) return false;
    for(float& v:angle) v=0;
    state=Stand;
    return true;
  }
  bool start(int cycles) {
    if(state!=Stand || cycles<1 || cycles>3) return false;
    for(int i=0;i<4;i++) initial[i]=angle[i*2];
    frame=0; total=cycles*160; state=Walk;
    return true;
  }
  void stop() {
    if(state!=Walk) return;
    for(int i=0;i<4;i++) raised[i]=angle[2*i+1];
    landing=0;
    state=Landing;
  }
  // 50 Hz. Logical leg indices FL, FR, RL, RR. One 40-tick slot per foot.
  void tick(const Profile& p) {
    if(state==Landing) {
      float k=1-ease(++landing/20.f);
      for(int i=0;i<4;i++) angle[2*i+1]=raised[i]*k;
      if(landing==20) state=Stand;
      return;
    }
    if(state!=Walk) return;
    const int slot[4]={1,3,0,2};
    ++frame;
    float envelope=ease(frame/40.f)*ease((total-frame)/40.f);
    for(int i=0;i<4;i++) {
      int t=(frame+160-40*slot[i])%160;
      float sweep=t<=30 ? -1+2*ease((t-10)/20.f) :
                  t<=40 ? 1 : 1-2*ease((t-40)/120.f);
      angle[2*i]=initial[i]*(1-ease(frame/40.f))+p.swing*sweep*envelope;
      angle[2*i+1]=p.lift*ease(t/10.f)*ease((40-t)/10.f);
    }
    if(frame==total) state=Stand;
  }
  bool pulses(const Profile& p,int out[8]) const {
    if(!p.valid() || state==Off || state==Fault) return false;
    for(int i=0;i<8;i++) {
      const Axis& a=p.axes[i];
      int us=a.center+a.sign*lroundf(angle[i]*a.usPerDegree);
      if(us<a.low || us>a.high) return false;
      out[a.channel]=us;
    }
    return true;
  }
  bool canWalk(const Profile& p,int n) const {
    Motion m=*this;
    if(!p.valid() || !m.start(n)) return false;
    // Preflight complete trajectory including entry from a stopped stance.
    while(m.state==Walk) {
      Motion old=m;
      m.tick(p);
      for(int i=0;i<8;i++) {
        float maxDelta=p.axes[i].degreesPerSecond/50.f;
        if(fabsf(m.angle[i]-old.angle[i])>maxDelta) return false;
      }
    }
    return true;
  }
};
}
