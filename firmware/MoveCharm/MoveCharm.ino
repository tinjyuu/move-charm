#include <M5Unified.h>
#include <Preferences.h>
#include "Motion.h"
using namespace charm;

Preferences store;
Motion motor;
Profile saved{}, demo{}, active{};
bool found=false, real=false, listening=false;
int single=-1, request=0, jog=-1, jogUs=0;
uint32_t expires=0, lastTick=0, lastDraw=0, singleSince=0;
float amps=0;
char line[96]={};
int used=0;
bool overflow=false;
const uint8_t addr=0x25;
const char* names[]={"LOCKED","STAND","WALK","STOPPING","FAULT"};

bool readReg(uint8_t reg, void* data, int len) {
  return M5.Ex_I2C.readRegister(addr,reg,(uint8_t*)data,len,400000);
}
bool mode(int ch,int value) {
  return M5.Ex_I2C.writeRegister8(addr,ch,value,400000);
}
bool pulse(int ch,int us) {
  uint8_t data[2]={uint8_t(us),uint8_t(us>>8)};
  return M5.Ex_I2C.writeRegister(addr,0x60+2*ch,data,2,400000);
}
bool detectUnit() {
  uint8_t id=0, version=0;
  return readReg(0xff,&id,1) && id==addr && readReg(0xfe,&version,1) && version!=255;
}
bool releasePins() {
  bool ok=true;
  for(int i=0;i<8;i++) if(!mode(i,0)) ok=false;
  return ok;
}
bool ensureInputs() {
  for(int i=0;i<8;i++) {
    uint8_t v;
    if(!readReg(i,&v,1)) return false;
    if(v && (!mode(i,0) || !readReg(i,&v,1) || v)) return false;
  }
  return true;
}
void disableDrive(const char* why) {
  if(real || single>=0) {
    if(!releasePins() || !ensureInputs()) why="CHECK POWER";
  }
  single=-1; jog=-1; real=false; request=0;
  if(why) motor.fail(why);
  else if(motor.state!=Fault) motor=Motion{};
}
bool checkCurrent() {
  if(!readReg(0xa0,&amps,4) || !isfinite(amps) || amps<0) {
    disableDrive("I2C / SENSOR"); return false;
  }
  if(amps*1000>=saved.limitMA) { disableDrive("CURRENT"); return false; }
  return true;
}
bool sendPose() {
  int out[8];
  if(!motor.pulses(active,out)) return false;
  for(int i=0;i<8;i++) if(!pulse(i,out[i])) return false;
  return true;
}
void enterStand(bool hardware) {
  if(single>=0 || motor.state!=Off) return;
  active=hardware?saved:demo;
  if(hardware && (!found || !saved.valid() || !detectUnit())) return;
  if(!motor.stand(active)) return;
  real=hardware;
  if(real) {
    if(!checkCurrent()) return;
    if(!releasePins()) { disableDrive("I2C"); return; }
    for(int i=0;i<8;i++) {
      if(!mode(active.axes[i].channel,3) || !pulse(active.axes[i].channel,active.axes[i].center)) {
        disableDrive("I2C"); return;
      }
    }
    if(!sendPose()) disableDrive("I2C");
  }
}
void control() {
  uint32_t now=millis();
  if(int32_t(now-expires)>=0) { request=0; jog=-1; }
  if(now-lastTick<20) return;
  if((real || single>=0) && now-lastTick>=60) disableDrive("DEADLINE");
  lastTick=now;
  if(single>=0) {
    if(now-singleSince>=600) disableDrive(nullptr);
    else checkCurrent();
    return;
  }
  if(real && !checkCurrent()) return;
  motor.tick(active);
  if(real && !sendPose()) disableDrive("I2C");
}
void halt() {
  jog=-1;
  request=0;
  if(single>=0) disableDrive(nullptr);
  else motor.stop();
}
bool inspectUnit() {
  uint8_t modes[8], version;
  float reading;
  if(!detectUnit() || !readReg(0xfe,&version,1) ||
     !readReg(0xa0,&reading,4) || !isfinite(reading)) return false;
  for(int i=0;i<8;i++) if(!readReg(i,modes+i,1)) return false;
  Serial.printf("UNIT fw=%u current=%.1fmA modes=%u%u%u%u%u%u%u%u\n",
    version,reading*1000,modes[0],modes[1],modes[2],modes[3],modes[4],modes[5],modes[6],modes[7]);
  return true;
}
bool command(const char* s) {
  if(!strcmp(s,"unit") && motor.state==Off && single<0) return inspectUnit();
  int a,b,c,d,e,f,g,h;
  char extra;
  if(!strcmp(s,"status")) return true;
  if(!strcmp(s,"info")) {
    Serial.printf("BOARD CoreP4X %dx%d touch=%d SDA=%d SCL=%d\n",
      M5.Display.width(), M5.Display.height(), M5.Touch.isEnabled(),
      M5.Ex_I2C.getSDA(), M5.Ex_I2C.getSCL());
    return true;
  }
  if(!strcmp(s,"stop")) { halt(); return true; }
  if(!strcmp(s,"off")) { disableDrive(nullptr); return true; }
  if(!strcmp(s,"listen")) { listening=true; return true; }
  if(!strcmp(s,"idle")) { listening=false; return true; }
  if(sscanf(s,"walk %d %c",&a,&extra)==1 && a>=1 && a<=3 &&
     motor.state==Stand && !request && motor.canWalk(active,a)) {
    request=a; expires=millis()+10000; return true;
  }
  if(motor.state!=Off || single>=0) return false;
  if(jog>=0) return false;
  if(sscanf(s,"jog %d %d %c",&a,&b,&extra)==2 && a>=0 && a<8 &&
     b>=1100 && b<=1900 && saved.limitMA>0 && found) {
    jog=a; jogUs=b; expires=millis()+10000; return true;
  }
  if(!strcmp(s,"scan")) { found=detectUnit(); if(found && !ensureInputs()) motor.fail("CHECK POWER"); return found && motor.state==Off; }
  if(!strcmp(s,"demo")) { enterStand(false); return true; }
  if(sscanf(s,"axis %d %d %d %d %d %d %d %d %c",&a,&b,&c,&d,&e,&f,&g,&h,&extra)==8 &&
     a>=0 && a<8) {
    saved.axes[a]={b,c,d,e,f,g,h}; return true;
  }
  if(sscanf(s,"limits %d %d %d %c",&a,&b,&c,&extra)==3 && a>0 && a<=15 &&
     b>0 && b<=20 && c>0 && c<=10000) {
    saved.swing=a; saved.lift=b; saved.limitMA=c; return true;
  }
  if(!strcmp(s,"save") && saved.valid())
    return store.putBytes("profile1",&saved,sizeof saved)==sizeof saved;
  return false;
}
void serialInput() {
  for(int n=0;n<32 && Serial.available();n++) {
    int x=Serial.read();
    if(x=='\r') continue;
    if(x!='\n') {
      if(x<32 || x>126 || used>=95) overflow=true;
      else line[used++]=x;
      continue;
    }
    line[used]=0;
    bool ok=!overflow && command(line);
    Serial.printf("MC %s %s unit=%d calibrated=%d live=%d pending=%d mA=%.0f fault=%s\n",
      ok?"OK":"ERR",names[motor.state],found,saved.valid(),real,request,amps*1000,motor.error);
    used=0; overflow=false; break;
  }
}
void touch() {
  auto t=M5.Touch.getDetail();
  static int held=-2;
  if(t.wasPressed()) held=(t.y>=310 && t.y<385 && t.x>250) ? jog : -2;
  if(t.wasHold() && held==jog && motor.state==Off && t.y>=310 && t.y<385 && t.x>250 && single<0) {
    if(jog>=0 && detectUnit()) {
      single=jog; jog=-1; singleSince=millis();
      if(checkCurrent() && (!releasePins() || !mode(single,3) || !pulse(single,jogUs)))
        disableDrive("I2C");
    } else if(jog<0) enterStand(true);
    return;
  }
  if(!t.wasPressed()) return;
  if(t.y>=395) { halt(); return; }
  if(t.y<310 || t.y>=385) return;
  if(motor.state==Off) {
    if(t.x<230 && jog<0) enterStand(false);
  } else if(t.x>250) disableDrive(nullptr);
  else if(t.x<230 && motor.state==Stand) {
    int n=request ? request:1;
    request=0;
    if(motor.canWalk(active,n)) motor.start(n);
    else disableDrive("SPEED");
  }
}
void label(int y,const char* text,uint32_t color,int size=3,int x=240) {
  auto& lcd=M5.Display;
  lcd.setTextSize(size); lcd.setTextColor(color);
  lcd.drawCenterString(text,x,y);
}
void drawFace() {
  auto& lcd=M5.Display;
  constexpr uint32_t bg=0x101327, mint=0x61efcb, pink=0xff809c;
  static int prev=-1;
  int key=(jog+1)*1024+(single+1)*16384+jogUs*262144+motor.state+8*real+16*found+32*request+256*listening+512*saved.valid();
  if(prev!=key) {
    prev=key;
    lcd.fillScreen(bg);
    label(15,real?"LIVE":motor.state==Off?"MOVE CHARM":"PREVIEW",real?pink:mint);
    label(49,found?"8SERVOS  /  ONLINE":"8SERVOS  /  NOT FOUND",0xa1adcd,2);
    char hint[32];
    snprintf(hint,sizeof hint,"CH%d  %d us",single>=0?single:jog,jogUs);
    label(260,(single>=0 || jog>=0)?hint:motor.state==Fault?motor.error:request?"CONFIRM WALK":names[motor.state],pink);
    lcd.fillRoundRect(10,310,220,75,18,0x254256);
    lcd.fillRoundRect(250,310,220,75,18,0x372f51);
    label(334,motor.state==Off?"PREVIEW":request?"CONFIRM":"1 CYCLE",mint,3,120);
    label(334,motor.state==Off?(jog>=0?"HOLD JOG":saved.valid()&&found?"HOLD ARM":"LOCKED"):"RELEASE",0xffffff,3,360);
    lcd.fillRoundRect(10,395,460,78,20,0x9a314b);
    label(421,"STOP",0xffffff);
  }
  for(int leg=0;leg<4;leg++) {
    int x=40+leg*116;
    lcd.fillRect(x,291,60,17,bg);
    int shift=int(motor.angle[leg*2]);
    int lift=int(motor.angle[leg*2+1]*0.5f);
    lcd.fillRoundRect(x+20+shift,302-lift,20,5,2,lift?pink:mint);
  }
  int bob=motor.state==Walk?int(8*sin(motor.frame*0.15708f)):0;
  bool blink=millis()%4100<140;
  for(int x:{158,322}) {
    lcd.fillRect(x-32,86,65,106,bg);
    lcd.fillRoundRect(x-26,blink?138:102+bob,52,blink?8:76,20,listening?pink:mint);
  }
  lcd.fillRect(185,190,110,60,bg);
  if(listening) lcd.fillCircle(240,215,15,pink);
  else lcd.drawArc(240,190+bob,42,34,25,155,pink);
}
void setup() {
  Serial.begin(115200);
  auto cfg=M5.config();

  M5.begin(cfg);
  if(M5.getBoard()!=m5::board_t::board_M5CoreP4X) {
    Serial.println("MC ERR wrong board");
    while(true) delay(1000);
  }
  M5.Display.setRotation(0);
  M5.Display.setBrightness(100);
  M5.Ex_I2C.begin();
  found=detectUnit();
  if(found && !ensureInputs()) motor.fail("CHECK POWER");
  store.begin("movecharm",false);
  if(store.getBytesLength("profile1")==sizeof saved)
    store.getBytes("profile1",&saved,sizeof saved);
  for(int i=0;i<8;i++) demo.axes[i]={i,1100,1500,1900,1,10,160};
  demo.swing=6; demo.lift=8; demo.limitMA=1;
}
void loop() {
  control();
  M5.update();
  touch();
  serialInput();
  if(millis()-lastDraw>=100) { lastDraw=millis(); drawFace(); }
  delay(1);
}
