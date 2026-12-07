#include "MotionGrip.h"
#include "MotionGripMath.h"
#include "MotionMelee.h"
#include "MotionControls.h"
#include "VRStatus.h"
#include "Il2Cpp.h"
#include <array>
#include <limits>
#include <string>
#include <vector>
#include <unordered_map>
namespace motiongrip { namespace {
using namespace motionmath;
using motioncal::Pose;
struct Attachment {
 void* weapon{};void* item{};void* root{};void* slot{};
 uintptr_t roots[4]{};gripmath::Handle handle;Quat leftRotation{};Vec3 scale{};
 Pose saved{};bool modified{};
} attachment;
gripmath::Grab grab;
gripmath::SqueezeRoute squeezeRoute;
gripmath::RenderPose renderPose;
void* exists{};void* boxes{};void* mainGetter{};void* equippedGetter{};void* currentGetter{};void* blockingGetter{};
std::unordered_map<std::string,gripmath::NativeGrips> nativeDefaults;
gripmath::NativeCapture nativeCapture;void* pendingWeapon{};uint64_t nativeCaptures{},cacheHits{},nativeSampleAt{};
bool available{},enabled{},inputReserved{};float grabRadius=.20f;uint64_t configAt{},validAt{},contextAt{},pins{},grabs{},releases{},refused{};
const char* lastGate="initializing";
uint64_t renderPins{};float rootErrorMax{};
template<class T>T Field(void* o,const char* name){T r{};for(auto c=o?((il::Object*)o)->klass:nullptr;c;c=il::class_get_parent(c))if(auto f=il::class_get_field_from_name(c,name)){il::field_get_value(o,f,&r);break;}return r;}
bool Alive(void* o){if(!o||!exists)return false;void* args[]={o};void* error{};auto r=il::runtime_invoke(exists,nullptr,args,&error);return !error&&il::Value<bool>(r);}
bool Set(void* t,const char* name,void* value){auto method=t?il::Find(((il::Object*)t)->klass,name,1):nullptr;if(!method)return false;void* args[]={value};void* error{};il::runtime_invoke(method,t,args,&error);return !error;}
Vec3 Position(void* t){return il::Value<Vec3>(il::Call(t,"get_position"));}
Quat Rotation(void* t){return il::Value<Quat>(il::Call(t,"get_rotation"));}
Pose World(void* t){return {Position(t),Rotation(t)};}
Vec3 Local(void* root,Vec3 p){void* args[]={&p};return il::Value<Vec3>(il::Call(root,"InverseTransformPoint",1,args));}
std::string Name(void* o){auto s=(char*)il::Call(o,"get_name");if(!s)return {};int n=*(int*)(s+16);if(n<0||n>160)return {};auto p=(wchar_t*)(s+20);std::string r;for(int i=0;i<n;++i)r+=p[i]<128?char(p[i]):'?';return r;}
bool Descendant(void* t,void* ancestor){for(unsigned n=0;t&&n<16;++n){if(t==ancestor)return true;t=il::Call(t,"get_parent");}return false;}
bool IsWeapon(void* o){for(auto c=o?((il::Object*)o)->klass:nullptr;c;c=il::class_get_parent(c))if(!strcmp(il::class_get_name(c),"CharacterWeapon"))return true;return false;}
void Refresh(){auto now=GetTickCount64();if(now<configAt)return;configAt=now+1000;auto ini=modulePath.parent_path()/L"AvalonVR.ini";grabRadius=std::clamp(GetPrivateProfileIntW(L"MotionControls",L"GripDistanceCm",20,ini.c_str()),5u,60u)*.01f;enabled=GetPrivateProfileIntW(L"MotionControls",L"Enabled",0,ini.c_str())&&GetPrivateProfileIntW(L"MotionControls",L"ArmIK",0,ini.c_str())&&GetPrivateProfileIntW(L"MotionControls",L"TwoHandedGrip",1,ini.c_str());}
bool HeldTwoHanded(void* hero,void*& weapon,void*& item){
 if(!hero||!il::Value<bool>(il::Invoke(equippedGetter,hero)))return false;
 weapon=il::Invoke(mainGetter,hero);item=Alive(weapon)?il::Call(weapon,"get_Item"):nullptr;
 return item&&IsWeapon(weapon)&&il::Value<bool>(il::Call(item,"get_IsTwoHanded"))&&il::Value<bool>(il::Call(item,"get_IsMelee"))&&!il::Value<bool>(il::Call(weapon,"get_IsHidden"));
}
bool ReadyAttachment(){return available&&enabled&&attachment.weapon&&validAt&&GetTickCount64()-validAt<250;}
int Frame(){static auto getter=il::Find("UnityEngine","Time","get_frameCount",0);return getter?il::Value<int>(il::Invoke(getter)):-1;}
bool Pin(Pose root){
 if(!Alive(attachment.root)||!Alive(attachment.slot))return false;
 auto current=Pose{Position(attachment.root),Rotation(attachment.root)};float error=Length(current.position-root.position);
 float orientation=std::abs(current.rotation.x*root.rotation.x+current.rotation.y*root.rotation.y+current.rotation.z*root.rotation.z+current.rotation.w*root.rotation.w);
 if(error<.00001f&&orientation>.9999999f){rootErrorMax=std::max(rootErrorMax,error);return true;}
 auto slotLocal=Local(attachment.root,Position(attachment.slot));auto rotationLocal=Normalize(Mul(Inv(current.rotation),Rotation(attachment.slot)));
 Pose desired{gripmath::Point(root,attachment.scale,slotLocal),Normalize(Mul(root.rotation,rotationLocal))};
 if(!attachment.modified){attachment.saved={il::Value<Vec3>(il::Call(attachment.slot,"get_localPosition")),il::Value<Quat>(il::Call(attachment.slot,"get_localRotation"))};attachment.modified=true;}
 if(!Set(attachment.slot,"set_position",&desired.position)||!Set(attachment.slot,"set_rotation",&desired.rotation)){motiongrip::Restore();return false;}
 rootErrorMax=std::max(rootErrorMax,Length(Position(attachment.root)-root.position));return true;
}
bool BodyGeometry(void* root,Vec3 scale,Vec3 towardHead,gripmath::Shaft& shaft){
 bool include=true;void* args[]={il::type_get_object(il::class_get_type(il::Class("UnityEngine","BoxCollider"))),&include};void* error{};
 auto all=(il::Array*)il::runtime_invoke(boxes,il::Call(root,"get_gameObject"),args,&error);
 if(error||!all||!all->length||all->length>32)return false;
 std::vector<gripmath::BodyBox> geometry;
 for(uintptr_t i=0;i<all->length;++i){auto box=all->items[i];if(!Alive(box))continue;auto t=il::Call(box,"get_transform");
  auto center=il::Value<Vec3>(il::Call(box,"get_center")),size=il::Value<Vec3>(il::Call(box,"get_size"));
  if(!Finite(center)||!Finite(size)||size.x<=0||size.y<=0||size.z<=0)continue;
  auto transform=[&](Vec3 p){void* a[]={&p};return Local(root,il::Value<Vec3>(il::Call(t,"TransformPoint",1,a)));};
  gripmath::BodyBox shape;shape.center=transform(center);if(!Finite(shape.center)||Length(shape.center)>4)return false;
  std::array<Vec3,3> halfEdges={Vec3{size.x*.5f,0,0},Vec3{0,size.y*.5f,0},Vec3{0,0,size.z*.5f}};
  for(unsigned k=0;k<3;++k)shape.spans[k]=transform(center+halfEdges[k])-transform(center-halfEdges[k]);
  geometry.push_back(shape);
 }
 shaft=gripmath::FindShaft(geometry,scale,towardHead);return shaft.valid;
}
std::string Key(void* weapon,void* root){return std::string(il::class_get_name(((il::Object*)weapon)->klass))+":"+Name(root);}
bool ObserveNative(void* hero,void* weapon,void* root,void* const wrists[2],Vec3 scale,bool nativePose,gripmath::NativeGrips& output){
 if(pendingWeapon!=weapon){pendingWeapon=weapon;nativeCapture.Clear();nativeSampleAt=0;}
 if(!nativePose){lastGate="await-native-pose";return false;}
 // Sample before VR IK, and only at20Hz. A cached equip blend must not
 // become a permanent grip if the native arm settles somewhere else later.
 auto now=GetTickCount64();if(now<nativeSampleAt)return false;nativeSampleAt=now+50;
 if(!Alive(wrists[0])||!Alive(wrists[1])){nativeCapture.Clear();lastGate="native-wrist-lost";return false;}
 if(il::Value<bool>(il::Call(hero,"get_IsAnimatorInAttackState"))||il::Value<bool>(il::Invoke(blockingGetter,hero))){nativeCapture.Clear();lastGate="await-native-idle";return false;}
 auto relative=[&](void* wrist){return Pose{Local(root,Position(wrist)),Normalize(Mul(Inv(Rotation(root)),Rotation(wrist)))};};
 gripmath::NativeGrips sample{relative(wrists[1]),relative(wrists[0]),scale};
 if(!gripmath::ValidNative(sample)){nativeCapture.Clear();lastGate="native-grip-invalid";return false;}
 if(!nativeCapture.Observe(Frame(),now,sample)){lastGate="await-stable-native-grips";return false;}
 output=nativeCapture.latest;return true;
}
gripmath::Handle NativeHandle(void* weapon,void* root,const gripmath::NativeGrips& defaults){
 auto collider=Field<void*>(weapon,"colliderParent");auto scale=defaults.scale;
 // Geometry can improve a long main-hand shaft grip, but never gates the
 // native offhand grip. Swords and other short hilts keep their native main.
 gripmath::Handle lowered;auto size=Field<Vec3>(weapon,"size");gripmath::Shaft shaft;
 if(Alive(collider)&&Finite(size)&&size.x>0&&size.y>0&&size.z>0&&BodyGeometry(root,scale,Local(root,Position(collider))-defaults.right.position,shaft)){
  float blade=std::numeric_limits<float>::max();for(unsigned k=0;k<8;++k){Vec3 p{(k&1?1.f:-1.f)*size.x*.5f,(k&2?1.f:-1.f)*size.y*.5f,(k&4?1.f:-1.f)*size.z*.5f};void* args[]={&p};auto world=il::Value<Vec3>(il::Call(collider,"TransformPoint",1,args));auto local=Local(root,world);if(!Finite(local)){blade=NAN;break;}blade=std::min(blade,Dot(local,shaft.axis));}
  lowered=gripmath::MakeHandle(defaults.right,scale,shaft.axis,shaft.bottom,blade);
 }
 return gripmath::FromNative(defaults,&lowered);
}
void LogDefaults(void* root,const gripmath::NativeGrips& defaults,const char* source){
 const auto& handle=attachment.handle;
 Log("Motion native two-hand grip weapon=%s cache=%s lower=%.3fm right=(%.4f %.4f %.4f) left=(%.4f %.4f %.4f) nativeGap=%.4f",Name(root).c_str(),source,handle.shift,handle.right.position.x,handle.right.position.y,handle.right.position.z,handle.supportBase.x,handle.supportBase.y,handle.supportBase.z,Length(gripmath::Multiply(defaults.left.position-defaults.right.position,defaults.scale)));
}
bool Capture(void* hero,void* weapon,void* item,void* slot,void* const wrists[2],bool nativePose){
 auto root=il::Call(weapon,"get_transform");
 if(!Alive(root)||!Alive(wrists[0])||!Alive(wrists[1])||!Descendant(root,slot)||il::Call(slot,"get_parent")!=wrists[1]||Name(slot)!="RightHandSlot"){lastGate="attachment-hierarchy";return false;}
 auto scale=il::Value<Vec3>(il::Call(root,"get_lossyScale"));if(!gripmath::ScaleValid(scale)){lastGate="root-scale";return false;}
 auto key=Key(weapon,root);gripmath::NativeGrips defaults;bool cached{};auto found=nativeDefaults.find(key);
 if(found!=nativeDefaults.end()&&Length(found->second.scale-scale)<.001f){defaults=found->second;cached=true;++cacheHits;}
 else {
  if(!ObserveNative(hero,weapon,root,wrists,scale,nativePose,defaults))return false;
  if(nativeDefaults.size()>=256)nativeDefaults.clear();nativeDefaults[key]=defaults;++nativeCaptures;
 }
 auto handle=NativeHandle(weapon,root,defaults);if(!handle.valid){lastGate="native-grip-invalid";return false;}
 attachment.weapon=weapon;attachment.item=item;attachment.root=root;attachment.slot=slot;attachment.handle=handle;attachment.scale=scale;
 attachment.leftRotation=defaults.left.rotation;
 unsigned i{};for(auto object:{weapon,item,root,slot})attachment.roots[i++]=il::gchandle_new(object,false);
 LogDefaults(root,defaults,cached?"hit":"fresh");
 return true;
}
void RefreshDefaults(void* hero,void* const wrists[2],bool nativePose){
 if(grab.held){nativeCapture.Clear();nativeSampleAt=0;return;} // Never move an acquired grip.
 gripmath::NativeGrips settled;
 if(!ObserveNative(hero,attachment.weapon,attachment.root,wrists,attachment.scale,nativePose,settled))return;
 auto key=Key(attachment.weapon,attachment.root);auto found=nativeDefaults.find(key);
 if(found!=nativeDefaults.end()&&gripmath::SameNative(found->second,settled))return;
 auto handle=NativeHandle(attachment.weapon,attachment.root,settled);if(!handle.valid)return;
 attachment.handle=handle;attachment.leftRotation=settled.left.rotation;renderPose.Clear();
 nativeDefaults[key]=settled;++nativeCaptures;LogDefaults(attachment.root,settled,"settled");
}
}
bool Install(){
 auto base=(uintptr_t)GetModuleHandleW(L"GameAssembly.dll");auto at=[&](void* m,uintptr_t rva){return m&&(uintptr_t)((il::Method*)m)->pointer-base==rva;};
 auto wc=il::Class("Awaken.TG.Main.Heroes.Combat","CharacterWeapon");auto bc=il::Class("Awaken.TG.Main.Heroes.Combat","HeroBodyData");
 auto field=[](void* c,const char* name,size_t offset){auto f=c?il::class_get_field_from_name(c,name):nullptr;return f&&il::field_get_offset(f)==offset;};
 exists=il::Find("UnityEngine","Object","op_Implicit",1);mainGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_MainHandWeapon",0);equippedGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_IsWeaponEquipped",0);
 auto go=il::Class("UnityEngine","GameObject");void* iter{};while(auto m=il::class_get_methods(go,&iter))if(!strcmp(il::method_get_name(m),"GetComponentsInChildren")&&il::method_get_param_count(m)==2&&!strcmp(il::type_get_name(il::method_get_param(m,0)),"System.Type")&&!strcmp(il::type_get_name(il::method_get_param(m,1)),"System.Boolean")){boxes=m;break;}
 available=exists&&boxes&&il::Class("UnityEngine","BoxCollider")&&at(mainGetter,0x13cf5a0)&&at(equippedGetter,0x73bdd70)&&at(il::Find("Awaken.TG.Main.Heroes.Items","Item","get_IsTwoHanded",0),0x74a7b70)&&field(wc,"size",360)&&field(wc,"colliderParent",352)&&field(bc,"mainHandParent",144);
 currentGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_Current",0);available=available&&at(currentGetter,0x73bbab0);
 blockingGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_IsBlocking",0);available=available&&at(blockingGetter,0x73c01f0);
 Log("Motion native two-handed grips ready=%d; automatic per-prefab idle pose, optional long-shaft main lowering",available);return available;
}
void Restore(){if(attachment.modified){if(Alive(attachment.slot)){Set(attachment.slot,"set_localPosition",&attachment.saved.position);Set(attachment.slot,"set_localRotation",&attachment.saved.rotation);}attachment.modified=false;}}
void DropSupport(){bool was=grab.held;grab.Cancel();if(was){++releases;motionmelee::GripChanged();}}
void ClearAttachment(){DropSupport();Restore();renderPose.Clear();for(auto r:attachment.roots)if(r)il::gchandle_free(r);attachment={};validAt=0;}
void Reset(){ClearAttachment();nativeCapture.Clear();pendingWeapon=nullptr;nativeSampleAt=0;}
void ResetRig(){Reset();nativeDefaults.clear();}
void InputContext(bool play,const motioninput::State& input){
 Refresh();bool close=false,canGrab=false;void* weapon{},*item{};
 if(available&&enabled&&play&&ReadyAttachment()&&HeldTwoHanded(il::Invoke(currentGetter),weapon,item)&&weapon==attachment.weapon&&item==attachment.item){
  Pose right{},left{},root{};Vec3 point{};float distance{};
  canGrab=motioncontrols::GripPose(1,input,right.position,right.rotation)&&motioncontrols::GripPose(0,input,left.position,left.rotation)&&gripmath::MainPose(right,attachment.handle.right,attachment.scale,root)&&gripmath::Nearest(attachment.handle,root,attachment.scale,left.position,point,distance);
  close=canGrab&&distance<=grabRadius;
 }
 squeezeRoute.Update(input.hands[0].squeeze,input.hands[0].tracked,canGrab,close);
 inputReserved=squeezeRoute.Consumed();contextAt=GetTickCount64();
}
void Prepare(void* hero,void* body,void* const wrists[2],bool nativePose){
 Restore();Refresh();auto now=GetTickCount64();void* weapon{},*item{};
 if(!available||!enabled||!body||!HeldTwoHanded(hero,weapon,item)){lastGate="no-drawn-two-handed-melee";Reset();return;}
 auto slot=Field<void*>(body,"mainHandParent");if(!Alive(slot)){lastGate="no-slot";ClearAttachment();return;}
 if(weapon!=attachment.weapon||item!=attachment.item||slot!=attachment.slot){ClearAttachment();if(!Capture(hero,weapon,item,slot,wrists,nativePose)){++refused;return;}}
 if(!Alive(attachment.root)||!Descendant(attachment.root,slot)){lastGate="attachment-lost";ClearAttachment();return;}
 RefreshDefaults(hero,wrists,nativePose);lastGate="active";validAt=now;
}
bool Solve(void* const wrists[2],const motioninput::State& input,Pose output[2],bool& support){
 support=false;if(!ReadyAttachment()||!Alive(wrists[1])||!input.hands[1].tracked){DropSupport();return false;}
 // XR actions can update after GameUI's cached input frame. Resolve ownership
 // for this same sample before a press can consume the grab's armed state.
 InputContext(true,input);
 Pose right=World(wrists[1]),root{};if(!gripmath::MainPose(right,attachment.handle.right,attachment.scale,root))return false;
 bool leftValid=input.hands[0].tracked&&Alive(wrists[0]);Vec3 candidate{};float distance=100;
 if(leftValid)gripmath::Nearest(attachment.handle,root,attachment.scale,Position(wrists[0]),candidate,distance);
 bool changed=grab.Update(input.hands[0].squeeze,leftValid,squeezeRoute.Consumed()&&distance<=grabRadius,candidate);
 if(grab.held){Pose steered{};if(!gripmath::Steer(right,attachment.handle.right,grab.point,Position(wrists[0]),attachment.scale,steered)||Length(gripmath::Point(steered,attachment.scale,grab.point)-Position(wrists[0]))>.35f){grab.Cancel();changed=true;}else{root=steered;support=true;}}
 if(changed){motionmelee::GripChanged();if(support){++grabs;vrstatus::Message("Two-hand grip | Release left squeeze to let go");}else ++releases;Log("Motion two-hand support=%d distance=%.3f",support,distance);}
 output[1]={right.position,Normalize(Mul(root.rotation,attachment.handle.right.rotation))};
 if(support)output[0]={gripmath::Point(root,attachment.scale,grab.point),Normalize(Mul(root.rotation,attachment.leftRotation))};
 return true;
}
bool Apply(void* rightWrist){
 if(!ReadyAttachment()||!Alive(rightWrist)||!Alive(attachment.root)||!Alive(attachment.slot))return false;
 Pose root{};if(!gripmath::MainPose(World(rightWrist),attachment.handle.right,attachment.scale,root))return false;
 // Rigid weapon entities are consumed after native LateUpdate, while arm
 // skinning is already captured here. Preserve one root for both stages.
 if(!Pin(root)||!renderPose.Save(Frame(),root)){renderPose.Clear();return false;}++pins;return true;
}
bool PinForRender(){
 Pose root{};if(!ReadyAttachment()||!motioncontrols::InputReady()||motioncontrols::CalibrationBlocksInput()){renderPose.Clear();return false;}
 if(!renderPose.Select(Frame(),root))return false;
 if(!Pin(root)){renderPose.Clear();return false;}++renderPins;return true;
}
bool ReservesLeftSqueeze(){return inputReserved&&contextAt&&GetTickCount64()-contextAt<250;}
bool SupportsWeapon(void* weapon){return weapon&&weapon==attachment.weapon&&ReadyAttachment();}
bool SupportHeld(){return grab.held&&ReadyAttachment();}
bool TrackingPose(const Pose hands[2],Quat wristOffset,Pose& output){return SupportHeld()&&gripmath::TrackingWrist(hands[1],hands[0],wristOffset,attachment.handle,grab.point,attachment.scale,output);}
void Report(){Log("Motion two-hand enabled=%d ready=%d weapon=%d lower=%.3f support=%d pins=%llu grabs=%llu releases=%llu refused=%llu gate=%s reserveLeft=%d renderPins=%llu rootErrorMax=%.6f nativeCache=%zu nativeCaptures=%llu cacheHits=%llu",enabled,available,attachment.weapon!=nullptr,attachment.handle.shift,grab.held,pins,grabs,releases,refused,lastGate,ReservesLeftSqueeze(),renderPins,rootErrorMax,nativeDefaults.size(),nativeCaptures,cacheHits);pins=grabs=releases=refused=renderPins=nativeCaptures=cacheHits=0;rootErrorMax=0;}
}
