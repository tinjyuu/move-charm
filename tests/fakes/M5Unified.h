#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
static uint32_t clockMs;
uint32_t millis(){return clockMs;}
void delay(int n){clockMs+=n;}
struct FakeBus {
  int writes=0, modes[8]={}, pulses[8]={};
  float current=.1;
  bool connected=true;
  int getSDA(){return 18;} int getSCL(){return 16;}
  void begin(){}
  bool readRegister(int,int reg,uint8_t* p,int,int) {
    if(!connected) return false;
    if(reg==0xa0) memcpy(p,&current,4);
    else if(reg<8) *p=modes[reg];
    else *p=reg==0xff?0x25:1;
    return true;
  }
  bool writeRegister8(int,int ch,int value,int) {
    writes++; modes[ch]=value; return connected;
  }
  bool writeRegister(int,int reg,uint8_t* p,int,int) {
    writes++; pulses[(reg-0x60)/2]=p[0]+256*p[1]; return connected;
  }
};
struct FakeTouch {
  int x=0,y=0,event=0;
  bool isEnabled(){return true;}
  FakeTouch getDetail(){return *this;}
  bool wasPressed(){return event==1;}
  bool wasHold(){return event==2;}
};
namespace m5 { enum class board_t{board_M5CoreP4X}; }
#define NOOP(name) template<class... T> void name(T...){}
struct {
  FakeBus Ex_I2C;
  FakeTouch Touch;
  struct {
    int width(){return 480;} int height(){return 480;} NOOP(setBrightness)
    NOOP(fillRect) NOOP(fillRoundRect) NOOP(drawCenterString) NOOP(setTextSize)
    NOOP(setTextColor) NOOP(fillScreen) NOOP(fillCircle) NOOP(drawArc) NOOP(setRotation)
  } Display;
  NOOP(begin) NOOP(update)
  int config(){return 0;}
  m5::board_t getBoard(){return m5::board_t::board_M5CoreP4X;}
} M5;
struct {
  NOOP(begin) NOOP(println) NOOP(printf)
  int available(){return 0;}
  int read(){return 0;}
} Serial;
