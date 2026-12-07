#include "MotionControls.h"
#include "UIOverlay.h"
#include "MotionInput.h"
#include "MotionMath.h"
#include "Il2Cpp.h"
#include "MotionGameplay.h"
#include "MotionAim.h"
#include "MotionCalibration.h"
#include "MotionBowAim.h"
#include "MotionMelee.h"
#include "MotionGuard.h"
#include "MotionGrip.h"
#include "VRStatus.h"
#include "SettingsMenu.h"
#include "MotionCombat.h"
#include <MinHook.h>
#include <array>
#include <string>
#include <vector>
namespace motioncontrols {namespace {
using namespace motionmath;
void(*updateOriginal)(void*,float,void*);void(*lateOriginal)(void*,float,void*);void(*rayOriginal)(void*,Vec3*,Vec3*,void*);
void(*collectOriginal)(void*,void*);
void(*fixedOriginal)(void*,float,void*);
void* currentHero{};void* body{};Vec3 camera{},recenter{};Quat heading{},nativeCamera{};bool gameplay{},enabled{},available{},armIK{},aimEnabled{},aimAvailable{};DWORD gameThread{};uintptr_t heroRoot{},bodyRoot{};uint64_t referenceAt{},configAt{},applied{},clamped{},declined{},collectCalls{},sampleLogAt{};void* exists{};
struct Limb {void* bones[3]{};uintptr_t roots[3]{};Quat saved[3]{},offset{};Vec3 savedRootPosition{};bool modified{},calibrated{};};Limb limbs[2];bool captureHand[2]{};bool shoulderAnchor{true};
motioncal::Pose controllerOffsets[2]{};motioncal::GuidedHold guided[2];bool calibrationTaps[2]{},releaseGate{};int calibrationFrame{-1};bool freezeAPIs{};uint64_t calibrationLabelAt{};
struct FrozenBone {void* transform{};Vec3 position{};Quat rotation{};};
struct FrozenBody {void* hero{};void* controller{};void* transform{};void* playable{};void* items[2]{};uintptr_t roots[6]{};unsigned rootCount{};Vec3 position{};Quat rotation{};motioncal::Pose hands[2];std::vector<FrozenBone> bones;bool resumeGraph{};}frozen;
void EndFreeze();void HoldFrozen();bool Ready();
void* bowClass{};void* bowFirePointField{};void* mainWeaponGetter{};void* offWeaponGetter{};void* weaponEquippedGetter{};bool bowAimAvailable{};
void(*bowUpdateOriginal)(void*,float,void*);void* bowOwnerGetter{};void* bowStateField{};void* bowMachineField{};bool bowPhaseAvailable{};
struct BowAttachment {void* machine{};void* bow{};void* slot{};uintptr_t roots[3]{};motionbow::ReleaseGrip grip;motioncal::Pose saved{};bool modified{};}bowAttachment;
uint64_t bowPins{},bowShotPoses{};
void RestoreBowSlot();void ClearBowAttachment();void StabilizeBowSlot();
const wchar_t* ControllerKey(unsigned hand){return hand?L"RightControllerPose":L"LeftControllerPose";}
void LoadControllerOffset(unsigned hand){wchar_t text[240]{};GetPrivateProfileStringW(L"MotionControls",ControllerKey(hand),L"",text,240,(modulePath.parent_path()/L"AvalonVR.ini").c_str());motioncal::Pose next{};if(swscanf_s(text,L"%f,%f,%f,%f,%f,%f,%f",&next.position.x,&next.position.y,&next.position.z,&next.rotation.x,&next.rotation.y,&next.rotation.z,&next.rotation.w)==7&&Finite(next.position)&&Length(next.position)<=.75f&&Valid(next.rotation)){next.rotation=Normalize(next.rotation);controllerOffsets[hand]=next;Log("Motion controller calibration loaded hand=%u position=(%.4f %.4f %.4f)",hand,next.position.x,next.position.y,next.position.z);}}
bool SaveControllerOffset(unsigned hand,motioncal::Pose next){wchar_t text[240]{};swprintf_s(text,L"%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g",next.position.x,next.position.y,next.position.z,next.rotation.x,next.rotation.y,next.rotation.z,next.rotation.w);bool okay=WritePrivateProfileStringW(L"MotionControls",ControllerKey(hand),text,(modulePath.parent_path()/L"AvalonVR.ini").c_str())!=0;if(okay)controllerOffsets[hand]=next;Log("Motion controller calibration saved hand=%u success=%d position=(%.4f %.4f %.4f) rotation=(%.5f %.5f %.5f %.5f)",hand,okay,next.position.x,next.position.y,next.position.z,next.rotation.x,next.rotation.y,next.rotation.z,next.rotation.w);return okay;}
motioncal::Pose RawController(const motioninput::State& state,unsigned hand){auto& h=state.hands[hand];auto p=h.grip.position;auto q=h.aim.orientation;return {WorldPosition({p.x,p.y,p.z},camera,heading,recenter),WorldRotation({q.x,q.y,q.z,q.w},heading)};}
motioncal::Pose Controller(const motioninput::State& state,unsigned hand){return motioncal::Apply(RawController(state,hand),controllerOffsets[hand]);}
void RefreshControls(){auto now=GetTickCount64();if(now<configAt)return;configAt=now+1000;auto ini=modulePath.parent_path()/L"AvalonVR.ini";enabled=GetPrivateProfileIntW(L"MotionControls",L"Enabled",0,ini.c_str())!=0;armIK=GetPrivateProfileIntW(L"MotionControls",L"ArmIK",0,ini.c_str())!=0;aimEnabled=GetPrivateProfileIntW(L"MotionControls",L"Aim",0,ini.c_str())!=0;shoulderAnchor=GetPrivateProfileIntW(L"MotionControls",L"ShoulderAnchor",1,ini.c_str())!=0;}
const wchar_t* OffsetKey(unsigned hand){return hand?L"RightWristOffset":L"LeftWristOffset";}
bool LoadOffset(unsigned hand,Quat& q){wchar_t text[160]{};GetPrivateProfileStringW(L"MotionControls",OffsetKey(hand),L"",text,160,(modulePath.parent_path()/L"AvalonVR.ini").c_str());if(swscanf_s(text,L"%f,%f,%f,%f",&q.x,&q.y,&q.z,&q.w)!=4||!Valid(q))return false;q=Normalize(q);return true;}
void SaveOffset(unsigned hand,Quat q){wchar_t text[160]{};swprintf_s(text,L"%.9g,%.9g,%.9g,%.9g",q.x,q.y,q.z,q.w);bool saved=WritePrivateProfileStringW(L"MotionControls",OffsetKey(hand),text,(modulePath.parent_path()/L"AvalonVR.ini").c_str())!=0;Log("Motion wrist calibration persisted hand=%u success=%d q=(%.7f %.7f %.7f %.7f)",hand,saved,q.x,q.y,q.z,q.w);}
template<class T>T Field(void* object,const char* name){T result{};if(object)for(auto cls=((il::Object*)object)->klass;cls;cls=il::class_get_parent(cls))if(auto f=il::class_get_field_from_name(cls,name)){il::field_get_value(object,f,&result);break;}return result;}
bool Alive(void* o){if(!o||!exists)return false;void* args[]={o};void* exception{};auto value=il::runtime_invoke(exists,nullptr,args,&exception);return !exception&&il::Value<bool>(value);}
bool Invoke(void* o,const char* name,void* value){auto method=il::Find(((il::Object*)o)->klass,name,1);if(!method)return false;void* args[]={value};void* exception{};il::runtime_invoke(method,o,args,&exception);return !exception;}
Vec3 Position(void* t){return il::Value<Vec3>(il::Call(t,"get_position"));}
Quat Rotation(void* t){return il::Value<Quat>(il::Call(t,"get_rotation"));}
std::string Name(void* t){auto s=(char*)il::Call(t,"get_name");if(!s)return {};auto n=*(int*)(s+16);if(n<0||n>128)return {};auto chars=(wchar_t*)(s+20);std::string result;for(int i=0;i<n;++i)result+=chars[i]<128?char(chars[i]):'?';return result;}
void Restore(){motiongrip::Restore();RestoreBowSlot();for(auto& limb:limbs)if(limb.modified){if(Alive(limb.bones[0]))Invoke(limb.bones[0],"set_localPosition",&limb.savedRootPosition);for(unsigned i=0;i<3;++i)if(Alive(limb.bones[i]))Invoke(limb.bones[i],"set_localRotation",&limb.saved[i]);limb.modified=false;}}
void Clear(){motiongrip::ResetRig();motionguard::Reset();motionmelee::Reset();motioncontrols::CancelCalibration("player rig changed");Restore();ClearBowAttachment();for(auto& limb:limbs){for(auto root:limb.roots)if(root)il::gchandle_free(root);limb={};}captureHand[0]=captureHand[1]=false;if(bodyRoot)il::gchandle_free(bodyRoot);bodyRoot=0;body=nullptr;}
bool Ready(){if(!available||!enabled||!gameplay||!currentHero||GetTickCount64()-referenceAt>250)return false;static auto getHero=il::Find("Awaken.TG.Main.Heroes","Hero","get_Current",0);if(!getHero||il::Invoke(getHero)!=currentHero)return false;auto state=motioninput::Read();if(!state.focused||GetTickCount64()-state.sampleTick>100)return false;return !ui::MenuActive();}
void* HeldBow(){
 if(!bowAimAvailable||!currentHero||!il::Value<bool>(il::Invoke(weaponEquippedGetter,currentHero)))return nullptr;
 for(auto getter:{mainWeaponGetter,offWeaponGetter}){auto weapon=il::Invoke(getter,currentHero);if(!Alive(weapon))continue;for(auto cls=((il::Object*)weapon)->klass;cls;cls=il::class_get_parent(cls))if(cls==bowClass)return weapon;}
 return nullptr;
}
bool Descendant(void* transform,void* ancestor){for(unsigned i=0;transform&&i<24;++i){if(transform==ancestor)return true;transform=il::Call(transform,"get_parent");}return false;}
void RestoreBowSlot(){if(bowAttachment.modified){if(Alive(bowAttachment.slot)){Invoke(bowAttachment.slot,"set_localPosition",&bowAttachment.saved.position);Invoke(bowAttachment.slot,"set_localRotation",&bowAttachment.saved.rotation);}bowAttachment.modified=false;}}
void ClearBowAttachment(){RestoreBowSlot();for(auto root:bowAttachment.roots)if(root)il::gchandle_free(root);bowAttachment={};}
motionbow::Phase BowPhase(){
 if(!bowPhaseAvailable||!bowAttachment.machine)return motionbow::Phase::Other;
 void* state{};il::field_get_value(bowAttachment.machine,bowStateField,&state);if(!state)return motionbow::Phase::Other;
 auto name=il::class_get_name(((il::Object*)state)->klass);
 if(!strcmp(name,"BowRelease"))return motionbow::Phase::Release;
 if(!strcmp(name,"BowIdle")||!strcmp(name,"BowPull")||!strcmp(name,"BowHold"))return motionbow::Phase::Aiming;
 return motionbow::Phase::Other;
}
void ObserveBow(void* machine){
 if(!currentHero||!OnGameThread()||il::Invoke(bowOwnerGetter,machine)!=currentHero)return;
 void* bow{};il::field_get_value(machine,bowMachineField,&bow);auto slot=Field<void*>(body,"offHandParent");
 if(!Alive(bow)||!Alive(slot)||!Alive(limbs[0].bones[2])||il::Call(slot,"get_parent")!=limbs[0].bones[2]||Name(slot)!="LeftHandSlot"){ClearBowAttachment();return;}
 if(bowAttachment.machine!=machine||bowAttachment.bow!=bow||bowAttachment.slot!=slot){
  ClearBowAttachment();bowAttachment.machine=machine;bowAttachment.bow=bow;bowAttachment.slot=slot;
  unsigned i{};for(auto object:{machine,bow,slot})bowAttachment.roots[i++]=il::gchandle_new(object,false);
 }
 if(BowPhase()==motionbow::Phase::Other)bowAttachment.grip.valid=false;
}
void BowUpdate(void* self,float dt,void* method){ObserveBow(self);bowUpdateOriginal(self,dt,method);ObserveBow(self);}
bool ReleaseSlot(void* bow,motioncal::Pose& selected){
 if(!armIK||frozen.hero||!bowPhaseAvailable||bow!=bowAttachment.bow||!Alive(bowAttachment.slot)||!Descendant(il::Call(bow,"get_transform"),bowAttachment.slot))return false;
 auto animated=bowAttachment.modified?bowAttachment.saved:motioncal::Pose{il::Value<Vec3>(il::Call(bowAttachment.slot,"get_localPosition")),il::Value<Quat>(il::Call(bowAttachment.slot,"get_localRotation"))};
 return bowAttachment.grip.Select(BowPhase(),animated,selected);
}
void StabilizeBowSlot(){
 auto bow=HeldBow();motioncal::Pose selected{};
 if(!bow||!ReleaseSlot(bow,selected)){RestoreBowSlot();return;}
 if(!bowAttachment.modified){bowAttachment.saved={il::Value<Vec3>(il::Call(bowAttachment.slot,"get_localPosition")),il::Value<Quat>(il::Call(bowAttachment.slot,"get_localRotation"))};bowAttachment.modified=true;}
 if(Invoke(bowAttachment.slot,"set_localPosition",&selected.position)&&Invoke(bowAttachment.slot,"set_localRotation",&selected.rotation))++bowPins;else RestoreBowSlot();
}
bool Resolve(void* controller){auto now=Field<void*>(controller,"<BodyData>k__BackingField");if(!Alive(now)){Clear();return false;}if(now==body)return limbs[0].bones[0]&&limbs[1].bones[0];Clear();body=now;bodyRoot=il::gchandle_new(body,false);
 for(unsigned hand=0;hand<2;++hand){auto slot=Field<void*>(body,hand?"mainHandParent":"offHandParent");auto wrist=Alive(slot)?il::Call(slot,"get_parent"):nullptr;auto mid=Alive(wrist)?il::Call(wrist,"get_parent"):nullptr;auto root=Alive(mid)?il::Call(mid,"get_parent"):nullptr;std::string prefix=hand?"Right":"Left";
  if(!Alive(root)||Name(wrist)!=prefix+"Hand"||Name(mid)!=prefix+"ForeArm"||Name(root)!=prefix+"Arm"){Log("Motion arm chain refused hand=%u names=%s/%s/%s",hand,Name(root).c_str(),Name(mid).c_str(),Name(wrist).c_str());continue;}
  limbs[hand].bones[0]=root;limbs[hand].bones[1]=mid;limbs[hand].bones[2]=wrist;for(unsigned i=0;i<3;++i)limbs[hand].roots[i]=il::gchandle_new(limbs[hand].bones[i],false);
  limbs[hand].calibrated=LoadOffset(hand,limbs[hand].offset);
  Log("Motion arm resolved hand=%u root=%p mid=%p tip=%p lengths=%.3f/%.3f savedWrist=%d",hand,root,mid,wrist,Length(Position(mid)-Position(root)),Length(Position(wrist)-Position(mid)),limbs[hand].calibrated);
 }return limbs[0].bones[0]&&limbs[1].bones[0];
}
bool CallChecked(void* self,const char* name){auto method=self?il::Find(((il::Object*)self)->klass,name,0):nullptr;if(!method)return false;void* exception{};il::runtime_invoke(method,self,nullptr,&exception);return !exception;}
void* Components(void* gameObject,const char* name){auto cls=il::Class("UnityEngine",name);auto go=il::Class("UnityEngine","GameObject");void* it{};while(auto m=il::class_get_methods(go,&it))if(!strcmp(il::method_get_name(m),"GetComponentsInChildren")&&il::method_get_param_count(m)==2&&!strcmp(il::type_get_name(il::method_get_param(m,0)),"System.Type")&&!strcmp(il::type_get_name(il::method_get_param(m,1)),"System.Boolean")){bool include=true;void* args[]={il::type_get_object(il::class_get_type(cls)),&include};void* exception{};auto result=il::runtime_invoke(m,gameObject,args,&exception);return exception?nullptr:result;}return nullptr;}
void EndFreeze(){if(frozen.playable&&frozen.resumeGraph&&il::Value<bool>(il::Call(frozen.playable,"get_IsValid")))CallChecked(frozen.playable,"UnpauseGraph");if(frozen.hero)Log("Motion calibration body released bones=%zu resumeGraph=%d",frozen.bones.size(),frozen.resumeGraph);for(unsigned i=0;i<frozen.rootCount;++i)if(frozen.roots[i])il::gchandle_free(frozen.roots[i]);frozen={};}
void HoldFrozen(){if(!frozen.hero||frozen.hero!=currentHero)return;if(frozen.playable&&il::Value<bool>(il::Call(frozen.playable,"get_IsGraphPlaying")))CallChecked(frozen.playable,"PauseGraph");if(Alive(frozen.transform)){Invoke(frozen.transform,"set_position",&frozen.position);Invoke(frozen.transform,"set_rotation",&frozen.rotation);}for(auto& b:frozen.bones)if(Alive(b.transform)){Invoke(b.transform,"set_localPosition",&b.position);Invoke(b.transform,"set_localRotation",&b.rotation);}}
bool BeginFreeze(void* controller){if(frozen.hero)return true;if(!freezeAPIs||!Resolve(controller))return false;auto animator=Field<void*>(controller,"<HeroAnimator>k__BackingField");auto animancer=Field<void*>(controller,"<Animancer>k__BackingField");if(!Alive(animator)||!animancer||!il::Value<bool>(il::Call(animancer,"get_IsPlayableInitialized")))return false;auto playable=il::Call(animancer,"get_Playable");if(!playable||!il::Value<bool>(il::Call(playable,"get_IsValid")))return false;
 auto transforms=(il::Array*)Components(il::Call(animator,"get_gameObject"),"Transform");auto root=il::Call(controller,"get_transform");if(!transforms||transforms->length<6||transforms->length>2048||!Alive(root))return false;
 motiongrip::DropSupport();frozen.hero=currentHero;frozen.controller=controller;frozen.transform=root;frozen.playable=playable;frozen.position=Position(root);frozen.rotation=Rotation(root);for(auto o:{currentHero,controller,root,playable,(void*)transforms})frozen.roots[frozen.rootCount++]=il::gchandle_new(o,false);
 frozen.items[0]=il::Call(currentHero,"get_OffHandItem");frozen.items[1]=il::Call(currentHero,"get_MainHandItem");
 for(uintptr_t i=0;i<transforms->length;++i){auto t=transforms->items[i];if(Alive(t))frozen.bones.push_back({t,il::Value<Vec3>(il::Call(t,"get_localPosition")),il::Value<Quat>(il::Call(t,"get_localRotation"))});}
 for(unsigned h=0;h<2;++h)frozen.hands[h]={Position(limbs[h].bones[2]),Normalize(Mul(Rotation(limbs[h].bones[2]),Inv(limbs[h].offset)))};
 frozen.resumeGraph=il::Value<bool>(il::Call(playable,"get_IsGraphPlaying"));if(!CallChecked(playable,"PauseGraph")){EndFreeze();return false;}Log("Motion calibration body frozen controller=%p bones=%zu graphWasPlaying=%d",controller,frozen.bones.size(),frozen.resumeGraph);return true;
}
void Update(void* self,float dt,void* method){motioncontrols::TickCalibration();if(frozen.controller==self){HoldFrozen();return;}Restore();updateOriginal(self,dt,method);}
void Fixed(void* self,float dt,void* method){motioncontrols::TickCalibration();if(frozen.controller==self){HoldFrozen();return;}motiongrip::Restore();fixedOriginal(self,dt,method);}
void Late(void* self,float dt,void* method){motioncontrols::TickCalibration();if(frozen.controller==self){HoldFrozen();return;}lateOriginal(self,dt,method);motiongrip::PinForRender();}
Vec3 ShoulderAnchor(const motioninput::State& state,unsigned hand,Vec3 fallback){if(!shoulderAnchor||!state.headTracked)return fallback;auto p=state.head.position;auto head=WorldPosition({p.x,p.y,p.z},camera,heading,recenter);return Shoulder(head,nativeCamera,hand);}
bool SupportArm(const motioncal::Pose& target){
 auto& limb=limbs[0];if(!limb.modified||!Alive(limb.bones[2]))return false;
 auto a=Position(limb.bones[0]),b=Position(limb.bones[1]),c=Position(limb.bones[2]);
 auto solve=Solve(a,b,c,target.position,a+Rotate(Yaw(nativeCamera),{-.35f,-.45f,-.15f}));
 if(!solve.valid||Length(solve.hand-target.position)>.04f)return false;
 auto upper=Normalize(Mul(FromTo(b-a,solve.elbow-a),Rotation(limb.bones[0])));
 if(!Invoke(limb.bones[0],"set_rotation",&upper))return false;
 b=Position(limb.bones[1]);c=Position(limb.bones[2]);auto lower=Normalize(Mul(FromTo(c-b,solve.hand-b),Rotation(limb.bones[1])));
 auto rotation=target.rotation;return Invoke(limb.bones[1],"set_rotation",&lower)&&Invoke(limb.bones[2],"set_rotation",&rotation);
}
void Apply(void* self){auto now=GetTickCount64();RefreshControls();
 if(!armIK||!Ready()||Field<bool>(self,"<InBodyLoading>k__BackingField")||Field<bool>(self,"<PerspectiveChangeInProgress>k__BackingField")){motiongrip::Reset();motionmelee::Reset();captureHand[0]=captureHand[1]=false;return;}
 auto heroController=il::Call(currentHero,"get_VHeroController");if(heroController!=self||!Resolve(self))return;
 if(il::Value<bool>(il::Call(currentHero,"get_IsInInteractAnimation"))||il::Value<bool>(il::Call(currentHero,"get_IsInToolAnimation"))){motiongrip::Reset();motionmelee::Reset();return;}
 auto state=motioninput::Read();void* meleeWrists[2]{};motioncal::Pose local[2]{};
 void* gripWrists[]={limbs[0].bones[2],limbs[1].bones[2]};
 if(state.hands[1].tracked&&!CalibrationBlocksInput())motiongrip::Prepare(currentHero,body,gripWrists,!limbs[0].modified&&!limbs[1].modified);else motiongrip::Reset();
 for(unsigned hand=0;hand<2;++hand){auto& limb=limbs[hand];if(!state.hands[hand].tracked||!Alive(limb.bones[2])){if(captureHand[hand])Log("Motion wrist calibration cancelled on tracking loss hand=%u",hand);captureHand[hand]=false;continue;}
  auto pose=Controller(state,hand);auto target=pose.position;Quat desired=pose.rotation;
  auto a=Position(limb.bones[0]),b=Position(limb.bones[1]),c=Position(limb.bones[2]);if(!Finite(target)||Length(target-camera)>2.5f){++declined;continue;}
  if(captureHand[hand]||!limb.calibrated){auto reference=captureHand[hand]?desired:nativeCamera;auto rotation=Rotation(limb.bones[2]);if(!Valid(reference)||!Valid(rotation)){captureHand[hand]=false;++declined;continue;}limb.offset=Normalize(Mul(Inv(reference),rotation));limb.calibrated=true;Log("Motion hand rotation captured hand=%u reference=%s; Ctrl+F3 recalibrates",hand,captureHand[hand]?"controller":"native camera");if(captureHand[hand])SaveOffset(hand,limb.offset);captureHand[hand]=false;}
  if(!limb.modified){for(unsigned i=0;i<3;++i)limb.saved[i]=il::Value<Quat>(il::Call(limb.bones[i],"get_localRotation"));limb.savedRootPosition=il::Value<Vec3>(il::Call(limb.bones[0],"get_localPosition"));limb.modified=true;}
  auto shoulder=ShoulderAnchor(state,hand,a);if(Finite(shoulder)&&Length(shoulder-a)<1.5f&&Invoke(limb.bones[0],"set_position",&shoulder)){a=Position(limb.bones[0]);b=Position(limb.bones[1]);c=Position(limb.bones[2]);}
  Vec3 pole=a+Rotate(Yaw(nativeCamera),{hand?.35f:-.35f,-.45f,-.15f});auto solution=Solve(a,b,c,target,pole);if(!solution.valid){++declined;continue;}
  auto upper=Normalize(Mul(FromTo(b-a,solution.elbow-a),Rotation(limb.bones[0])));if(!Invoke(limb.bones[0],"set_rotation",&upper)){++declined;continue;}
  b=Position(limb.bones[1]);c=Position(limb.bones[2]);auto lower=Normalize(Mul(FromTo(c-b,solution.hand-b),Rotation(limb.bones[1])));if(!Invoke(limb.bones[1],"set_rotation",&lower)){++declined;continue;}
  auto wrist=Normalize(Mul(desired,limb.offset));if(!Invoke(limb.bones[2],"set_rotation",&wrist)){++declined;continue;}++applied;if(solution.clamped)++clamped;
  meleeWrists[hand]=limb.bones[2];auto p=state.hands[hand].grip.position;auto q=state.hands[hand].aim.orientation;local[hand]=motioncal::Apply({XRPosition({p.x,p.y,p.z}),XRRotation({q.x,q.y,q.z,q.w})},controllerOffsets[hand]);
  if(now>=sampleLogAt){auto p=Position(limb.bones[2]);Log("Motion pre-skin hand=%u camera=(%.3f %.3f %.3f) root=(%.3f %.3f %.3f) target=(%.3f %.3f %.3f) hand=(%.3f %.3f %.3f) reachError=%.4f clamped=%d",hand,camera.x,camera.y,camera.z,a.x,a.y,a.z,target.x,target.y,target.z,p.x,p.y,p.z,Length(p-target),solution.clamped);}
 }
 motioncal::Pose grips[2]{};bool support{};
 if(meleeWrists[1]&&motiongrip::Solve(meleeWrists,state,grips,support)){
  if(support){if(SupportArm(grips[0])){Invoke(meleeWrists[1],"set_rotation",&grips[1].rotation);motioncal::Pose tracked{};if(motiongrip::TrackingPose(local,limbs[1].offset,tracked))local[1]=tracked;}else motiongrip::DropSupport();}
  motiongrip::Apply(meleeWrists[1]);
 }
 StabilizeBowSlot();motionmelee::Tick(currentHero,meleeWrists,local,state);if(now>=sampleLogAt)sampleLogAt=now+5000;
}
void Collect(void* manager,void* method){++collectCalls;
 // Native CollectBoneMatrices schedules the transform-read job. Apply before
 // this snapshot, only when the previous job is no longer in flight. A later
 // VHeroController callback can move attachments after skinning was captured.
 if(Field<uint32_t>(manager,"_bonesInFlight")==0&&currentHero){motioncontrols::TickCalibration();if(frozen.hero){motionmelee::Reset();HoldFrozen();}else{auto controller=il::Call(currentHero,"get_VHeroController");if(controller)Apply(controller);}}collectOriginal(manager,method);
}
void Ray(void* self,Vec3* origin,Vec3* direction,void* method){rayOriginal(self,origin,direction,method);Vec3 p{},d{};if(origin&&direction&&motioncontrols::Aim(p,d)){*origin=p;*direction=d;}}
bool Hook(const char* name,int argc,const char* parameter,uintptr_t expected,const uint8_t* prefix,size_t length,void* replacement,void** original){auto method=il::Find("Awaken.TG.Main.Heroes.Combat","VHeroController",name,argc);auto pointer=method?((il::Method*)method)->pointer:nullptr;auto module=GetModuleHandleW(L"GameAssembly.dll");if(!pointer||(uintptr_t)pointer-(uintptr_t)module!=expected||memcmp(pointer,prefix,length)||(argc&&strcmp(il::type_get_name(il::method_get_param(method,0)),parameter)))return false;auto c=MH_CreateHook(pointer,replacement,original),e=c==MH_OK?MH_EnableHook(pointer):MH_ERROR_NOT_CREATED;Log("Motion native %s hook=%d/%d",name,c,e);return c==MH_OK&&e==MH_OK;}
}
bool Install(){enabled=GetPrivateProfileIntW(L"MotionControls",L"Enabled",0,(modulePath.parent_path()/L"AvalonVR.ini").c_str())!=0;if(!enabled)return false;exists=il::Find("UnityEngine","Object","op_Implicit",1);
 const uint8_t updatePrefix[]={0x48,0x89,0x5c,0x24,0x18,0x57,0x48,0x83,0xec,0x50};
 const uint8_t latePrefix[]={0x48,0x89,0x5c,0x24,0x10,0x57,0x48,0x81,0xec,0xf0,0,0,0};
 const uint8_t rayPrefix[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x48,0x81,0xec,0xe0,0,0,0};
 const uint8_t fixedPrefix[]={0x40,0x53,0x48,0x83,0xec,0x30,0x80,0x3d,0x16,0xda,0xc7,0x04,0};
 bool okay=exists&&Hook("ProcessUpdate",1,"System.Single",0x76f9060,updatePrefix,sizeof(updatePrefix),(void*)&Update,(void**)&updateOriginal)&&Hook("ProcessLateUpdate",1,"System.Single",0x76f9400,latePrefix,sizeof(latePrefix),(void*)&Late,(void**)&lateOriginal)&&Hook("ProcessFixedUpdate",1,"System.Single",0x76fa770,fixedPrefix,sizeof(fixedPrefix),(void*)&Fixed,(void**)&fixedOriginal);
 auto method=il::Find("Awaken.TG.Main.Heroes.Combat","VCHeroRaycaster","GetViewRay",2);auto pointer=method?((il::Method*)method)->pointer:nullptr;if(pointer&&((uintptr_t)pointer-(uintptr_t)GetModuleHandleW(L"GameAssembly.dll"))==0x76ef960&&!memcmp(pointer,rayPrefix,sizeof(rayPrefix))&&!strcmp(il::type_get_name(il::method_get_param(method,0)),"UnityEngine.Vector3&")&&!strcmp(il::type_get_name(il::method_get_param(method,1)),"UnityEngine.Vector3&")){auto c=MH_CreateHook(pointer,&Ray,(void**)&rayOriginal),e=c==MH_OK?MH_EnableHook(pointer):MH_ERROR_NOT_CREATED;Log("Motion native view ray hook=%d/%d",c,e);okay=okay&&c==MH_OK&&e==MH_OK;}else okay=false;
 auto rig=il::Class("Awaken.Kandra.Managers","RigManager");auto collect=rig?il::Find(rig,"CollectBoneMatrices",0):nullptr;auto inFlight=rig?il::class_get_field_from_name(rig,"_bonesInFlight"):nullptr;auto cp=collect?((il::Method*)collect)->pointer:nullptr;
 const uint8_t collectPrefix[]={0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x70};
 if(cp&&inFlight&&il::field_get_offset(inFlight)==216&&(uintptr_t)cp-(uintptr_t)GetModuleHandleW(L"GameAssembly.dll")==0x11b4520&&!memcmp(cp,collectPrefix,sizeof(collectPrefix))){auto c=MH_CreateHook(cp,&Collect,(void**)&collectOriginal),e=c==MH_OK?MH_EnableHook(cp):MH_ERROR_NOT_CREATED;okay=okay&&c==MH_OK&&e==MH_OK;Log("Motion pre-skin collection hook=%d/%d",c,e);}else okay=false;
 auto ap=il::Class("Animancer","AnimancerPlayable");auto pause=ap?il::Find(ap,"PauseGraph",0):nullptr,unpause=ap?il::Find(ap,"UnpauseGraph",0):nullptr;
 freezeAPIs=okay&&pause&&unpause&&(uintptr_t)((il::Method*)pause)->pointer-(uintptr_t)GetModuleHandleW(L"GameAssembly.dll")==0xe9ee40&&(uintptr_t)((il::Method*)unpause)->pointer-(uintptr_t)GetModuleHandleW(L"GameAssembly.dll")==0xe9ede0&&il::Find(ap,"get_IsValid",0)&&il::Find(ap,"get_IsGraphPlaying",0);
 for(unsigned h=0;h<2;++h)LoadControllerOffset(h);
  auto module=GetModuleHandleW(L"GameAssembly.dll");
  bowClass=il::Class("Awaken.TG.Main.Heroes.Combat","CharacterBow");
  bowFirePointField=bowClass?il::class_get_field_from_name(bowClass,"visualFirePoint"):nullptr;
  mainWeaponGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_MainHandWeapon",0);
  offWeaponGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_OffHandWeapon",0);
  weaponEquippedGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_IsWeaponEquipped",0);
  auto fieldType=reinterpret_cast<void*(*)(void*)>(GetProcAddress(module,"il2cpp_field_get_type"));
  auto at=[&](void* m,uintptr_t rva){return m&&(uintptr_t)((il::Method*)m)->pointer-(uintptr_t)module==rva;};
  bowAimAvailable=bowFirePointField&&fieldType&&il::field_get_offset(bowFirePointField)==680&&
      !strcmp(il::type_get_name(fieldType(bowFirePointField)),"UnityEngine.Transform")&&
      at(mainWeaponGetter,0x13cf5a0)&&at(offWeaponGetter,0x71e0bd0)&&at(weaponEquippedGetter,0x73bdd70);
  Log("Motion authored bow aim available=%d; shared left-wrist fire point for arrows and reticle",bowAimAvailable);
  auto machineClass=il::Class("Awaken.TG.Main.Animations.FSM.Heroes.Machines","BowFSM");
  bowStateField=machineClass?il::class_get_field_from_name(machineClass,"<CurrentAnimatorState>k__BackingField"):nullptr;
  if(!bowStateField)for(auto cls=machineClass?il::class_get_parent(machineClass):nullptr;cls&&!bowStateField;cls=il::class_get_parent(cls))bowStateField=il::class_get_field_from_name(cls,"<CurrentAnimatorState>k__BackingField");
  bowMachineField=machineClass?il::class_get_field_from_name(machineClass,"_bow"):nullptr;
  bowOwnerGetter=machineClass?il::Find(machineClass,"get_ParentModel",0):nullptr;
  auto bowUpdate=machineClass?il::Find(machineClass,"OnUpdate",1):nullptr;
  auto target=bowUpdate?((il::Method*)bowUpdate)->pointer:nullptr;
  const uint8_t bowUpdatePrefix[]={0x40,0x57,0x48,0x83,0xec,0x50,0x80,0x3d,0xd0,0x50,0x0e,0x05,0};
  bool bowLayout=bowAimAvailable&&bowStateField&&bowMachineField&&fieldType&&
      il::field_get_offset(bowStateField)==248&&il::field_get_offset(bowMachineField)==328&&
      !strcmp(il::type_get_name(fieldType(bowStateField)),"Awaken.TG.Main.Animations.FSM.Heroes.Base.HeroAnimatorState")&&
      !strcmp(il::type_get_name(fieldType(bowMachineField)),"Awaken.TG.Main.Heroes.Combat.CharacterBow")&&
      at(bowOwnerGetter,0xeadc90)&&at(bowUpdate,0x7290d20)&&
      !strcmp(il::type_get_name(il::method_get_param(bowUpdate,0)),"System.Single")&&target&&!memcmp(target,bowUpdatePrefix,sizeof(bowUpdatePrefix));
  if(bowLayout){auto c=MH_CreateHook(target,&BowUpdate,(void**)&bowUpdateOriginal);auto e=c==MH_OK?MH_EnableHook(target):MH_ERROR_NOT_CREATED;bowPhaseAvailable=c==MH_OK&&e==MH_OK;Log("Motion bow release attachment hook=%d/%d available=%d",c,e,bowPhaseAvailable);}else Log("Motion bow release attachment unavailable");
 available=okay;if(okay){aimAvailable=motionaim::Install();motiongame::Install();motionmelee::Install();motiongrip::Install();motioncombat::Install();}Log("Motion control candidate ready=%d calibrationFreezeAPIs=%d guidedCalibration=menu+anyButton handedness=right",okay,freezeAPIs);return okay;
}
bool Installed(){return available;}
bool Enabled(){return available&&enabled;}
void Reference(void* hero,Vec3 position,Quat orientation,Vec3 origin,Quat sourceRotation,bool play){gameThread=GetCurrentThreadId();if(hero!=currentHero){Clear();if(heroRoot)il::gchandle_free(heroRoot);heroRoot=hero?il::gchandle_new(hero,false):0;currentHero=hero;}camera=position;heading=orientation;nativeCamera=sourceRotation;recenter=origin;gameplay=play;referenceAt=GetTickCount64();}
uint32_t CalibrationButtons(const motioninput::Hand& hand,bool active){
 float cut=active?.35f:.65f;return (hand.primary?1u:0)|(hand.secondary?2u:0)|(hand.stickClick?4u:0)|(hand.squeeze>cut?8u:0)|(hand.trigger>cut?16u:0)|(hand.menu?32u:0);
}
void RequestHandCalibration(unsigned mask){CancelCalibration("new hand calibration");for(unsigned h=0;h<2;++h)if(mask&(1u<<h))guided[h].Arm();releaseGate=true;
 vrstatus::Message("Hand calibration armed | Release buttons, then HOLD any button on the chosen controller. Move it; release to save.");Log("Motion guided hand calibration requested mask=%u",mask);}
void TickCalibration(){if(!OnGameThread()||!available)return;static auto getFrame=il::Find("UnityEngine","Time","get_frameCount",0);int frame=il::Value<int>(il::Invoke(getFrame));if(frame==calibrationFrame)return;calibrationFrame=frame;RefreshControls();calibrationTaps[0]=calibrationTaps[1]=false;auto state=motioninput::Read();auto now=GetTickCount64();
 bool context=armIK&&freezeAPIs&&state.headTracked&&Ready()&&!settingsmenu::Active();auto controller=context?il::Call(currentHero,"get_VHeroController"):nullptr;
 context=context&&controller&&il::Value<bool>(il::Call(currentHero,"get_IsAlive"))&&!Field<bool>(controller,"<InBodyLoading>k__BackingField")&&!Field<bool>(controller,"<PerspectiveChangeInProgress>k__BackingField")&&!il::Value<bool>(il::Call(currentHero,"get_IsInInteractAnimation"))&&!il::Value<bool>(il::Call(currentHero,"get_IsInToolAnimation"));
 if(frozen.hero&&(frozen.hero!=currentHero||frozen.controller!=controller||frozen.items[0]!=il::Call(currentHero,"get_OffHandItem")||frozen.items[1]!=il::Call(currentHero,"get_MainHandItem"))){CancelCalibration("equipment or player changed");context=false;}
 bool session=guided[0].Pending()||guided[1].Pending();
 if(!session&&(state.hands[0].menu||state.hands[1].menu)){CancelCalibration("menu requested");context=false;}
 if(motionmelee::TickPowerCalibration(state,context&&!session&&!releaseGate))releaseGate=true;
 context=context&&!motionmelee::PowerCalibrating();
 for(unsigned h=0;h<2;++h){auto& hold=guided[h];const auto& hand=state.hands[h];auto event=hold.Update(CalibrationButtons(hand,hold.Active()),context&&hand.tracked);
  if(event==motioncal::Event::Start){if(!BeginFreeze(controller)){hold.Cancel();vrstatus::Message("Calibration unavailable; previous settings kept");Log("Motion calibration freeze refused hand=%u",h);}else{releaseGate=true;Log("Motion controller calibration started hand=%u source=settings button=%u",h,hold.button);}}
  else if(event==motioncal::Event::Save){motioncal::Pose next{};bool okay=frozen.hero&&motioncal::Offset(RawController(state,h),frozen.hands[h],next)&&SaveControllerOffset(h,next);releaseGate=true;vrstatus::Message(okay?(h?"Right controller calibration saved":"Left controller calibration saved"):"Calibration rejected; previous settings kept");}
  else if(event==motioncal::Event::Cancel){releaseGate=true;vrstatus::Message("Calibration cancelled; previous settings kept");}
 }
 bool active=guided[0].Active()||guided[1].Active();session=guided[0].Pending()||guided[1].Pending();if(session)releaseGate=true;
 if(!active&&frozen.hero)EndFreeze();
 bool neutral=true;for(auto& hand:state.hands)neutral&=!hand.stickClick&&hand.trigger<.15f&&hand.squeeze<.15f&&!hand.primary&&!hand.secondary&&!hand.menu&&std::abs(hand.stick.x)<.18f&&std::abs(hand.stick.y)<.18f;if(!session&&neutral)releaseGate=false;
 if(session&&now>=calibrationLabelAt){vrstatus::Message(active?(guided[0].Active()&&guided[1].Active()?"BOTH hands frozen | Reposition controllers | Release chosen buttons to save":guided[1].Active()?"RIGHT hand frozen | Reposition controller | Release chosen button to save":"LEFT hand frozen | Reposition controller | Release chosen button to save"):"Hand calibration ready | Hold any button on the chosen controller, reposition, then release to save");calibrationLabelAt=now+500;}
}
void CancelCalibration(const char* reason){bool powerActive=motionmelee::PowerCalibrating();motionmelee::CancelPowerCalibration(reason);bool existed=frozen.hero||guided[0].Pending()||guided[1].Pending();if(powerActive||existed)releaseGate=true;motionmelee::Reset();for(unsigned h=0;h<2;++h){guided[h].Cancel();calibrationTaps[h]=false;}if(existed){EndFreeze();vrstatus::Message("Calibration cancelled; previous settings kept");Log("Motion calibration cancelled reason=%s",reason);}}
bool CalibrationFrozen(){return frozen.hero!=nullptr;}
bool CalibrationBlocksInput(){return frozen.hero||releaseGate||motionmelee::PowerCalibrating()||settingsmenu::BlocksInput()||guided[0].Pending()||guided[1].Pending();}
bool CalibrationClickHeld(unsigned hand){return hand<2&&guided[hand].Pending();}
bool CalibrationTap(unsigned hand){return hand<2&&calibrationTaps[hand];}
void Calibrate(){if(!Ready()||CalibrationBlocksInput()){Log("Motion wrist calibration refused outside focused idle gameplay");return;}motiongrip::DropSupport();motionmelee::Reset();captureHand[0]=captureHand[1]=true;Log("Motion hand rotation calibration requested; valid tracked hands will persist to INI");}
bool AimHand(unsigned hand,Vec3& origin,Vec3& direction,Vec3& up){if(hand>1||!aimAvailable||!aimEnabled||!OnGameThread()||!Ready())return false;auto state=motioninput::Read();auto& h=state.hands[hand];if(!h.tracked)return false;auto raw=RawController(state,hand);auto pose=Controller(state,hand);auto p=h.aim.position;auto nativeOrigin=WorldPosition({p.x,p.y,p.z},camera,heading,recenter);auto relativeAim=Rotate(Inv(raw.rotation),nativeOrigin-raw.position);if(frozen.hero)pose=frozen.hands[hand];origin=pose.position+Rotate(pose.rotation,relativeAim);auto rotation=pose.rotation;direction=Rotate(rotation,{0,0,1});up=Rotate(rotation,{0,1,0});
 // Apply the same reach constraint as the visible wrist. Shots/crosshair must
 // not start at an unconstrained controller beyond the rendered arm's reach.
 auto& limb=limbs[hand];if(!frozen.hero&&armIK&&Alive(limb.bones[0])&&Alive(limb.bones[1])&&Alive(limb.bones[2])){auto target=pose.position;auto old=Position(limb.bones[0]);auto a=ShoulderAnchor(state,hand,old);auto delta=a-old;auto solve=Solve(a,Position(limb.bones[1])+delta,Position(limb.bones[2])+delta,target,a+Rotate(Yaw(nativeCamera),{hand?.35f:-.35f,-.45f,-.15f}));if(solve.valid)origin=origin+solve.hand-target;}
 return Finite(origin)&&Finite(direction)&&Finite(up);}
bool GripPose(unsigned hand,const motioninput::State& input,Vec3& position,Quat& rotation){
 if(hand>1||!OnGameThread()||!armIK||!Ready()||CalibrationBlocksInput()||!input.hands[hand].tracked)return false;
 auto& limb=limbs[hand];if(!limb.calibrated||!Alive(limb.bones[0])||!Alive(limb.bones[1])||!Alive(limb.bones[2]))return false;
 auto pose=Controller(input,hand);auto old=Position(limb.bones[0]);auto shoulder=ShoulderAnchor(input,hand,old);
 if(!Finite(shoulder)||Length(shoulder-old)>=1.5f)shoulder=old;
 auto delta=shoulder-old;auto solve=Solve(shoulder,Position(limb.bones[1])+delta,Position(limb.bones[2])+delta,pose.position,shoulder+Rotate(Yaw(nativeCamera),{hand?.35f:-.35f,-.45f,-.15f}));
 if(!solve.valid)return false;position=solve.hand;rotation=Normalize(Mul(pose.rotation,limb.offset));return Finite(position)&&Valid(rotation);
}
bool BowAim(Vec3& origin,Vec3& direction,Vec3& up){
 if(!aimAvailable||!aimEnabled||!OnGameThread()||!Ready())return false;
 auto state=motioninput::Read();if(!state.hands[0].tracked)return false;
 auto bow=HeldBow();auto& limb=limbs[0];if(!bow||!Alive(limb.bones[2]))return false;
 void* firePoint{};il::field_get_value(bow,bowFirePointField,&firePoint);
 if(!Alive(firePoint)||!Descendant(firePoint,limb.bones[2]))return false;
 motioncal::Pose wrist{Position(limb.bones[2]),Rotation(limb.bones[2])};auto desired=wrist;
 if(armIK&&!frozen.hero){
  if(!limb.calibrated||!Alive(limb.bones[0])||!Alive(limb.bones[1]))return false;
  auto pose=Controller(state,0);auto old=Position(limb.bones[0]);auto a=ShoulderAnchor(state,0,old);
  if(!Finite(a)||Length(a-old)>=1.5f)a=old;
  auto delta=a-old;auto solve=Solve(a,Position(limb.bones[1])+delta,Position(limb.bones[2])+delta,pose.position,a+Rotate(Yaw(nativeCamera),{-.35f,-.45f,-.15f}));
  if(!solve.valid)return false;
  desired={solve.hand,Normalize(Mul(pose.rotation,limb.offset))};
 }
 auto basis=wrist;auto destination=desired;motioncal::Pose selected{};
 if(ReleaseSlot(bow,selected)){basis={Position(bowAttachment.slot),Rotation(bowAttachment.slot)};destination=motioncal::Apply(desired,selected);++bowShotPoses;}
 motionbow::Ray ray{};if(!motionbow::Rebase(basis,{Position(firePoint),Rotation(firePoint)},destination,ray))return false;
 origin=ray.origin;direction=ray.direction;up=ray.up;return true;
}
bool Aim(Vec3& origin,Vec3& direction){Vec3 up{};if(OnGameThread()&&aimAvailable&&aimEnabled&&Ready()&&HeldBow())return BowAim(origin,direction,up);return AimHand(1,origin,direction,up);}
bool OnGameThread(){return gameThread&&gameThread==GetCurrentThreadId();}
bool InputReady(bool allowMenus){if(!OnGameThread()||!enabled||!available)return false;auto state=motioninput::Read();if(!state.focused||GetTickCount64()-state.sampleTick>100)return false;return allowMenus||Ready();}
void Report(){auto state=motioninput::Read();Log("Motion candidate focused=%d tracked=%d/%d headTracked=%d shoulderAnchor=%d poses=%llu IK=%llu clamped=%llu declined=%llu collect=%llu arm=%d aim=%d/%d calibration=%d/%d frozen=%d releaseGate=%d",state.focused,state.hands[0].tracked,state.hands[1].tracked,state.headTracked,shoulderAnchor,state.serial,applied,clamped,declined,collectCalls,armIK,aimEnabled,aimAvailable,int(guided[0].state),int(guided[1].state),frozen.hero!=nullptr,releaseGate);Log("Motion bow release ready=%d heldPose=%d phase=%u slotPins=%llu sharedAim=%llu",bowPhaseAvailable,bowAttachment.grip.valid,unsigned(BowPhase()),bowPins,bowShotPoses);bowPins=bowShotPoses=0;motiongame::Report();motionaim::Report();motionmelee::Report();motiongrip::Report();applied=clamped=declined=collectCalls=0;}
}
