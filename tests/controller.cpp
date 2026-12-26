#include "../firmware/MoveCharm/MoveCharm.ino"
#include <cassert>
void press(int x,int y,int event=1) {
  M5.Touch={x,y,event}; touch(); M5.Touch={};
}
int main() {
  auto& bus=M5.Ex_I2C;
  setup();
  assert(found && !saved.valid() && !bus.writes);
  enterStand(true); assert(!real && !bus.writes);
  bus.modes[0]=3; setup(); assert(!bus.modes[0] && bus.writes==1);
  bus.writes=0;
  assert(command("demo") && command("walk 2") && !command("walk 1"));
  clockMs=10001; control(); assert(!request && motor.state==Stand);
  assert(command("walk 1")); press(90,340); assert(motor.state==Walk);
  press(90,410); assert(motor.state==Landing);
  for(int i=0;i<20;i++){clockMs+=20;control();}
  assert(motor.state==Stand && !bus.writes);
  command("off");
  assert(command("limits 5 8 800"));
  assert(!command("jog 8 1500") && command("jog 3 1540"));
  assert(!bus.writes);
  press(320,330); press(320,330,2);
  assert(single==3 && bus.pulses[3]==1540);
  for(int i=0;i<30;i++){clockMs+=20;control();}
  assert(single==-1 && !bus.modes[3]);
  for(int i=0;i<8;i++) saved.axes[i]={7-i,1200,1450+i,1800,1,10,160};
  assert(command("save"));
  press(320,330); assert(!real); press(320,330,2);
  assert(real && bus.pulses[7]==1450 && bus.pulses[0]==1457);
  bus.current=1; clockMs+=20; control();
  assert(!real && motor.state==Fault && !command("demo"));
  for(int v:bus.modes) assert(!v);
  motor=Motion{}; bus.current=0; enterStand(true); clockMs+=60; control();
  assert(!real && motor.state==Fault);
  motor=Motion{}; enterStand(true); bus.connected=false; clockMs+=20; control();
  assert(!real && motor.state==Fault && !strcmp(motor.error,"CHECK POWER"));
  puts("PASS: preview isolation, confirmation, jog, current, deadline, I2C fault");
}
