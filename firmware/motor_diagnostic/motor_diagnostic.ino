// Standalone diagnostic. Never opens Preferences or changes song calibration.
#include <Arduino.h>
#include <Wire.h>
#include "pulse_engine.h"
namespace pulses { bool startFast(int32_t,int32_t,float,float,float,bool,bool,Trigger,bool); }

float mmRev=0, sppr=0, pppr=0, travel=0, ramp=80, slideTol=10, pressTol=3.6;
bool sr=false, pr=false, configured=false, homed=false, aborted=false;
uint32_t heartbeat=0, encAt=0;
float lastAngle=-1, totalAngle=0, encOrigin=0, peakError=0;
int encSign=0;
bool encGood=false, tracking=false;
String incoming;
float smm(){return sppr/mmRev;}
float pd(){return pppr/360;}
void disable(){pulses::stop();digitalWrite(pulses::SLIDE_EN,HIGH);digitalWrite(pulses::PRESS_EN,HIGH);tracking=false;}
void fail(const char* reason){disable();aborted=true;homed=false;Serial.printf("{\"event\":\"failure\",\"reason\":\"%s\"}\n",reason);}
void sampleEncoder(){
  if(millis()-encAt<2)return;
  encAt=millis();
  Wire.beginTransmission(0x36);Wire.write(0x0B);
  if(Wire.endTransmission(false)||Wire.requestFrom(uint8_t(0x36),size_t(1))!=1){encGood=false;return;}
  int status=Wire.read();
  if(!(status&0x20)||(status&0x18)){encGood=false;return;}
  Wire.beginTransmission(0x36);Wire.write(0x0C);
  if(Wire.endTransmission(false)||Wire.requestFrom(uint8_t(0x36),size_t(2))!=2){encGood=false;return;}
  int hi=Wire.read(),lo=Wire.read();float a=(((hi&15)<<8)|lo)*360.0f/4096;
  if(lastAngle>=0)totalAngle+=fmodf(a-lastAngle+540,360)-180;
  lastAngle=a;encGood=true;
  if(tracking&&encSign){
    float e=pulses::snapshot().press/pd()-encSign*(totalAngle-encOrigin);
    peakError=max(peakError,fabsf(e));
    if(!pulses::snapshot().running&&fabsf(e)>90)fail("settled press error over 90 degrees");
  }
}
void service(){
  sampleEncoder();
  if(tracking&&!encGood&&!aborted)fail("encoder or magnet unavailable");
  while(Serial.available()){
    char c=Serial.read();if(c=='\r')continue;
    if(c=='\n'){
      if(incoming=="PING")heartbeat=millis();
      else if(incoming=="STOP")fail("operator stop");
      // During a command only PING and STOP are accepted.
      incoming="";
    }else if(incoming.length()<180)incoming+=c;else fail("serial line too long");
  }
  if(millis()-heartbeat>4000&&!aborted)fail("terminal heartbeat lost");
  delay(1);
}
bool pauseFor(uint32_t ms){uint32_t at=millis();while(millis()-at<ms&&!aborted)service();return !aborted;}
float peakVelocity(const motion::CruisePlan& p){
  double peak=0;
  for(int i=0;i<p.count;i++){
    const auto& q=p.phases[i];double t=q.ticks*motion::TICK_US/1e6;
    double b=double(q.c[1])/motion::ONE,c=double(q.c[2])/motion::ONE,d=double(q.c[3])/motion::ONE;
    auto v=[&](double x){return fabs((b+2*c*x+3*d*x*x)/t);};
    peak=std::max(peak,std::max(v(0),v(1)));
    if(d!=0){double x=-c/(3*d);if(x>0&&x<1)peak=std::max(peak,v(x));}
  }return peak;
}
bool moveTo(float mm,float deg,float speed,float accel,bool slide,pulses::Trigger trigger=pulses::GUARD_HOME){
  if(aborted)return false;
  auto before=pulses::snapshot();int32_t s=lroundf(mm*smm()),p=lroundf(deg*pd());
  float units=slide?smm():pd(),hz=speed*units;
  if(hz>200000){fail("requested pulse rate exceeds 200000 Hz");return false;}
  float distance=slide?fabsf((s-before.slide)/smm()):fabsf((p-before.press)/pd());
  uint32_t start=millis();
  if(!pulses::startFast(s,p,hz,accel*units,ramp,sr,pr,trigger,slide)){fail("FastAccelStepper rejected movement");return false;}
  while(pulses::snapshot().running&&!aborted){
    service();
    if(tracking&&!encGood)fail("encoder or magnet unavailable");
    if(millis()-start>uint32_t((distance/speed+2*speed/accel+4*ramp/1000.0+5)*1000))fail("motion timeout");
  }
  auto end=pulses::snapshot();
  Serial.printf("{\"event\":\"move\",\"axis\":\"%s\",\"distance\":%.4f,\"requestedSpeed\":%.3f,\"requestedPulseHz\":%.1f,\"elapsedMs\":%lu}\n",slide?"slide":"press",distance,speed,hz,(unsigned long)(millis()-start));
  if(aborted)return false;
  if(trigger==pulses::GUARD_HOME&&end.triggered){fail("unexpected home switch");return false;}
  if((trigger==pulses::SWITCH_LOW||trigger==pulses::SWITCH_HIGH)&&!end.triggered){fail("home switch did not change within bounded travel");return false;}
  pulses::acknowledge();return true;
}
bool seek(){return moveTo(-travel-20,0,5,100,true,pulses::SWITCH_LOW);}
bool leave(){return moveTo(pulses::snapshot().slide/smm()+15,0,5,100,true,pulses::SWITCH_HIGH);}
bool referenceSlide(){
  digitalWrite(pulses::PRESS_EN,HIGH);digitalWrite(pulses::SLIDE_EN,LOW);
  if(digitalRead(pulses::HOME_PIN)==LOW&&!leave())return false;
  if(!seek())return false;
  auto pos=pulses::snapshot();pulses::setPosition(0,pos.press);
  float lo=1e9,hi=-1e9,sum=0;
  for(int i=0;i<5;i++){
    if(!leave()||!moveTo(10,0,10,100,true)||!seek())return false;
    float point=pulses::snapshot().slide/smm();lo=min(lo,point);hi=max(hi,point);sum+=point;
  }
  Serial.printf("{\"event\":\"reference\",\"switchRangeMm\":%.4f,\"switchMeanMm\":%.4f,\"thresholdMm\":%.4f}\n",hi-lo,sum/5,slideTol);
  if(hi-lo>slideTol/2){fail("home switch variation too large for threshold");return false;}
  // The final slow trigger is the round origin; subsequent checks use the same edge.
  pulses::setPosition(0,0);homed=true;
  return leave()&&moveTo(10,0,10,100,true);
}
bool pressReference(){
  digitalWrite(pulses::SLIDE_EN,HIGH);digitalWrite(pulses::PRESS_EN,LOW);homed=false;
  lastAngle=-1;totalAngle=0;encSign=0;tracking=false;
  if(!pauseFor(250)||!encGood){fail("encoder or magnet unavailable");return false;}
  float start=totalAngle;encOrigin=start;pulses::setPosition(0,0);
  if(!moveTo(0,20,60,300,false,pulses::NONE)||!pauseFor(200))return false;
  float delta=totalAngle-start;
  if(!encGood||fabsf(fabsf(delta)-20)>pressTol){fail("slow encoder direction probe failed");return false;}
  encSign=delta>0?1:-1;tracking=true;peakError=0;
  if(!moveTo(0,0,60,300,false,pulses::NONE)||!pauseFor(200))return false;
  if(fabsf(encSign*(totalAngle-encOrigin))>pressTol){fail("slow encoder return probe failed");return false;}
  return true;
}
void command(String line){
  aborted=false;heartbeat=millis();
  float a,b,c;int n;
  if(line=="STOP"){fail("operator stop");return;}
  if(line=="PING")return;
  if(line=="HELLO"){Serial.println("{\"event\":\"protocol\",\"name\":\"guitar-motor-diagnostic\",\"version\":1}");return;}
  if(line.startsWith("CONFIG ")){
    int x,y;float m,s,p,t,r,st,pt;
    if(sscanf(line.c_str(),"CONFIG %f %f %f %f %d %d %f %f %f",&m,&s,&p,&t,&x,&y,&r,&st,&pt)!=9||!isfinite(m+s+p+t+r+st+pt)||m<1||m>500||s<200||s>51200||p<200||p>51200||t<30||t>1000||(x!=0&&x!=1)||(y!=0&&y!=1)||r<20||r>250||st<.05||st>20||pt<.5||pt>15){fail("invalid configuration");return;}
    disable();mmRev=m;sppr=s;pppr=p;travel=t;sr=x;pr=y;ramp=r;slideTol=st;pressTol=pt;configured=true;homed=false;
    Serial.println("{\"event\":\"configured\",\"engine\":\"FastAccelStepper\",\"maxStepsPerSecondPerAxis\":200000}");return;
  }
  if(!configured){fail("configure first");return;}
  if(sscanf(line.c_str(),"TOL %f %f",&a,&b)==2){
    if(!isfinite(a+b)||a<.05||a>20||b<.5||b>15){fail("invalid tolerance");return;}
    disable();slideTol=a;pressTol=b;homed=false;
    Serial.printf("{\"event\":\"tolerances\",\"slideMm\":%.3f,\"pressDeg\":%.3f}\n",slideTol,pressTol);return;
  }
  if(line=="HOME"){
    if(referenceSlide()){Serial.println("{\"event\":\"ready\",\"mode\":\"slide\",\"holding\":true}");}return;
  }
  if(sscanf(line.c_str(),"SLIDE %f %f %f %d",&a,&b,&c,&n)==4){
    if(!homed||!isfinite(a+b+c)||a<1||a>5000||b<10||b>100000||c<20||c>travel-10||n<1||n>20){fail("invalid slide round or home required");return;}
    tracking=false;digitalWrite(pulses::PRESS_EN,HIGH);digitalWrite(pulses::SLIDE_EN,LOW);
    uint32_t start=millis();
    for(int i=0;i<n;i++)if(!moveTo(c,0,a,b,true)||!moveTo(10,0,a,b,true))return;
    if(!seek())return;
    float error=pulses::snapshot().slide/smm();
    Serial.printf("{\"event\":\"round\",\"axis\":\"slide\",\"pass\":%s,\"returnErrorMm\":%.4f,\"roundMs\":%lu}\n",fabsf(error)<=slideTol?"true":"false",error,(unsigned long)(millis()-start));
    if(fabsf(error)>slideTol){fail("slide return error exceeded threshold");return;}
    pulses::setPosition(0,0);
    if(!leave()||!moveTo(10,0,10,100,true))return;
    // Hold the reference position while the operator chooses the next round.
    return;
  }
  if(sscanf(line.c_str(),"PRESS %f %f %f %d",&a,&b,&c,&n)==4){
    if(!isfinite(a+b+c)||a<1||a>10000||b<10||b>200000||c<5||c>7200||n<1||n>30){fail("invalid press round");return;}
    if(!pressReference())return;
    peakError=0;uint32_t start=millis();float settledPeak=0;
    for(int i=0;i<n;i++){
      for(int k=0;k<2;k++){
        float target=k?0:c;
        if(!moveTo(0,target,a,b,false,pulses::NONE)||!pauseFor(200))return;
        float error=fabsf(pulses::snapshot().press/pd()-encSign*(totalAngle-encOrigin));settledPeak=max(settledPeak,error);
        if(error>pressTol){Serial.printf("{\"event\":\"round\",\"axis\":\"press\",\"pass\":false,\"settledErrorDeg\":%.4f,\"peakTrackingErrorDeg\":%.4f}\n",error,peakError);fail("settled press error exceeded threshold");return;}
      }
    }
    Serial.printf("{\"event\":\"round\",\"axis\":\"press\",\"pass\":true,\"maxSettledErrorDeg\":%.4f,\"peakTrackingErrorDeg\":%.4f,\"roundMs\":%lu}\n",settledPeak,peakError,(unsigned long)(millis()-start));
    tracking=false;return; // Keep the tested shaft held at its return position.
  }
  fail("unknown command");
}
void setup(){Serial.begin(115200);Wire.begin(21,22);Wire.setTimeOut(20);if(!pulses::begin()){Serial.println("{\"event\":\"failure\",\"reason\":\"timer initialization failed\"}");while(true)delay(1000);}heartbeat=millis();Serial.println("{\"event\":\"boot\",\"protocol\":1}");}
void loop(){
  sampleEncoder();
  while(Serial.available()){
    char c=Serial.read();if(c=='\r')continue;
    if(c=='\n'){String line=incoming;incoming="";if(line=="PING"){heartbeat=millis();continue;}command(line);Serial.println("{\"event\":\"done\"}");}
    else if(incoming.length()<180)incoming+=c;else {incoming="";fail("serial line too long");}
  }
  delay(1);
}

