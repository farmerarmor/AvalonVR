#include "MotionMelee.h"
#include "MotionMeleeMath.h"
#include "MotionPowerMath.h"
#include "MotionControls.h"
#include "MotionGuard.h"
#include "MotionGrip.h"
#include "MotionCombat.h"
#include "Il2Cpp.h"
#include "VRStatus.h"
#include <array>
#include <algorithm>
#include <atomic>
#include <vector>
namespace motionmelee { namespace {
using namespace motionmath;
struct Hit {Vec3 point,normal;uint32_t face;float distance;float uv[2];int collider;};static_assert(sizeof(Hit)==44);
struct Hand {
 void* weapon{};void* item{};uintptr_t weaponRoot{},itemRoot{},parametersRoot{};meleemath::Swing swing;meleepower::Stroke power;
 Vec3 center{},half{},wrist{};Quat rotation{};bool geometry{},fist{};std::vector<int> hitColliders;
}hands[2];
meleepower::Signal powerSignals[2];float powerThresholds[2]{meleepower::DefaultThreshold,meleepower::DefaultThreshold};
meleepower::Calibration powerCalibration;std::atomic<bool> powerRequested{},powerBlocked{};
uint64_t powerLabelAt{},powerSerial{};XrTime powerPoseTime{};
uint64_t gripQuietUntil{},intentDeclines{},gripQuietSamples{};
void* heroSeen{};void* boxCast{};void* sphereCast{};void* overlapBox{};void* overlapSphere{};void* hitCollider{};void* exists{};void* parametersClass{};void* constructor{};void* hits{};void* overlaps{};uintptr_t hitsRoot{},overlapsRoot{};
bool available{},enabled{},contextValue{};uint64_t configAt{},lastSerial{},swings{},attempts{},contacts{},rejected{},casts{},faults{},overlapQueries{},cacheResets{},hitStopWaits{};unsigned diagnosticContacts{};XrTime lastPoseTime{};float threshold{1.1f};
enum class Gate {Eligible,Unavailable,Disabled,Context,Calibration,StickHold,Trigger,Head,Focus,Stale,NoHero,Dead,WeaponsUnavailable,NativeAttack,Interaction,Tool,Count};
const char* gateNames[]={"eligible","unavailable","disabled","context","calibration","stick-hold","trigger-held","head-untracked","unfocused","stale","no-hero","dead","weapons-unavailable","native-attack","interaction","tool"};
uint64_t gateCounts[unsigned(Gate::Count)]{};Gate lastGate{Gate::Unavailable};float lastTriggers[2]{};const char* handGate[2]{"unseen","unseen"};
const wchar_t* PowerKey(unsigned hand){return hand?L"MeleePowerRight":L"MeleePowerLeft";}
void RefreshConfig(){auto now=GetTickCount64();if(now<configAt)return;configAt=now+1000;auto ini=modulePath.parent_path()/L"AvalonVR.ini";
 enabled=GetPrivateProfileIntW(L"MotionControls",L"PhysicalMelee",0,ini.c_str())!=0;
 for(unsigned h=0;h<2;++h){wchar_t text[64]{};GetPrivateProfileStringW(L"MotionControls",PowerKey(h),L"2",text,64,ini.c_str());float value{};
  if(swscanf_s(text,L"%f",&value)!=1||!meleepower::ValidThreshold(value))value=meleepower::DefaultThreshold;
  if(powerThresholds[h]!=value)Log("Motion melee power threshold loaded hand=%u value=%.4f",h,value);powerThresholds[h]=value;}}
bool SavePower(unsigned hand,float peak){if(!meleepower::ValidThreshold(peak))return false;wchar_t text[64]{};swprintf_s(text,L"%.9g",peak);
 bool okay=WritePrivateProfileStringW(L"MotionControls",PowerKey(hand),text,(modulePath.parent_path()/L"AvalonVR.ini").c_str())!=0;
 if(okay)powerThresholds[hand]=peak;Log("Motion melee power calibration save hand=%u peak=%.4f success=%d",hand,peak,okay);return okay;}
void Decline(Gate reason){lastGate=reason;++gateCounts[unsigned(reason)];motionmelee::Reset();}
template<class T>T Field(void* o,const char* name){T r{};if(o)for(auto c=((il::Object*)o)->klass;c;c=il::class_get_parent(c))if(auto f=il::class_get_field_from_name(c,name)){il::field_get_value(o,f,&r);break;}return r;}
void* Exact(void* cls,const char* name,std::initializer_list<const char*> types){void* it{};while(auto m=il::class_get_methods(cls,&it)){if(strcmp(il::method_get_name(m),name)||il::method_get_param_count(m)!=types.size())continue;unsigned i{};bool okay=true;for(auto t:types)okay&=!strcmp(il::type_get_name(il::method_get_param(m,i++)),t);if(okay)return m;}return nullptr;}
bool Invoke(void* m,void* self,void** args=nullptr,void** result=nullptr){if(!m)return false;void* error{};auto r=il::runtime_invoke(m,self,args,&error);if(result)*result=r;if(error){++faults;if(faults<=4)Log("Motion melee managed exception method=%s",il::method_get_name(m));return false;}return true;}
bool Alive(void* o){void* result{};void* args[]={o};return o&&Invoke(exists,nullptr,args,&result)&&il::Value<bool>(result);}
bool Call(void* self,const char* name,void** args=nullptr,int argc=0){return self&&Invoke(il::Find(((il::Object*)self)->klass,name,argc),self,args);}
Vec3 Position(void* t){return il::Value<Vec3>(il::Call(t,"get_position"));}
Quat Rotation(void* t){return il::Value<Quat>(il::Call(t,"get_rotation"));}
bool IsA(void* o,const char* name){if(o)for(auto c=((il::Object*)o)->klass;c;c=il::class_get_parent(c))if(!strcmp(il::class_get_name(c),name))return true;return false;}
void End(Hand& h){if(h.parametersRoot)il::gchandle_free(h.parametersRoot);h.parametersRoot=0;h.hitColliders.clear();}
void Clear(Hand& h){End(h);if(h.weaponRoot)il::gchandle_free(h.weaponRoot);if(h.itemRoot)il::gchandle_free(h.itemRoot);h={};}
bool Identity(Hand& h,void* weapon,void* item){if(weapon!=h.weapon||item!=h.item){Clear(h);h.weapon=weapon;h.item=item;if(weapon)h.weaponRoot=il::gchandle_new(weapon,false);if(item)h.itemRoot=il::gchandle_new(item,false);return false;}return true;}
bool Shape(Hand& h,void* wrist,Vec3& center,Quat& rotation,Vec3& half){
 if(h.fist){auto hand=il::Call(h.weapon,"get_transform");if(!Alive(hand))return false;rotation=Rotation(wrist);center=Position(hand);half={.07f,.07f,.07f};return Finite(center)&&Valid(rotation);}
 auto parent=Field<void*>(h.weapon,"colliderParent");if(!Alive(parent))return false;
 auto box=meleemath::AuthoredBox(Position(parent),Rotation(parent),Field<Vec3>(h.weapon,"size"),il::Value<Vec3>(il::Call(parent,"get_lossyScale")));if(!box.valid)return false;
 center=box.center;half=box.half;rotation=box.rotation;return true;
}
bool Begin(Hand& h,unsigned hand,void* hero,Vec3 direction){
 End(h);
 auto itemStats=il::Call(h.item,"get_ItemStats"),heroStats=il::Call(hero,"get_HeroStats"),stamina=il::Call(hero,"get_Stamina");
 auto costStat=il::Call(itemStats,"get_LightAttackCost"),multStat=il::Call(heroStats,"get_ItemStaminaCostMultiplier");if(!costStat||!multStat||!stamina){++rejected;Log("Motion melee prepare refused: missing cost/stamina stat hand=%u",hand);return false;}
 float cost=il::Value<float>(il::Call(costStat,"get_ModifiedValue"))*il::Value<float>(il::Call(multStat,"get_ModifiedValue"));
 float left=il::Value<float>(il::Call(stamina,"get_ModifiedValue"));if(!std::isfinite(cost)||cost<0||!std::isfinite(left)||left<cost||left<=0){++rejected;return false;}
 auto parameters=il::object_new(parametersClass);if(!parameters)return false;h.parametersRoot=il::gchandle_new(parameters,false);if(!h.parametersRoot)return false;
 // Nullable<Vector3>: byte + padding + Vector3. This native constructor keeps
 // weapon damage, poise, penetration and ragdoll forces in the game's control.
 struct Direction {bool has;char pad[3];Vec3 value;}aim{true,{},Unit(direction)};static_assert(sizeof(Direction)==16);
 unsigned char normal{};il::field_static_get_value(il::class_get_field_from_name(il::Class("Awaken.TG.Main.Fights.DamageInfo","AttackType"),"Normal"),&normal);
 void* args[]={hero,h.item,&normal,&aim};if(!Invoke(constructor,il::object_unbox(parameters),args)||Field<void*>(parameters,"<ICharacter>k__BackingField")!=hero||Field<void*>(parameters,"<Item>k__BackingField")!=h.item){++rejected;Log("Motion melee prepare refused: native parameter validation hand=%u",hand);End(h);return false;}
 // Reset only this item's native victim list. Clearing the whole cache can
 // permit duplicate hits from the other hand; leaving it intact while the
 // other hand moves can suppress a new stroke indefinitely.
 auto& other=hands[1-hand];if(other.item==h.item&&other.swing.active){++rejected;End(h);return false;}
 auto cache=Field<void*>(il::Call(hero,"get_CharacterDealingDamage"),"_damageDealtTo");void* resetArgs[]={h.item};
 if(!cache||!Call(cache,"Remove",resetArgs,1)){++rejected;Log("Motion melee native item cache reset refused hand=%u",hand);End(h);return false;}++cacheResets;
 alignas(16) unsigned char context[128]{};void* decrease[]={&cost,contextValue?context:nullptr};if(cost>0){
  if(!Call(stamina,"DecreaseBy",decrease,2)){End(h);return false;}
  // Native contracts may discount or waive the cost. The animation FSM calls
  // DecreaseBy and continues; do not reject a valid discounted payment by
  // requiring an exact before/after difference.
 }
 ++swings;Log("Motion melee swing hand=%u weapon=%s fist=%d speed=%.2f cost=%.2f stamina=%.2f bounds=(%.3f %.3f %.3f) geometry=authored-center stroke=%s cache=per-item",hand,il::class_get_name(((il::Object*)h.weapon)->klass),h.fist,h.swing.speed,cost,left,h.half.x*2,h.half.y*2,h.half.z*2,"physical-motion");return true;
}
bool SelfCollider(void* collider,void* playerRoot){auto t=il::Call(collider,"get_transform");if(!t)return true;void* args[]={playerRoot};return t==playerRoot||il::Value<bool>(il::Call(t,"IsChildOf",1,args));}
bool Closest(void* collider,Vec3 contactOrigin,Vec3& point){void* args[]={&contactOrigin};void* result{};if(!Invoke(il::Find(((il::Object*)collider)->klass,"ClosestPoint",1),collider,args,&result)||!result)return false;point=il::Value<Vec3>(result);return Finite(point);}
void Contact(Hand& h,Hit hit,void* collider,Vec3 direction,Vec3 contactOrigin){
 if(h.swing.spent)return;
 if(std::find(h.hitColliders.begin(),h.hitColliders.end(),hit.collider)!=h.hitColliders.end())return;
 // A temporary native hit-stop rejection must not consume this collider for
 // the rest of a physical stroke. Retry real contact after hit-stop expires.
 if(il::Value<bool>(il::Call(heroSeen,"get_IsInHitStop"))){++hitStopWaits;return;}
 if(h.hitColliders.size()>=64){++rejected;return;}auto params=il::gchandle_get_target(h.parametersRoot);if(!params)return;auto raw=il::object_unbox(params);
 auto dir=il::class_get_field_from_name(parametersClass,"<AttackDirection>k__BackingField");if(dir)il::field_set_value(params,dir,&direction);
 if(hit.distance==0&&Length(hit.point)<.00001f){Vec3 point{};if(Closest(collider,contactOrigin,point))hit.point=point;}
 if(diagnosticContacts<12){++diagnosticContacts;auto name=(char*)il::Call(collider,"get_name");char text[160]{};if(name){auto n=std::clamp(*(int*)(name+16),0,159);for(int c=0;c<n;++c){auto ch=((wchar_t*)(name+20))[c];text[c]=ch<128?char(ch):'?';}}Log("Motion melee contact diagnostic name=%s collider=%d layer=%d inEnviroHitRange=1",text,hit.collider,il::Value<int>(il::Call(il::Call(collider,"get_gameObject"),"get_layer")));}
 bool inEnviroHitRange=true;void* args[]={&hit,&inEnviroHitRange,raw};if(Call(h.weapon,"OnBoxCastHit",args,3)){h.hitColliders.push_back(hit.collider);h.swing.Contact(h.swing.tick);++contacts;bool nativeHit=il::Value<bool>(il::Call(il::Call(heroSeen,"get_CharacterDealingDamage"),"get_AnyTargetHit"));Log("Motion melee native contact collider=%d at=(%.2f %.2f %.2f) nativeTargetCache=%d inEnviroHitRange=1",hit.collider,hit.point.x,hit.point.y,hit.point.z,nativeHit);}
}
void Sweep(Hand& h,Vec3 next,Quat rotation,void* playerRoot,int mask){
 if(il::Value<bool>(il::Call(heroSeen,"get_IsInHitStop"))){++hitStopWaits;return;}
 float angle=meleemath::Angle(h.rotation,rotation),travel=Length(next-h.center);int steps=std::clamp(int(std::ceil(std::max(travel/.10f,angle/.10f))),1,20);int queryTriggers=0;
 for(int step=0;step<steps;++step){float a=float(step)/steps,b=float(step+1)/steps;auto from=h.center+Scale(next-h.center,a),to=h.center+Scale(next-h.center,b),delta=to-from;float distance=Length(delta);auto qa=meleemath::Blend(h.rotation,rotation,a),qb=meleemath::Blend(h.rotation,rotation,b),mid=meleemath::Blend(qa,qb,.5f);auto direction=Unit(delta,Rotate(qb,{0,0,1}));void* result{};float radius=h.half.x;
  if(distance>=.0001f){void* boxArgs[]={&from,&h.half,&direction,hits,&mid,&distance,&mask,&queryTriggers};void* sphereArgs[]={&from,&radius,&direction,hits,&distance,&mask,&queryTriggers};++casts;
   if(!Invoke(h.fist?sphereCast:boxCast,nullptr,h.fist?sphereArgs:boxArgs,&result))return;int count=il::Value<int>(result);if(count<0||count>=32){++rejected;return;}
   auto data=(Hit*)((char*)hits+32);std::array<Hit,32> ordered{};std::copy_n(data,count,ordered.begin());std::sort(ordered.begin(),ordered.begin()+count,[](const Hit& x,const Hit& y){return x.distance<y.distance;});
   for(int i=0;i<count;++i){auto hit=ordered[i];if(!hit.collider||!Finite(hit.point)||!Finite(hit.normal)||!std::isfinite(hit.distance))continue;void* collider{};if(!Invoke(hitCollider,&hit,nullptr,&collider)||!Alive(collider)||SelfCollider(collider,playerRoot))continue;Contact(h,hit,collider,direction,from);break;}
  }
  if(h.swing.spent)return;
  // BoxCast translates a fixed orientation; it does not sweep rotation and
  // can omit initial intersections. Sample the actual volume at each small
  // angular step too, including when its center has no translation at all.
  void* boxOverlapArgs[]={&to,&h.half,overlaps,&qb,&mask,&queryTriggers};void* sphereOverlapArgs[]={&to,&radius,overlaps,&mask,&queryTriggers};++overlapQueries;
  if(!Invoke(h.fist?overlapSphere:overlapBox,nullptr,h.fist?sphereOverlapArgs:boxOverlapArgs,&result))return;int count=il::Value<int>(result);if(count<0||count>=32){++rejected;return;}
  struct Candidate {void* collider;Vec3 point;float distance;};std::array<Candidate,32> ordered{};unsigned valid{};auto colliders=(il::Array*)overlaps;
  for(int i=0;i<count;++i){auto collider=colliders->items[i];if(!Alive(collider)||SelfCollider(collider,playerRoot))continue;Vec3 point{};if(!Closest(collider,to,point))continue;ordered[valid++]={collider,point,Length(point-from)};}
  if(valid){std::sort(ordered.begin(),ordered.begin()+valid,[](const Candidate& x,const Candidate& y){return x.distance<y.distance;});auto& c=ordered[0];auto local=Rotate(Inv(qb),c.point-to);if(Length(local)<.0001f)local={0,0,h.half.z};auto motion=delta+Rotate(qb,local)-Rotate(qa,local);auto contactDirection=Unit(motion,direction);Hit hit{};hit.face=0xffffffffu;hit.point=c.point;hit.normal=Scale(contactDirection,-1);hit.collider=il::Value<int>(il::Call(c.collider,"GetInstanceID"));Contact(h,hit,c.collider,contactDirection,to);if(h.swing.spent)return;}
 }
}
bool VolumeTouching(Hand& h,Vec3 center,Quat rotation,void* playerRoot,int mask){
 int policy=0;float radius=h.half.x;void* result{};void* boxArgs[]={&center,&h.half,overlaps,&rotation,&mask,&policy};void* sphereArgs[]={&center,&radius,overlaps,&mask,&policy};++overlapQueries;
 if(!Invoke(h.fist?overlapSphere:overlapBox,nullptr,h.fist?sphereArgs:boxArgs,&result))return true;int count=il::Value<int>(result);if(count<0||count>=32)return true;auto values=(il::Array*)overlaps;
 for(int i=0;i<count;++i)if(Alive(values->items[i])&&!SelfCollider(values->items[i],playerRoot))return true;return false;
}

}
bool Install(){auto combat=il::Class("Awaken.TG.Main.Heroes.Combat","CharacterWeapon"),physics=il::Class("UnityEngine","Physics");parametersClass=il::Class("Awaken.TG.Main.Fights.DamageInfo","AttackParameters");if(!combat||!physics||!parametersClass)return false;
 constructor=il::Find(parametersClass,".ctor",4);auto hit=il::Find(combat,"OnBoxCastHit",3);exists=il::Find("UnityEngine","Object","op_Implicit",1);hitCollider=il::Find("UnityEngine","RaycastHit","get_collider",0);
 boxCast=Exact(physics,"BoxCastNonAlloc",{"UnityEngine.Vector3","UnityEngine.Vector3","UnityEngine.Vector3","UnityEngine.RaycastHit[]","UnityEngine.Quaternion","System.Single","System.Int32","UnityEngine.QueryTriggerInteraction"});sphereCast=Exact(physics,"SphereCastNonAlloc",{"UnityEngine.Vector3","System.Single","UnityEngine.Vector3","UnityEngine.RaycastHit[]","System.Single","System.Int32","UnityEngine.QueryTriggerInteraction"});
 overlapBox=Exact(physics,"OverlapBoxNonAlloc",{"UnityEngine.Vector3","UnityEngine.Vector3","UnityEngine.Collider[]","UnityEngine.Quaternion","System.Int32","UnityEngine.QueryTriggerInteraction"});overlapSphere=Exact(physics,"OverlapSphereNonAlloc",{"UnityEngine.Vector3","System.Single","UnityEngine.Collider[]","System.Int32","UnityEngine.QueryTriggerInteraction"});
 auto base=(uintptr_t)GetModuleHandleW(L"GameAssembly.dll");auto rva=[&](void* m){return m?(uintptr_t)((il::Method*)m)->pointer-base:0;};auto arrayNew=(void*(*)(void*,uintptr_t))GetProcAddress((HMODULE)base,"il2cpp_array_new");auto valueSize=(int(*)(void*,uint32_t*))GetProcAddress((HMODULE)base,"il2cpp_class_value_size");auto isValue=(bool(*)(void*))GetProcAddress((HMODULE)base,"il2cpp_class_is_valuetype");auto fromType=(void*(*)(void*))GetProcAddress((HMODULE)base,"il2cpp_class_from_type");uint32_t align{};
 auto context=il::Class("Awaken.TG.Main.Heroes.Stats","ContractContext");contextValue=context&&isValue&&isValue(context);auto optional=constructor&&fromType?fromType(il::method_get_param(constructor,3)):nullptr;
 auto fieldOkay=[](void* c,const char* n,size_t offset){auto f=il::class_get_field_from_name(c,n);return f&&il::field_get_offset(f)==offset;};
 available=constructor&&hit&&exists&&hitCollider&&boxCast&&sphereCast&&overlapBox&&overlapSphere&&arrayNew&&valueSize&&context&&isValue&&optional&&(!contextValue||valueSize(context,&align)<=128)&&valueSize(optional,&align)==16&&valueSize(parametersClass,&align)==56&&valueSize(il::Class("UnityEngine","RaycastHit"),&align)==44&&rva(constructor)==0x73587a0&&rva(hit)==0x76b9f10&&fieldOkay(combat,"size",360)&&fieldOkay(combat,"colliderParent",352)&&fieldOkay(il::Class("Awaken.TG.Main.Heroes.Combat","CharacterDealingDamage"),"_damageDealtTo",152)&&fieldOkay(parametersClass,"<AttackDirection>k__BackingField",48);
 if(available){hits=arrayNew(il::Class("UnityEngine","RaycastHit"),32);if(hits)hitsRoot=il::gchandle_new(hits,false);overlaps=arrayNew(il::Class("UnityEngine","Collider"),32);if(overlaps)overlapsRoot=il::gchandle_new(overlaps,false);available=hitsRoot&&overlapsRoot;}Log("Motion physical melee ready=%d native parameters=56 hit=44; tracked contact, one-handed/fists and supported main-hand two-handed weapons",available);return available;
}
void Reset(){for(auto& h:hands)Clear(h);for(auto& signal:powerSignals)signal.Reset();heroSeen=nullptr;lastSerial=0;lastPoseTime=0;}
void GripChanged(){Reset();gripQuietUntil=GetTickCount64()+250;motioncombat::GripChanged();}
float PowerThreshold(unsigned hand){return hand<2?powerThresholds[hand]:meleepower::DefaultThreshold;}
void RequestPowerCalibration(){powerRequested=true;}
bool PowerCalibrating(){return powerBlocked.load();}
void CancelPowerCalibration(const char* reason){powerRequested=false;if(!powerCalibration.active)return;
 powerCalibration.Cancel();powerBlocked=false;GripChanged();vrstatus::Message("Swing calibration cancelled | Previous thresholds kept");Log("Motion melee power calibration cancelled reason=%s",reason);}
bool TickPowerCalibration(const motioninput::State& state,bool gameplay){
 RefreshConfig();auto now=GetTickCount64();bool requested=powerRequested.exchange(false);
 if(requested&&powerCalibration.active){CancelPowerCalibration("hotkey");return true;}
 if(!requested&&!powerCalibration.active)return false;
 bool valid=available&&enabled&&gameplay&&state.focused&&state.headTracked&&state.time>0&&now-state.sampleTick<=100;
 for(auto& hand:state.hands){auto p=hand.grip.position;auto q=hand.grip.orientation;valid&=hand.tracked&&Finite({p.x,p.y,p.z})&&Valid({q.x,q.y,q.z,q.w});}
 if(!valid){if(powerCalibration.active){CancelPowerCalibration("gameplay/tracking lost");return true;}
  vrstatus::Message("Swing calibration needs gameplay and both tracked controllers");return false;}
 if(requested){GripChanged();motionguard::Reset();powerCalibration.Start(now);powerBlocked=true;powerLabelAt=powerSerial=0;powerPoseTime=0;
  Log("Motion melee power calibration started window=5000ms hotkey=Ctrl+Shift+F3; maximum tracked grip speed, fixed angular lever=.25m");}
 if(powerCalibration.Finished(now)){
  bool saved[2]{};for(unsigned h=0;h<2;++h)saved[h]=SavePower(h,powerCalibration.peaks[h]);
  char text[240]{};snprintf(text,sizeof(text),"Swing power | Left %.2f%s | Right %.2f%s",powerThresholds[0],saved[0]?" saved":" kept",powerThresholds[1],saved[1]?" saved":" kept");
  Log("Motion melee power calibration finished peaks=%.4f/%.4f thresholds=%.4f/%.4f saved=%d/%d",powerCalibration.peaks[0],powerCalibration.peaks[1],powerThresholds[0],powerThresholds[1],saved[0],saved[1]);
  powerCalibration.Cancel();powerBlocked=false;GripChanged();vrstatus::Message(text);return true;
 }
 if(state.time<powerPoseTime){CancelPowerCalibration("tracking clock changed");return true;}
 if(state.serial!=powerSerial&&state.time!=powerPoseTime){powerSerial=state.serial;powerPoseTime=state.time;
  for(unsigned h=0;h<2;++h){auto p=state.hands[h].grip.position;auto q=state.hands[h].grip.orientation;powerCalibration.Observe(h,uint64_t(state.time/1000000),XRPosition({p.x,p.y,p.z}),XRRotation({q.x,q.y,q.z,q.w}));}}
 if(now>=powerLabelAt){powerLabelAt=now+200;char text[240]{};snprintf(text,sizeof(text),"Swing calibration: %us | Swing each hand | No damage or stamina cost\nStrongest: left %.2f | right %.2f",powerCalibration.Seconds(now),powerCalibration.peaks[0],powerCalibration.peaks[1]);vrstatus::Message(text);}
 return false;
}
void Tick(void* hero,void* const wrists[2],const motioncal::Pose local[2],const motioninput::State& state){
 auto now=GetTickCount64();RefreshConfig();
 lastTriggers[0]=state.hands[0].trigger;lastTriggers[1]=state.hands[1].trigger;
 if(!available){Decline(Gate::Unavailable);return;}if(!enabled){Decline(Gate::Disabled);return;}if(!motioncontrols::InputReady()){Decline(Gate::Context);return;}
 if(motioncontrols::CalibrationBlocksInput()){Decline(Gate::Calibration);return;}if(motioncontrols::CalibrationClickHeld(0)||motioncontrols::CalibrationClickHeld(1)){Decline(Gate::StickHold);return;}
 if(motioncombat::Bashing()){Decline(Gate::NativeAttack);return;}
 if(state.hands[0].trigger>.15f||state.hands[1].trigger>.15f){Decline(Gate::Trigger);return;}if(!state.headTracked){Decline(Gate::Head);return;}if(!state.focused){Decline(Gate::Focus);return;}
 if(now-state.sampleTick>100){Decline(Gate::Stale);return;}if(!hero){Decline(Gate::NoHero);return;}if(!il::Value<bool>(il::Call(hero,"get_IsAlive"))){Decline(Gate::Dead);return;}
 if(!il::Value<bool>(il::Call(hero,"get_CanUseEquippedWeapons"))){Decline(Gate::WeaponsUnavailable);return;}if(il::Value<bool>(il::Call(hero,"get_IsAnimatorInAttackState"))){Decline(Gate::NativeAttack);return;}
 if(il::Value<bool>(il::Call(hero,"get_IsInInteractAnimation"))){Decline(Gate::Interaction);return;}if(il::Value<bool>(il::Call(hero,"get_IsInToolAnimation"))){Decline(Gate::Tool);return;}
 lastGate=Gate::Eligible;++gateCounts[0];
 if(hero!=heroSeen){Reset();heroSeen=hero;}if(state.serial==lastSerial||state.time==lastPoseTime)return;if(state.time<=0||state.time<lastPoseTime){Reset();return;}lastSerial=state.serial;lastPoseTime=state.time;
 // Match velocity to the timestamp passed to xrLocateSpace, not the coarse
 // Windows freshness clock. Keep freshness checks in GetTickCount64's domain.
 auto sampleTime=uint64_t(state.time/1000000);auto playerRoot=il::Call(il::Call(hero,"get_VHeroController"),"get_transform");if(!Alive(playerRoot)){Reset();return;}
 bool quiet=now<gripQuietUntil;if(quiet){++gripQuietSamples;for(auto& signal:powerSignals)signal.Reset();for(auto& hand:hands)hand.power.Reset();}
 for(unsigned h=0;h<2;++h){if(!state.hands[h].tracked){powerSignals[h].Reset();continue;}auto p=state.hands[h].grip.position;auto q=state.hands[h].grip.orientation;
  powerSignals[h].Update(sampleTime,XRPosition({p.x,p.y,p.z}),XRRotation({q.x,q.y,q.z,q.w}));
 }
 for(unsigned hand=0;hand<2;++hand){auto& h=hands[hand];auto weapon=il::Call(hero,hand?"get_MainHandWeapon":"get_OffHandWeapon");auto item=weapon?il::Call(weapon,"get_Item"):nullptr;
  if(motionguard::SuppressMelee(hand)){handGate[hand]="physical-guard";Clear(h);continue;}
  if(hand==0&&motiongrip::SupportHeld()){handGate[hand]="support-hand";Clear(h);continue;}
  if(!state.hands[hand].tracked){handGate[hand]="untracked";Clear(h);continue;}if(!Alive(wrists[hand])){handGate[hand]="no-wrist";Clear(h);continue;}
  if(!Alive(weapon)||!item||!IsA(weapon,"CharacterWeapon")){handGate[hand]="no-melee-weapon";Clear(h);continue;}if(il::Value<bool>(il::Call(weapon,"get_IsHidden"))){handGate[hand]="sheathed";Clear(h);continue;}if(Field<bool>(weapon,"_inAttack")){handGate[hand]="native-window";Clear(h);continue;}
  if(il::Value<bool>(il::Call(item,"get_IsShield"))){handGate[hand]="shield-native-bash";Clear(h);continue;}
  bool fist=IsA(weapon,"HeroFist")||IsA(weapon,"CharacterFist");bool twoHanded=hand==1&&motiongrip::SupportsWeapon(weapon)&&il::Value<bool>(il::Call(item,"get_IsTwoHanded"));if(!fist&&((!il::Value<bool>(il::Call(item,"get_IsOneHanded"))&&!twoHanded)||!il::Value<bool>(il::Call(item,"get_IsMelee")))){handGate[hand]="unsupported-weapon";Clear(h);continue;}
  if(!Identity(h,weapon,item)){handGate[hand]="weapon-changed";continue;}h.fist=fist;Vec3 center{},half{};Quat rotation{};if(!Shape(h,wrists[hand],center,rotation,half)){handGate[hand]="invalid-volume";Clear(h);continue;}
  if(!h.geometry){h.center=center;h.rotation=rotation;h.half=half;h.geometry=true;}if(Length(center-h.center)>.8f||meleemath::Angle(rotation,h.rotation)>2.f){handGate[hand]="pose-jump";Clear(h);continue;}handGate[hand]="eligible";
  if(h.swing.seeded&&sampleTime>=h.swing.tick&&sampleTime-h.swing.tick<5)continue;
  float strength=powerSignals[hand].Strength(!fist)/powerThresholds[hand];bool powerValid=powerSignals[hand].valid&&!quiet;
  if(twoHanded&&motiongrip::SupportHeld()&&powerSignals[0].valid)strength=std::max(strength,powerSignals[0].Strength(false)/powerThresholds[0]);
  bool crossing=h.power.Update(sampleTime,powerValid,strength,1.f),deliberate=h.power.active;
  float radius=fist?0.f:std::min(Length(center-Position(wrists[hand]))+Length(half),1.5f);
  bool begin=h.swing.Update(sampleTime,local[hand].position,local[hand].rotation,radius,threshold,deliberate,crossing);h.half=half;
  if(!deliberate&&h.swing.armed&&h.swing.speed>=threshold)++intentDeclines;
  if(begin){++attempts;Log("Motion melee power crossing hand=%u normalized=%.3f thresholds=%.3f/%.3f",hand,strength,powerThresholds[0],powerThresholds[1]);auto d=center-h.center;if(!Begin(h,hand,hero,d)){h.swing.active=false;h.swing.armed=false;h.swing.cooldown=sampleTime+350;End(h);}}
  if(deliberate&&!quiet&&h.swing.active&&h.swing.speed>=.35f&&h.parametersRoot){auto owner=il::Call(weapon,"get_HandOwner");int mask=il::Value<int>(il::Call(owner,"get_HitLayerMask"));if(mask)Sweep(h,center,rotation,playerRoot,mask);}
  h.swing.ObserveOverlap(VolumeTouching(h,center,rotation,playerRoot,il::Value<int>(il::Call(il::Call(weapon,"get_HandOwner"),"get_HitLayerMask"))),sampleTime,radius);
  if(!h.swing.active&&h.parametersRoot)End(h);h.center=center;h.rotation=rotation;
 }
}
void Report(){Log("Motion melee power denied=%llu gripQuietSamples=%llu strength=%.3f/%.3f thresholds=%.3f/%.3f ready=%d/%d calibration=%d",intentDeclines,gripQuietSamples,powerSignals[0].Strength(),powerSignals[1].Strength(),powerThresholds[0],powerThresholds[1],hands[0].power.ready,hands[1].power.ready,PowerCalibrating());intentDeclines=gripQuietSamples=0;Log("Motion melee enabled=%d ready=%d attempts=%llu swings=%llu contacts=%llu casts=%llu rejected=%llu exceptions=%llu active=%d/%d armed=%d/%d geometry=%d/%d speed=%.3f/%.3f spent=%d/%d poseClock=OpenXR",enabled,available,attempts,swings,contacts,casts,rejected,faults,hands[0].swing.active,hands[1].swing.active,hands[0].swing.armed,hands[1].swing.armed,hands[0].geometry,hands[1].geometry,hands[0].swing.speed,hands[1].swing.speed,hands[0].swing.spent,hands[1].swing.spent);Log("Motion melee lastGate=%s handGate=%s/%s triggers=%.4f/%.4f eligible=%llu gatedTrigger=%llu gatedNative=%llu gatedWeapons=%llu gatedContext=%llu",gateNames[unsigned(lastGate)],handGate[0],handGate[1],lastTriggers[0],lastTriggers[1],gateCounts[0],gateCounts[unsigned(Gate::Trigger)],gateCounts[unsigned(Gate::NativeAttack)],gateCounts[unsigned(Gate::WeaponsUnavailable)],gateCounts[unsigned(Gate::Context)]);Log("Motion melee renewal cacheResets=%llu overlaps=%llu hitStopWaits=%llu",cacheResets,overlapQueries,hitStopWaits);cacheResets=overlapQueries=hitStopWaits=0;for(auto& count:gateCounts)count=0;swings=attempts=contacts=casts=rejected=0;}
}
