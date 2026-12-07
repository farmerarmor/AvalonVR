#pragma once
#include "MotionMath.h"
#include <cstdint>
namespace motioncal {
struct Pose {Vec3 position{};Quat rotation{};};
inline Pose Apply(Pose controller,Pose offset){return {controller.position+Rotate(controller.rotation,offset.position),motionmath::Normalize(Mul(controller.rotation,offset.rotation))};}
inline bool Offset(Pose controller,Pose frozen,Pose& output){if(!motionmath::Finite(controller.position)||!motionmath::Finite(frozen.position)||!motionmath::Valid(controller.rotation)||!motionmath::Valid(frozen.rotation))return false;Pose next{Rotate(Inv(controller.rotation),frozen.position-controller.position),motionmath::Normalize(Mul(Inv(controller.rotation),frozen.rotation))};if(!motionmath::Finite(next.position)||motionmath::Length(next.position)>.75f||!motionmath::Valid(next.rotation))return false;output=next;return true;}
enum class Phase {Idle,Arming,Active,Blocked};
enum class Event {None,Start,Save,Tap,Cancel};
// Only a menu action arms this session. The confirm press must be fully
// released before a new chosen button can freeze the hand; releasing that
// same button saves, even if a different button is still held.
struct GuidedHold {
 enum class State {Off,Neutral,Ready,Active};State state{State::Off};uint32_t button{};
 void Arm(){state=State::Neutral;button=0;}
 bool Pending()const{return state!=State::Off;}
 bool Active()const{return state==State::Active;}
 void Cancel(){state=State::Off;button=0;}
 Event Update(uint32_t buttons,bool valid){
  if(!Pending())return Event::None;if(!valid){Cancel();return Event::Cancel;}
  if(state==State::Neutral){if(!buttons)state=State::Ready;return Event::None;}
  if(state==State::Ready){if(buttons){button=buttons&(~buttons+1);state=State::Active;return Event::Start;}return Event::None;}
  if(!(buttons&button)){Cancel();return Event::Save;}return Event::None;
 }
};
inline bool ChordHeld(bool click,float grip,float trigger,bool engaged=false){
 float threshold=engaged?.35f:.65f;
 return click&&std::isfinite(grip)&&std::isfinite(trigger)&&grip>=threshold&&trigger>=threshold;
}
struct Hold {
 Phase phase{Phase::Idle};uint64_t since{};
 Event Update(bool held,bool valid,uint64_t now){
  if(!valid){bool active=phase==Phase::Active;phase=held?Phase::Blocked:Phase::Idle;return active?Event::Cancel:Event::None;}
  if(phase==Phase::Blocked){if(!held)phase=Phase::Idle;return Event::None;}
  if(phase==Phase::Idle){if(held){phase=Phase::Arming;since=now;}return Event::None;}
  if(phase==Phase::Arming){if(!held){phase=Phase::Idle;return Event::Tap;}if(now>=since&&now-since>=3000){phase=Phase::Active;return Event::Start;}return Event::None;}
  if(!held){phase=Phase::Idle;return Event::Save;}return Event::None;
 }
 void Cancel(bool held){phase=held?Phase::Blocked:Phase::Idle;}
 bool Active()const{return phase==Phase::Active;}
};
}
