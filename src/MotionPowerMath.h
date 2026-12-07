#pragma once
#include "MotionMath.h"
#include <array>
#include <cstdint>
namespace meleepower {
using namespace motionmath;
constexpr float DefaultThreshold=2.f,MinimumThreshold=.6f,MaximumThreshold=20.f;
inline bool ValidThreshold(float value){return std::isfinite(value)&&value>=MinimumThreshold&&value<=MaximumThreshold;}
// Controller-space speed over at least40ms. A fixed25cm angular lever keeps
// a long weapon, an IK correction or a body turn from magnifying the input.
struct Signal {
 struct Sample{uint64_t time;Vec3 position;Quat rotation;};
 std::array<Sample,24> samples{};unsigned count{};float linear{},angular{};bool valid{};
 void Reset(){*this={};}
 float Strength(bool rotation=true)const{return linear+(rotation?.25f*angular:0);}
 bool Update(uint64_t now,Vec3 p,Quat q){
  if(!Finite(p)||!Valid(q)){Reset();return false;}q=Normalize(q);
  if(count&&(now<samples[count-1].time||now-samples[count-1].time>100))Reset();
  if(count&&now-samples[count-1].time<5)return false;
  if(count){auto& last=samples[count-1];float dot=std::abs(q.x*last.rotation.x+q.y*last.rotation.y+q.z*last.rotation.z+q.w*last.rotation.w);
   if(Length(p-last.position)>.65f||2*std::acos(std::clamp(dot,0.f,1.f))>2.f){Reset();return false;}}
  unsigned skip{};while(skip<count&&now-samples[skip].time>100)++skip;
  if(skip){for(unsigned i=skip;i<count;++i)samples[i-skip]=samples[i];count-=skip;}
  if(count==samples.size()){for(unsigned i=1;i<count;++i)samples[i-1]=samples[i];--count;}
  valid=false;linear=angular=0;
  for(unsigned i=count;i>0;--i){auto& sample=samples[i-1];auto elapsed=now-sample.time;if(elapsed<40)continue;if(elapsed>80)break;
   float seconds=float(elapsed)*.001f,dot=std::abs(q.x*sample.rotation.x+q.y*sample.rotation.y+q.z*sample.rotation.z+q.w*sample.rotation.w);
   linear=Length(p-sample.position)/seconds;angular=2*std::acos(std::clamp(dot,0.f,1.f))/seconds;valid=true;break;}
  samples[count++]={now,p,q};return true;
 }
};
// One threshold crossing buys at most one stroke, including misses and
// native payment refusals. It must fall below45% for100ms before rearming.
struct Stroke {
 bool ready{},active{};uint64_t lowSince{};bool low{};
 void Reset(){*this={};}
 bool Update(uint64_t now,bool valid,float strength,float threshold){
  if(!valid||!std::isfinite(strength)||strength<0||!std::isfinite(threshold)||threshold<=0){Reset();return false;}
  if(strength<threshold*.45f){active=false;if(!low){low=true;lowSince=now;}if(now>=lowSince&&now-lowSince>=100)ready=true;}
  else{low=false;lowSince=0;}
  if(ready&&strength>=threshold){ready=false;active=true;return true;}return false;
 }
};
struct Calibration {
 bool active{};uint64_t end{};std::array<Signal,2> signals{};std::array<float,2> peaks{};
 void Start(uint64_t now){*this={};active=true;end=now+5000;}
 void Cancel(){*this={};}
 bool Finished(uint64_t now)const{return active&&now>=end;}
 unsigned Seconds(uint64_t now)const{return active&&now<end?unsigned((end-now+999)/1000):0;}
 void Observe(unsigned hand,uint64_t time,Vec3 p,Quat q){if(!active||hand>=2)return;auto& signal=signals[hand];
  if(signal.Update(time,p,q)&&signal.valid){auto power=signal.Strength();if(ValidThreshold(power))peaks[hand]=std::max(peaks[hand],power);}}
};
}
