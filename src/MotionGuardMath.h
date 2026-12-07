#pragma once
#include "MotionMath.h"
namespace guardmath {
using namespace motionmath;
inline constexpr float EnterDistance=.15f,ExitDistance=.19f;
inline unsigned ControlHand(unsigned weaponHand){return weaponHand<2?weaponHand:1;}
enum class Mode {Idle,Block,ParryReset,ParryPress,ParryWait};
struct Native {bool tapReady{true},parry{};};
struct Gesture {
 Mode mode{Mode::Idle};bool seeded{},close{},armed{},sawParry{};uint64_t sample{},entered{},resetAt{},pressedAt{},spentUntil{};Vec3 position{},anchor{},anchorHead{},pushForward{0,0,1};float speed{},distance{};
 void Reset(){*this={};}
 void Block(uint64_t now,Vec3 hand,Vec3 head,Vec3 forward){mode=Mode::Block;entered=now;anchor=hand;anchorHead=head;pushForward=Unit(forward);armed=false;}
 bool Update(bool valid,bool parryEnabled,uint64_t now,uint64_t stamp,Vec3 hand,Vec3 head,Quat headRotation,Native native={},float enter=EnterDistance,float exit=ExitDistance){
  if(!valid||!stamp||!Finite(hand)||!Finite(head)||!Valid(headRotation)){Reset();return false;}
  if(seeded&&(stamp<sample||stamp-sample>150)){Reset();return false;}
  Vec3 velocity{};bool fresh=seeded&&stamp>sample;
  if(fresh){auto delta=hand-position;float dt=float(stamp-sample)*.001f;if(Length(delta)>.5f){Reset();return false;}velocity=Scale(delta,1/dt);}
  distance=Length(hand-head);if(!std::isfinite(distance)||distance>2.f){Reset();return false;}
  enter=std::clamp(enter,.05f,.5f);exit=std::clamp(exit,enter,.6f);close=distance<=(close?exit:enter);
  if(!seeded){seeded=true;sample=stamp;position=hand;if(close)Block(now,hand,head,Rotate(headRotation,{0,0,1}));return close;}
  if(fresh){sample=stamp;position=hand;}
  speed=fresh?Dot(velocity,pushForward):0;
  if(mode==Mode::Idle){if(close)Block(now,hand,head,Rotate(headRotation,{0,0,1}));return close;}
  if(mode==Mode::Block){
   if(now>=spentUntil)armed=true;
   if(parryEnabled&&armed&&fresh&&!close){mode=Mode::ParryReset;resetAt=now;spentUntil=now+650;armed=false;sawParry=false;return false;}
   if(!close){mode=Mode::Idle;armed=false;return false;}return true;
  }
  if(mode==Mode::ParryReset){
   // A short held block may already parry on release. A long hold needs the
   // native exit to accept a fresh short press before the next release.
   if(native.parry){mode=Mode::ParryWait;sawParry=true;return false;}
   if(now>=resetAt&&now-resetAt>300){mode=Mode::ParryWait;return false;}
   if(now>=resetAt&&now-resetAt>=40&&native.tapReady){mode=Mode::ParryPress;pressedAt=now;return true;}
   return false;
  }
  if(mode==Mode::ParryPress){if(native.parry){mode=Mode::ParryWait;sawParry=true;return false;}if(now>=pressedAt&&now-pressedAt>=60){mode=Mode::ParryWait;return false;}return true;}
  sawParry|=native.parry;
  if(!native.parry&&native.tapReady&&now>=spentUntil){mode=Mode::Idle;if(close){Block(now,hand,head,Rotate(headRotation,{0,0,1}));return true;}}
  return false;
 }
 bool Active()const{return mode!=Mode::Idle;}
 bool SuppressMelee(uint64_t now)const{return Active()||now<spentUntil;}
};
}
