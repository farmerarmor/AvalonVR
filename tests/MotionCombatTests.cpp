#include "MotionCombatMath.h"
#include "MotionGuardMath.h"
#include "VRStatusState.h"
#include <cassert>
#include <string>
int main(){using namespace combatmath;
 ChargeRelease heavy;assert(heavy.Update(true,1,false,true)==1&&!heavy.consumed);assert(heavy.Update(true,1,true,false)==1);
 assert(heavy.Update(true,1,true,true)==0&&heavy.consumed);
 for(unsigned i=0;i<200;++i)assert(heavy.Update(true,1,i%2,i%3==0)==0&&heavy.consumed);
 assert(heavy.Update(true,0,false,false)==0&&!heavy.consumed);assert(heavy.Update(true,.8f,false,false)==.8f);assert(heavy.Update(true,.8f,true,true)==0);
 // Drain a consumed analog hold even if the option changes; no partially
 // released trigger may create a second native press/release.
 assert(heavy.Update(false,1,true,true)==0&&heavy.consumed);heavy.Cancel(true);assert(heavy.Update(true,1,true,true)==0&&!heavy.consumed&&heavy.waitNeutral);
 heavy.Update(true,0,false,false);assert(heavy.Update(true,1,true,true)==0&&heavy.consumed);assert(heavy.Update(true,NAN,true,true)==0&&heavy.consumed);heavy.Update(true,0,false,false);assert(!heavy.consumed);
 for(float nativeThreshold:{.01f,30.f/255.f,.2f,.5f}){
  ChargeRelease release;bool held{};unsigned presses{},releases{};
  auto poll=[&](float raw,bool swing=false){float output=release.Update(true,raw,true,swing);bool next=std::lround(output*255)>std::lround(nativeThreshold*255);presses+=next&&!held;releases+=held&&!next;held=next;return output;};
  poll(0);poll(1);poll(1,true);
  for(float raw:{1.f,.8f,.55f,.3f,.16f,.149f,.14f,.151f,.12f,.09f,.04f,0.f,.06f,.14f,.3f,.54f,0.f})assert(poll(raw)==0);
  assert(presses==1&&releases==1&&!held);poll(.8f);poll(0);assert(presses==2&&releases==2);
 }
 ChargeRelease cancelled;cancelled.Update(true,1,true,true);cancelled.Cancel(true);for(float raw:{1.f,.14f,.04f,0.f,.2f})assert(cancelled.Update(true,raw,false,false)==0);assert(cancelled.Update(true,.8f,false,false)==.8f);
 ChargeRelease disabled;assert(disabled.Update(false,.8f,false,false)==.8f&&disabled.Update(false,0,false,false)==0);
 // A zero-filled tracking dropout is not a physical trigger release.
 // This reproduces the live fast-swing/held-trigger double attack: both
 // an already detected swing and a swing occluded before detection.
 for(bool detectedSwing:{false,true}){
  ChargeRelease gap;assert(gap.Update(true,1,true,false)==1);
  if(detectedSwing)assert(gap.Update(true,1,true,true)==0);
  for(unsigned i=0;i<180;++i)assert(gap.Update(true,0,false,false,false)==0&&gap.consumed&&gap.physicalHeld);
  for(unsigned i=0;i<300;++i)assert(gap.Update(true,1,true,false)==0&&gap.consumed);
  assert(gap.Update(true,0,false,false)==0&&!gap.consumed&&!gap.physicalHeld&&gap.waitPress);
  assert(gap.Update(true,.14f,false,false)==0);assert(gap.Update(true,1,false,false)==1);
 }
 ChargeRelease context;context.Update(true,1,true,false);context.Cancel(false);assert(context.waitNeutral);assert(context.Update(false,0,false,false,false)==0&&context.waitNeutral);assert(context.Update(true,1,true,false)==0);context.Update(true,0,false,false);assert(context.Update(true,1,false,false)==1);
 // Invalid analog samples cannot acknowledge a release either.
 ChargeRelease invalid;invalid.Update(true,1,true,true);assert(invalid.Update(true,NAN,false,false)==0&&invalid.consumed);assert(invalid.Update(true,1,false,false)==0);
 // Two-handed items may match both native hand slots; main is right.
 assert(WeaponHand(true,false)==1&&WeaponHand(false,true)==0&&WeaponHand(true,true)==1&&WeaponHand(false,false)==-1&&WeaponHand(false,true,true)==1);
 BashOrigin origin;assert(!origin.Allowed(true,false,false,false,true,1000));assert(!origin.Allowed(true,false,false,true,false,1010));
 assert(origin.Allowed(true,false,true,true,false,1020));assert(origin.Allowed(true,false,false,false,true,1040));assert(origin.Allowed(true,false,false,false,true,1290));assert(!origin.Allowed(true,false,false,false,true,1291));
 assert(origin.Allowed(true,true,false,false,true,1300));assert(!origin.Allowed(false,true,true,true,false,1310));
 assert(!origin.Allowed(true,false,false,false,true,1320));assert(origin.Allowed(true,false,true,true,false,1330));origin.Reset();assert(!origin.Allowed(true,false,true,false,true,1340));
 ShieldIntent candidate;assert(!candidate.Update(true,true,false,true,1000));assert(candidate.Update(true,false,true,true,1100));assert(!candidate.Update(true,false,true,true,1110));
 assert(!candidate.Update(true,true,false,true,1200));assert(!candidate.Update(true,false,true,true,1321));candidate.Update(true,true,false,true,1400);assert(!candidate.Update(false,false,true,true,1410));assert(!candidate.Update(true,false,true,true,1420));
 ShieldBash bash;auto out=bash.Update(true,true,true,1000);assert(out.block&&out.attack&&bash.Busy());
 out=bash.Update(true,false,true,1059);assert(out.block&&out.attack);out=bash.Update(true,false,true,1060);assert(out.block&&!out.attack);
 out=bash.Update(true,true,true,1159);assert(out.block&&!out.attack);out=bash.Update(true,true,true,1160);assert(!out.block&&!out.attack&&!bash.Busy());
 for(uint64_t t=1170;t<1510;t+=10){out=bash.Update(true,true,true,t);assert(!out.block&&!out.attack);}bash.Update(true,false,true,1510);assert(bash.phase==BashPhase::Idle);
 out=bash.Update(true,true,false,1820);assert(out.block&&!out.attack&&bash.phase==BashPhase::Prime);out=bash.Update(true,false,true,1869);assert(out.block&&!out.attack);
 out=bash.Update(true,false,true,1870);assert(out.block&&out.attack&&bash.phase==BashPhase::Press);out=bash.Update(false,false,true,1880);assert(!out.block&&!out.attack&&!bash.Busy());
 // Never inject attack while the native block cannot accept it, including
 // a native parry still running. A bounded timeout releases the prime.
 ShieldBash unavailable;unsigned attacks{};for(uint64_t t=1000;t<=1700;t+=10){auto result=unavailable.Update(true,t==1000,false,t);attacks+=result.attack;}assert(!attacks&&!unavailable.Busy());
 using namespace guardmath;assert(ControlHand(0)==0&&ControlHand(1)==1&&ControlHand(2)==1);
 for(float sign:{-1.f,1.f}){Gesture gesture;assert(gesture.Update(true,true,1000,1000,{sign*.05f,.05f,.1f},{},{},{}));
  assert(!gesture.Update(true,true,1020,1020,{sign*.2f,.05f,.1f},{},{},{})&&gesture.mode==Mode::ParryReset);}
 vrstatus::StatusState label;label.guard=vrstatus::GuardStatus::Block;label.guardHand=0;assert(std::string(label.Selected(1000)).find("Left controller")!=std::string::npos);label.guardHand=1;assert(std::string(label.Selected(1000)).find("Right controller")!=std::string::npos);
 label.guard=vrstatus::GuardStatus::Parry;label.guardHand=0;assert(std::string(label.Selected(1000)).find("Left hand")!=std::string::npos);
}
