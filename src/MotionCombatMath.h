#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>
namespace combatmath {
struct ChargeRelease {
 bool consumed{},waitNeutral{},waitPress{},physicalHeld{};
 void Cancel(bool triggerHeld){waitNeutral=waitNeutral||consumed||physicalHeld||triggerHeld;consumed=false;if(waitNeutral)waitPress=false;}
 float Update(bool valid,float raw,bool nativeCharging,bool swing,bool trustedSample=true){
  if(!std::isfinite(raw)){raw=0;trustedSample=false;}raw=std::clamp(raw,0.f,1.f);
  // An untracked hand is zero-filled by the input sampler. That zero is
  // not a physical release. XInput is neutralized during the gap, so latch
  // even a held charge whose swing was occluded before power detection.
  if(!trustedSample){if(valid&&physicalHeld){consumed=true;waitNeutral=waitPress=false;}return 0;}
  if(raw>=.55f)physicalHeld=true;else if(raw<=.05f)physicalHeld=false;
  // Keep the entire analog release at zero. Returning even .14 after
  // consuming the swing exceeds XInput's 30/255 trigger threshold and can
  // create a second press/release. Require neutral, then a fresh squeeze.
  if(waitNeutral||consumed){if(raw<=.05f){consumed=waitNeutral=false;waitPress=true;}return 0;}
  if(waitPress){if(raw<.55f)return 0;waitPress=false;}
  if(!valid)return raw;
  if(raw>=.55f&&nativeCharging&&swing){consumed=true;return 0;}
  return raw;
 }
};

inline int WeaponHand(bool main,bool off,bool sharedTwoHandedItem=false){return main||sharedTwoHandedItem?1:off?0:-1;}
// Dedicated shields retain free physical bashes. A melee weapon must start
// from its near-head native block, preserving ordinary physical attacks.
struct BashOrigin {
 bool armed{},left{};uint64_t exitedAt{};
 void Reset(){*this={};}
 bool Allowed(bool valid,bool shield,bool nativeBlocking,bool close,bool outside,uint64_t now){
  if(!valid){Reset();return false;}if(shield){Reset();return true;}
  if(nativeBlocking&&close){armed=true;left=false;exitedAt=0;}
  if(!armed)return false;
  if(outside){if(!left){left=true;exitedAt=now;}if(now<exitedAt||now-exitedAt>250){Reset();return false;}}
  return true;
 }
};
enum class BashPhase {Idle,Prime,Press,Settle,Cooldown};
struct ShieldIntent {
 uint64_t until{};
 bool Update(bool valid,bool crossing,bool outside,bool canStart,uint64_t now){if(!valid){until=0;return false;}if(crossing)until=now+120;
  if(until&&now>until)until=0;if(until&&outside&&canStart){until=0;return true;}return false;}
};
struct BashOutput {bool block{},attack{};};
struct ShieldBash {
 BashPhase phase{BashPhase::Idle};uint64_t since{};
 void Reset(){*this={};}
 bool Busy()const{return phase==BashPhase::Prime||phase==BashPhase::Press||phase==BashPhase::Settle;}
 BashOutput Update(bool valid,bool request,bool blockReady,uint64_t now){
  if(!valid){Reset();return {};}
  if(phase==BashPhase::Idle&&request){phase=blockReady?BashPhase::Press:BashPhase::Prime;since=now;}
  if(phase==BashPhase::Prime){if(now<since||now-since>=600){phase=BashPhase::Cooldown;since=now;return {};}
   if(now-since>=50&&blockReady){phase=BashPhase::Press;since=now;}else return {true,false};}
  if(phase==BashPhase::Press){if(now>=since&&now-since>=60){phase=BashPhase::Settle;since=now;}else return {true,true};}
  if(phase==BashPhase::Settle){if(now>=since&&now-since>=100){phase=BashPhase::Cooldown;since=now;}else return {true,false};}
  if(phase==BashPhase::Cooldown&&now>=since&&now-since>=350){phase=BashPhase::Idle;since=now;}
  return {};
 }
};
}
