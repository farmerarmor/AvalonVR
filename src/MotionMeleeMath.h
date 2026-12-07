#pragma once
#include "MotionMath.h"
#include <cstdint>
#include <array>
namespace meleemath {
using namespace motionmath;
inline float Angle(Quat a,Quat b){float d=std::abs(a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w);return 2*std::acos(std::clamp(d,0.f,1.f));}
inline Quat Blend(Quat a,Quat b,float t){float d=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;if(d<0)b={-b.x,-b.y,-b.z,-b.w};return Normalize({a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t});}
inline Vec3 RotationStep(Quat a,Quat b){auto d=Normalize(Mul(b,Inv(a)));if(d.w<0)d={-d.x,-d.y,-d.z,-d.w};Vec3 axis{d.x,d.y,d.z};float n=Length(axis);return n>1e-7f?Scale(axis,2*std::atan2(n,std::max(d.w,0.f))/n):Vec3{};}
// Blade-tip speed can amplify a one-degree controller twitch into an attack.
// Require recent tracked hand travel, independently of weapon reach or IK.
struct Intent {
 struct Sample{uint64_t time{};Vec3 position{};Quat rotation{};};
 std::array<Sample,32> history{};unsigned count{};bool translation{},rotation{};
 void Reset(){count=0;translation=rotation=false;}
 void Update(uint64_t now,Vec3 p,Quat q){
  if(!Finite(p)||!Valid(q)){Reset();return;}q=Normalize(q);
  if(count&&(now<history[count-1].time||now-history[count-1].time>100))Reset();
  if(count&&now-history[count-1].time<5)return;
  unsigned skip{};while(skip<count&&now-history[skip].time>120)++skip;
  if(skip){for(unsigned i=skip;i<count;++i)history[i-skip]=history[i];count-=skip;}
  if(count==history.size()){for(unsigned i=1;i<count;++i)history[i-1]=history[i];--count;}
  translation=rotation=false;
  for(unsigned i=0;i<count;++i)if(now-history[i].time>=30){
   translation|=Length(p-history[i].position)>=.035f;
   rotation|=Angle(q,history[i].rotation)>=.18f;
  }
  history[count++]={now,p,q};
 }
 bool Allows(bool angular=true)const{return translation||(angular&&rotation);}
};
struct Box {Vec3 center{},half{};Quat rotation{};bool valid{};};
inline Box AuthoredBox(Vec3 center,Quat rotation,Vec3 size,Vec3 scale){
 Box b{};if(!Finite(center)||!Valid(rotation)||!Finite(size)||!Finite(scale))return b;
 Vec3 absolute{std::abs(scale.x),std::abs(scale.y),std::abs(scale.z)};
 if(size.x<.005f||size.y<.005f||size.z<.02f||size.x>.7f||size.y>.7f||size.z>2.f||absolute.x<.05f||absolute.y<.05f||absolute.z<.05f||absolute.x>4||absolute.y>4||absolute.z>4)return b;
 // colliderParent is the authored box center. ColliderPivot is a separate,
 // reversed helper offset by the entire native attack reach; never use it
 // as the origin of a short physical weapon box.
 b.center=center;b.rotation=Normalize(rotation);b.half={size.x*absolute.x*.5f,size.y*absolute.y*.5f,size.z*absolute.z*.5f};b.valid=true;return b;
}
struct Swing {
 bool seeded{},armed{},active{},spent{};uint64_t tick{},stableSince{},start{},slowSince{},cooldown{},clearSince{};
 Vec3 position{},epochPosition{},contactPosition{};Quat rotation{},epochRotation{},contactRotation{};float speed{};
 void Reset(){*this={};}
 // Eligibility follows tracked physical motion. It does not require a full
 // stop, and no timer or direction reversal renews a contacted weapon.
 bool Update(uint64_t now,Vec3 p,Quat q,float radius,float threshold=1.1f,bool motionAllowed=true,bool startAllowed=true){
  if(!Finite(p)||!Valid(q)||!std::isfinite(radius)||radius<0||radius>2){Reset();return false;}
  if(seeded&&now>=tick&&now-tick<5)return false;
  if(!seeded||now<tick||now-tick>100){Reset();seeded=true;tick=stableSince=now;position=epochPosition=p;rotation=epochRotation=q;return false;}
  float dt=float(now-tick)*.001f,translation=Length(p-position),angle=Angle(q,rotation);
  if(translation>.65f||angle>2.f){Reset();return false;}
  speed=translation/dt+angle*radius/dt;position=p;rotation=q;tick=now;
  armed=!spent&&now-stableSince>=150&&now>=cooldown;
  if(active){if(speed<.35f||!motionAllowed){if(!slowSince)slowSince=now;}else slowSince=0;if(slowSince&&now-slowSince>=65){active=false;slowSince=0;epochPosition=p;epochRotation=q;}}
  float excursion=Length(p-epochPosition)+Angle(q,epochRotation)*radius;
  if(startAllowed&&motionAllowed&&!active&&armed&&speed>=threshold&&excursion>=.035f){active=true;armed=false;start=now;slowSince=0;return true;}
  return false;
 }
 void Contact(uint64_t now){spent=true;active=armed=false;clearSince=slowSince=0;cooldown=now+350;contactPosition=position;contactRotation=rotation;}
 void ObserveOverlap(bool touching,uint64_t now,float radius){
  if(!spent)return;if(touching){clearSince=0;return;}if(!clearSince)clearSince=now;
  float withdrawal=Length(position-contactPosition)+Angle(rotation,contactRotation)*radius;
  if(now>=cooldown&&now-clearSince>=120&&withdrawal>=.06f){spent=false;clearSince=0;epochPosition=position;epochRotation=rotation;armed=true;}
 }
};
}
