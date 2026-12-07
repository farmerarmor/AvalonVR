#include "MotionGuard.h"
#include "MotionGuardMath.h"
#include "MotionControls.h"
#include "MotionInput.h"
#include "Il2Cpp.h"
#include "VRStatus.h"
#include "MotionCombat.h"
#include "MotionCombatMath.h"
#include <MinHook.h>
namespace motionguard {namespace {
using namespace motionmath;
guardmath::Gesture gesture;void* heroGetter{};void* blockingWeapon{};void* exists{};void* weaponSeen{};uintptr_t weaponRoot{};unsigned blockingHand{},controlHand=1;bool shieldGuard{};
void* parentField{};void* stateField{};void* machineSeen{};void* machineHero{};uintptr_t machineRoot{};const char* nativeState="unknown";
bool available{},enabled{},parryEnabled{};float blockEnter=.15f,blockExit=.19f;uint64_t configAt{},blocks{},parries{},nativeStarts{},nativeParries{};const char* gate="startup";
void(*startOriginal)(void*,float,void*);void(*parryOriginal)(void*,float,void*);
template<class T>T Field(void* o,const char* name){T r{};for(auto c=o?((il::Object*)o)->klass:nullptr;c;c=il::class_get_parent(c))if(auto f=il::class_get_field_from_name(c,name)){il::field_get_value(o,f,&r);break;}return r;}
void* FindField(void* c,const char* name){for(;c;c=il::class_get_parent(c))if(auto f=il::class_get_field_from_name(c,name))return f;return nullptr;}
bool Alive(void* o){void* args[]={o};return o&&il::Value<bool>(il::Invoke(exists,nullptr,args));}
bool IsA(void* o,const char* name){for(auto c=o?((il::Object*)o)->klass:nullptr;c;c=il::class_get_parent(c))if(!strcmp(il::class_get_name(c),name))return true;return false;}
bool Flag(void* o,const char* name){return il::Value<bool>(il::Call(o,name));}
void ForgetMachine(){if(machineRoot)il::gchandle_free(machineRoot);machineRoot=0;machineSeen=machineHero=nullptr;nativeState="unknown";}
void Entry(void* self,bool parry){auto hero=il::Call(self,"get_Hero");if(hero&&hero==il::Invoke(heroGetter)){
 if(parry)++nativeParries;else ++nativeStarts;
 void* machine{};if(parentField)il::field_get_value(self,parentField,&machine);
 if(machine&&machine!=machineSeen){ForgetMachine();machineSeen=machine;machineHero=hero;machineRoot=il::gchandle_new(machine,false);}
 Log("Motion guard native state=%s physicalMode=%u",parry?"BlockParry":"BlockStart",unsigned(gesture.mode));
}}
void Start(void* self,float dt,void* method){startOriginal(self,dt,method);Entry(self,false);}
void Parry(void* self,float dt,void* method){parryOriginal(self,dt,method);Entry(self,true);}
guardmath::Native NativeState(void* hero){
 if(!machineSeen||machineHero!=hero||Field<bool>(machineSeen,"<WasDiscarded>k__BackingField"))return {false,false};
 void* state{};il::field_get_value(machineSeen,stateField,&state);if(!state)return {false,false};
 nativeState=il::class_get_name(((il::Object*)state)->klass);
 bool parry=!strcmp(nativeState,"BlockParry");
 if(!strcmp(nativeState,"BlockExit"))return {Flag(state,"get_CanPerformNewAction"),false};
 return {strncmp(nativeState,"Block",5)!=0,parry};
}
bool Decline(const char* reason){gate=reason;gesture.Reset();vrstatus::Guard(false);if(weaponRoot)il::gchandle_free(weaponRoot);weaponRoot=0;weaponSeen=nullptr;shieldGuard=false;
 if(strcmp(reason,"manual-input")&&strcmp(reason,"native-action"))ForgetMachine();return false;}
}
bool Install(){
 auto mod=GetModuleHandleW(L"GameAssembly.dll");heroGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_Current",0);exists=il::Find("UnityEngine","Object","op_Implicit",1);
 blockingWeapon=il::Find("Awaken.TG.Main.Heroes.Combat","HeroBlock","GetBlockingWeapon",1);
 auto ret=(void*(*)(void*))GetProcAddress(mod,"il2cpp_method_get_return_type");auto type=(void*(*)(void*))GetProcAddress(mod,"il2cpp_field_get_type");auto flags=(uint32_t(*)(void*,uint32_t*))GetProcAddress(mod,"il2cpp_method_get_flags");uint32_t implementation{};
 auto at=[&](void* m,uintptr_t r){return m&&(uintptr_t)((il::Method*)m)->pointer-(uintptr_t)mod==r;};
 auto start=il::Class("Awaken.TG.Main.Animations.FSM.Heroes.States.Block","BlockStart");auto fsm=il::Class("Awaken.TG.Main.Animations.FSM.Heroes.Base","HeroAnimatorSubstateMachine");
 parentField=FindField(start,"_castedParentModel");stateField=FindField(fsm,"<CurrentAnimatorState>k__BackingField");
 available=heroGetter&&exists&&ret&&type&&flags&&at(blockingWeapon,0x76c1d80)&&(flags(blockingWeapon,&implementation)&0x10)&&
  !strcmp(il::type_get_name(ret(blockingWeapon)),"Awaken.TG.Main.Heroes.Combat.CharacterHandBase")&&
  !strcmp(il::type_get_name(il::method_get_param(blockingWeapon,0)),"Awaken.TG.Main.Heroes.Hero")&&
  parentField&&stateField&&il::field_get_offset(parentField)==144&&il::field_get_offset(stateField)==248&&
  !strcmp(il::type_get_name(type(parentField)),"Awaken.TG.Main.Animations.FSM.Heroes.Base.HeroAnimatorSubstateMachine")&&
  !strcmp(il::type_get_name(type(stateField)),"Awaken.TG.Main.Animations.FSM.Heroes.Base.HeroAnimatorState");
 auto hook=[&](const char* cls,uintptr_t r,const uint8_t* bytes,size_t length,void* replacement,void** original){auto m=il::Find("Awaken.TG.Main.Animations.FSM.Heroes.States.Block",cls,"AfterEnter",1);auto p=m?((il::Method*)m)->pointer:nullptr;if(!available||!at(m,r)||memcmp(p,bytes,length)||strcmp(il::type_get_name(il::method_get_param(m,0)),"System.Single"))return false;auto c=MH_CreateHook(p,replacement,original);auto e=c==MH_OK?MH_EnableHook(p):MH_ERROR_NOT_CREATED;return c==MH_OK&&e==MH_OK;};
 const uint8_t s[]={0x40,0x53,0x48,0x83,0xec,0x20,0x80,0x3d,0x8f,0xb2,0x0e,0x05,0};const uint8_t p[]={0x40,0x57,0x48,0x83,0xec,0x40,0x80,0x3d,0x49,0xc3,0x0e,0x05,0};
 bool observe=hook("BlockStart",0x728ab30,s,sizeof(s),(void*)&Start,(void**)&startOriginal)&&hook("BlockParry",0x7289a70,p,sizeof(p),(void*)&Parry,(void**)&parryOriginal);available=available&&observe;
 Log("Physical guard ready=%d nativeObservers=%d; native blocking-weapon controller near headset; parry on leaving block area",available,observe);return available;
}
void Reset(){gesture.Reset();vrstatus::Guard(false);if(weaponRoot)il::gchandle_free(weaponRoot);weaponRoot=0;weaponSeen=nullptr;shieldGuard=false;ForgetMachine();}
bool Update(bool gameplay){
 auto now=GetTickCount64();if(now>=configAt){configAt=now+1000;auto ini=modulePath.parent_path()/L"AvalonVR.ini";enabled=GetPrivateProfileIntW(L"MotionControls",L"PhysicalGuard",0,ini.c_str())!=0;parryEnabled=GetPrivateProfileIntW(L"MotionControls",L"PhysicalParry",0,ini.c_str())!=0;
  blockEnter=std::clamp(GetPrivateProfileIntW(L"MotionControls",L"BlockEnterCm",15,ini.c_str()),5u,50u)*.01f;blockExit=std::clamp(GetPrivateProfileIntW(L"MotionControls",L"BlockExitCm",19,ini.c_str())*.01f,blockEnter,.6f);}
 if(available&&gameplay&&motioncombat::Bashing()){gesture.Reset();vrstatus::Guard(false);gate="physical-shield-bash";return false;}
 if(!available||!enabled)return Decline("disabled");if(!gameplay||!motioncontrols::OnGameThread()||!motioncontrols::InputReady())return Decline("context");
 if(motioncontrols::CalibrationBlocksInput()||motioncontrols::CalibrationClickHeld(0)||motioncontrols::CalibrationClickHeld(1))return Decline("calibration");
 auto state=motioninput::Read();if(!state.headTracked||!state.focused||now-state.sampleTick>100||state.time<=0)return Decline("tracking");
 if(state.hands[0].trigger>.15f||state.hands[1].trigger>.15f||state.hands[0].menu||state.hands[1].menu)return Decline("manual-input");
 auto hero=il::Invoke(heroGetter);if(!hero||!Flag(hero,"get_IsAlive")||!Flag(hero,"get_CanUseEquippedWeapons")||!Flag(hero,"get_IsWeaponEquipped"))return Decline("weapons");
 if(Flag(hero,"get_IsInInteractAnimation")||Flag(hero,"get_IsInToolAnimation")||Flag(hero,"get_IsAnimatorInAttackState"))return Decline("native-action");
 auto off=il::Call(hero,"get_OffHandWeapon"),main=il::Call(hero,"get_MainHandWeapon");if(!Alive(off)||!Alive(main))return Decline("loading-hands");
 void* args[]={hero};auto weapon=il::Invoke(blockingWeapon,nullptr,args);
 if(!Alive(weapon)||!IsA(weapon,"CharacterWeapon")||IsA(weapon,"CharacterBow")||IsA(weapon,"CharacterFist")||Flag(weapon,"get_IsHidden"))return Decline("unsupported-weapon");
 auto item=il::Call(weapon,"get_Item");bool shield=item&&Flag(item,"get_IsShield");if(!item||(!shield&&!Flag(item,"get_IsMelee")))return Decline("unsupported-item");
 if(weapon!=off&&weapon!=main)return Decline("weapon-unavailable");
 if(weapon!=weaponSeen){Reset();weaponSeen=weapon;weaponRoot=il::gchandle_new(weapon,false);blockingHand=unsigned(combatmath::WeaponHand(weapon==main,weapon==off,weapon==off&&Flag(item,"get_IsTwoHanded")&&item==il::Call(hero,"get_MainHandItem")));}
 shieldGuard=shield;controlHand=guardmath::ControlHand(blockingHand);if(!state.hands[controlHand].tracked)return Decline("guard-hand-untracked");
 auto hp=state.hands[controlHand].grip.position;auto p=state.head.position;auto q=state.head.orientation;auto before=gesture.mode;
 bool output=gesture.Update(true,parryEnabled,now,uint64_t(state.time/1000000),XRPosition({hp.x,hp.y,hp.z}),XRPosition({p.x,p.y,p.z}),XRRotation({q.x,q.y,q.z,q.w}),NativeState(hero),blockEnter,blockExit);
 if(gesture.mode!=before){Log("Physical guard hand=%u shield=%d mode=%u distance=%.3f pushSpeed=%.3f native=%s",controlHand,shieldGuard,unsigned(gesture.mode),gesture.distance,gesture.speed,nativeState);
  if(gesture.mode==guardmath::Mode::Block)++blocks;
  if(gesture.mode==guardmath::Mode::ParryReset)++parries;
 }
 vrstatus::Guard(output,gesture.mode==guardmath::Mode::ParryPress,controlHand);
 gate=gesture.close?"guard-hand-near-head":"guard-hand-away";return output;
}
BashTarget NativeBashTarget(void* hero){
 if(!available||!hero)return {};void* args[]={hero};auto weapon=il::Invoke(blockingWeapon,nullptr,args);
 if(!Alive(weapon)||!IsA(weapon,"CharacterWeapon")||IsA(weapon,"CharacterBow")||IsA(weapon,"CharacterFist")||Flag(weapon,"get_IsHidden"))return {};
 auto item=il::Call(weapon,"get_Item");bool shield=item&&Flag(item,"get_IsShield");if(!item||(!shield&&!Flag(item,"get_IsMelee")))return {};
 bool main=weapon==il::Call(hero,"get_MainHandWeapon"),off=weapon==il::Call(hero,"get_OffHandWeapon");
 return {combatmath::WeaponHand(main,off,off&&Flag(item,"get_IsTwoHanded")&&item==il::Call(hero,"get_MainHandItem")),shield};
}
bool NativeBashReady(void* hero){if(!hero||!Flag(hero,"get_IsBlocking")||!machineSeen||machineHero!=hero||Field<bool>(machineSeen,"<WasDiscarded>k__BackingField"))return false;NativeState(hero);if(!stateField)return false;void* state{};il::field_get_value(machineSeen,stateField,&state);
 auto cls=((il::Object*)machineSeen)->klass;auto canPommel=il::Find(cls,"get_CanPommel",0),canAct=il::Find(cls,"get_CanPerformAction",0);
 return state&&!strncmp(nativeState,"Block",5)&&strcmp(nativeState,"BlockParry")&&strcmp(nativeState,"BlockExit")&&canPommel&&canAct&&il::Value<bool>(il::Invoke(canPommel,machineSeen))&&il::Value<bool>(il::Invoke(canAct,machineSeen));}
bool SuppressMelee(unsigned hand){return available&&enabled&&weaponSeen&&(hand==1||hand==blockingHand)&&gesture.SuppressMelee(GetTickCount64());}
void Report(){Log("Physical guard enabled=%d parry=%d ready=%d gate=%s blockingHand=%u controlHand=%u shield=%d mode=%u armed=%d distance=%.3f pushSpeed=%.3f native=%s blocks=%llu parryGestures=%llu nativeStarts=%llu nativeParries=%llu",enabled,parryEnabled,available,gate,blockingHand,controlHand,shieldGuard,unsigned(gesture.mode),gesture.armed,gesture.distance,gesture.speed,nativeState,blocks,parries,nativeStarts,nativeParries);blocks=parries=nativeStarts=nativeParries=0;}
}
