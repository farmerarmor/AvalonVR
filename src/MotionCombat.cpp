#include "MotionCombat.h"
#include "MotionCombatMath.h"
#include "MotionPowerMath.h"
#include "MotionControls.h"
#include "MotionMelee.h"
#include "MotionGuard.h"
#include "MotionGrip.h"
#include "Il2Cpp.h"
#include <MinHook.h>
namespace motioncombat {namespace {
using namespace motionmath;
meleepower::Signal signals[2];meleepower::Stroke strokes[2];combatmath::ChargeRelease charge;combatmath::ShieldBash bash;combatmath::ShieldIntent shieldIntent;combatmath::BashOrigin bashOrigin;float blockEnter=.15f,blockExit=.19f;int bashHand=-1;
void* heroGetter{};void* exists{};void* waitParentField{};void* chargeHero{};uint64_t chargingAt{},configAt{},quietUntil{},bashRequests{},heavyReleases{},trackingCuts{},declined{},lastSample{};
void* heroSeen{};void* mainSeen{};void* offSeen{};void* mainItemSeen{};void* offItemSeen{};
bool installed{},bashEnabled{},heavyEnabled{},physicalEnabled{};float normalized[2]{};bool crossing[2]{};
void(*waitOriginal)(void*,float,void*);
bool Flag(void* object,const char* method){return il::Value<bool>(il::Call(object,method));}
bool Alive(void* object){void* a[]={object};return object&&il::Value<bool>(il::Invoke(exists,nullptr,a));}
void Wait(void* self,float dt,void* method){waitOriginal(self,dt,method);if(!motioncontrols::OnGameThread())return;auto hero=il::Call(self,"get_Hero");if(hero!=il::Invoke(heroGetter))return;void* machine{};il::field_get_value(self,waitParentField,&machine);
 if(machine&&il::Call(machine,"get_CurrentAnimatorState")==self){chargeHero=hero;chargingAt=GetTickCount64();}else if(chargeHero==hero){chargeHero=nullptr;chargingAt=0;}}
void ClearPower(){for(auto& signal:signals)signal.Reset();for(auto& stroke:strokes)stroke.Reset();shieldIntent={};bashOrigin.Reset();lastSample=0;crossing[0]=crossing[1]=false;normalized[0]=normalized[1]=0;}
void Cancel(bool triggerHeld){ClearPower();charge.Cancel(triggerHeld);bash.Reset();chargeHero=nullptr;chargingAt=0;}
}
bool Install(){auto cls=il::Class("Awaken.TG.Main.Animations.FSM.Heroes.States.Melee","HeavyAttackWait");auto method=il::Find(cls,"OnUpdate",1);auto pointer=method?((il::Method*)method)->pointer:nullptr;auto module=GetModuleHandleW(L"GameAssembly.dll");heroGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_Current",0);exists=il::Find("UnityEngine","Object","op_Implicit",1);
 for(auto c=cls;c&&!waitParentField;c=il::class_get_parent(c))waitParentField=il::class_get_field_from_name(c,"_castedParentModel");
 bool valid=heroGetter&&exists&&pointer&&waitParentField&&il::field_get_offset(waitParentField)==144&&(uintptr_t)pointer-(uintptr_t)module==0x727a2b0&&il::method_get_param_count(method)==1&&!strcmp(il::type_get_name(il::method_get_param(method,0)),"System.Single");
 if(valid){auto created=MH_CreateHook(pointer,&Wait,(void**)&waitOriginal);installed=created==MH_OK&&MH_EnableHook(pointer)==MH_OK;}
 Log("Motion combat native heavy-wait observer ready=%d; native blocking-weapon selection and block/attack input for bash",installed);return installed;}
void GripChanged(){ClearPower();quietUntil=GetTickCount64()+250;}
bool Bashing(){return bash.Busy();}
Input Update(bool gameplay,const motioninput::State& input){Input output{input.hands[1].trigger};auto now=GetTickCount64();if(now>=configAt){configAt=now+1000;auto ini=modulePath.parent_path()/L"AvalonVR.ini";
 bashEnabled=GetPrivateProfileIntW(L"MotionControls",L"PhysicalShieldBash",1,ini.c_str())!=0;heavyEnabled=GetPrivateProfileIntW(L"MotionControls",L"SwingReleaseHeavy",1,ini.c_str())!=0;physicalEnabled=GetPrivateProfileIntW(L"MotionControls",L"PhysicalMelee",1,ini.c_str())!=0;
 blockEnter=std::clamp(GetPrivateProfileIntW(L"MotionControls",L"BlockEnterCm",15,ini.c_str()),5u,50u)*.01f;blockExit=std::clamp(GetPrivateProfileIntW(L"MotionControls",L"BlockExitCm",19,ini.c_str())*.01f,blockEnter,.6f);}
 bool trustedTrigger=input.focused&&input.hands[1].tracked&&input.time>0&&now>=input.sampleTick&&now-input.sampleTick<=100;
 bool valid=heroGetter&&exists&&physicalEnabled&&gameplay&&!motioncontrols::CalibrationBlocksInput()&&input.focused&&input.headTracked&&input.time>0&&now-input.sampleTick<=100;
 auto hero=valid?il::Invoke(heroGetter):nullptr;if(!hero||!Flag(hero,"get_IsAlive")||Flag(hero,"get_IsInInteractAnimation")||Flag(hero,"get_IsInToolAnimation")){Cancel(input.hands[1].trigger>.15f);if(physicalEnabled&&gameplay)output.rightTrigger=charge.Update(false,input.hands[1].trigger,false,false,trustedTrigger);return output;}
 auto main=il::Call(hero,"get_MainHandWeapon"),off=il::Call(hero,"get_OffHandWeapon"),mainItem=il::Call(main,"get_Item"),offItem=il::Call(off,"get_Item");
 if(hero!=heroSeen||main!=mainSeen||off!=offSeen||mainItem!=mainItemSeen||offItem!=offItemSeen){Cancel(input.hands[1].trigger>.15f);quietUntil=now+250;heroSeen=hero;mainSeen=main;offSeen=off;mainItemSeen=mainItem;offItemSeen=offItem;}
 bool melee=Alive(main)&&mainItem&&Flag(mainItem,"get_IsMelee")&&!Flag(mainItem,"get_IsShield")&&!Flag(main,"get_IsHidden");
 bool quiet=now<quietUntil;if(quiet)ClearPower();crossing[0]=crossing[1]=false;
 uint64_t stamp=uint64_t(input.time/1000000);if(stamp!=lastSample){lastSample=stamp;
  for(unsigned hand=0;hand<2;++hand){if(!input.hands[hand].tracked){signals[hand].Reset();strokes[hand].Reset();continue;}auto p=input.hands[hand].grip.position;auto q=input.hands[hand].grip.orientation;
   signals[hand].Update(stamp,XRPosition({p.x,p.y,p.z}),XRRotation({q.x,q.y,q.z,q.w}));normalized[hand]=signals[hand].Strength()/motionmelee::PowerThreshold(hand);}
  if(motiongrip::SupportHeld()&&signals[0].valid)normalized[1]=std::max(normalized[1],signals[0].Strength(false)/motionmelee::PowerThreshold(0));
  for(unsigned hand=0;hand<2;++hand)crossing[hand]=strokes[hand].Update(stamp,!quiet&&signals[hand].valid,normalized[hand],1.f);
 }
 bool charging=heavyEnabled&&melee&&input.hands[1].tracked&&chargeHero==hero&&chargingAt&&now>=chargingAt&&now-chargingAt<=100;
 bool wasConsumed=charge.consumed;output.rightTrigger=charge.Update(installed&&heavyEnabled&&melee,input.hands[1].trigger,charging,crossing[1],trustedTrigger);
 if(!wasConsumed&&charge.consumed){if(trustedTrigger){++heavyReleases;Log("Motion charged melee release power=%.3f native=HeavyAttackWait; trigger suppressed until tracked physical release",normalized[1]);}else{++trackingCuts;Log("Motion held melee trigger latched across controller tracking gap; tracked physical release required");}}
 auto target=motionguard::NativeBashTarget(hero);bashHand=target.hand;
 bool bashValid=bashEnabled&&target.hand>=0&&input.hands[target.hand].tracked&&input.hands[1].trigger<=.15f;
 float distance=0;if(bashValid){auto p=input.hands[target.hand].grip.position,h=input.head.position;distance=Length({p.x-h.x,p.y-h.y,p.z-h.z});}
 bool origin=bashOrigin.Allowed(bashValid,target.shield,Flag(hero,"get_IsBlocking"),distance<=blockEnter,distance>blockExit,now);
 bool request=shieldIntent.Update(origin,bashValid&&crossing[target.hand],distance>blockExit,bash.phase==combatmath::BashPhase::Idle&&!charging&&!Flag(hero,"get_IsAnimatorInAttackState"),now);
 if(request&&bash.phase==combatmath::BashPhase::Idle){bashOrigin.Reset();++bashRequests;Log("Motion native bash request hand=%d shield=%d power=%.3f nativeBlocking=%d",target.hand,target.shield,normalized[target.hand],Flag(hero,"get_IsBlocking"));}
 auto before=bash.phase;auto action=bash.Update(bashValid,request,motionguard::NativeBashReady(hero),now);output.block=action.block;output.attack=action.attack;
 if(before!=bash.phase){Log("Motion native bash phase=%u hand=%d nativeReady=%d",unsigned(bash.phase),bashHand,motionguard::NativeBashReady(hero));if(before==combatmath::BashPhase::Prime&&bash.phase==combatmath::BashPhase::Cooldown)++declined;}
 return output;
}
void Report(){Log("Motion combat heavyObserver=%d nativeBash=%d bashHand=%d swingRelease=%d phase=%u normalized=%.3f/%.3f heavyConsumed=%d waitNeutral=%d waitPress=%d physicalHeld=%d heavyReleases=%llu trackingCuts=%llu bashRequests=%llu bashDeclined=%llu",installed,bashEnabled,bashHand,heavyEnabled,unsigned(bash.phase),normalized[0],normalized[1],charge.consumed,charge.waitNeutral,charge.waitPress,charge.physicalHeld,heavyReleases,trackingCuts,bashRequests,declined);heavyReleases=trackingCuts=bashRequests=declined=0;}
}
