#include "MotionThrow.h"
#include "MotionThrowData.h"
#include "MotionControls.h"
#include "Il2Cpp.h"
#include <MinHook.h>
#include <atomic>
namespace motionthrow {namespace {
void(*original)(void*,void*);void* itemGetter{};void* ownerGetter{};void* heroGetter{};bool available{};
std::atomic<uint64_t> seen{},redirected{},declined{};
void Move(void* self,void* method){
 int phase{};if(self)memcpy(&phase,self,sizeof(phase));
 if(self&&phase==-1){++seen;
  if(available&&motioncontrols::OnGameThread()){
   void* element{};memcpy(&element,(uint8_t*)self+OwnerOffset,sizeof(element));
   auto item=element?il::Invoke(itemGetter,element):nullptr;auto owner=item?il::Invoke(ownerGetter,item):nullptr;auto hero=il::Invoke(heroGetter);
   Vec3 origin{},direction{},up{};
   if(hero&&owner==hero&&motioncontrols::AimHand(1,origin,direction,up)&&Redirect(self,(uintptr_t)owner,(uintptr_t)hero,origin,direction)){
    ++redirected;Log("Motion throwable redirected hand=1 origin=(%.3f %.3f %.3f) direction=(%.3f %.3f %.3f); initial launch snapshot",origin.x,origin.y,origin.z,direction.x,direction.y,direction.z);
   }else ++declined;
  }else ++declined;
 }
 original(self,method);
}
}
bool Install(){
 auto mod=GetModuleHandleW(L"GameAssembly.dll");auto nested=(void*(*)(void*,void**))GetProcAddress(mod,"il2cpp_class_get_nested_types");
 auto type=(void*(*)(void*))GetProcAddress(mod,"il2cpp_field_get_type");auto ret=(void*(*)(void*))GetProcAddress(mod,"il2cpp_method_get_return_type");
 auto size=(int(*)(void*,uint32_t*))GetProcAddress(mod,"il2cpp_class_value_size");auto valueType=(bool(*)(void*))GetProcAddress(mod,"il2cpp_class_is_valuetype");
 auto fromType=(void*(*)(void*))GetProcAddress(mod,"il2cpp_class_from_type");
 auto cls=il::Class("Awaken.TG.Main.Heroes.Items.Buffs","ItemThrowable");void* state{};void* it{};
 while(cls&&nested){auto candidate=nested(cls,&it);if(!candidate)break;if(!strcmp(il::class_get_name(candidate),"<Instantiate>d__19")){state=candidate;break;}}
 itemGetter=cls?il::Find(cls,"get_ParentModel",0):nullptr;ownerGetter=il::Find("Awaken.TG.Main.Heroes.Items","Item","get_Character",0);heroGetter=il::Find("Awaken.TG.Main.Heroes","Hero","get_Current",0);
 auto at=[&](void* m,uintptr_t rva){return m&&(uintptr_t)((il::Method*)m)->pointer-(uintptr_t)mod==rva;};
 auto field=[&](const char* name,size_t offset,const char* expected){auto f=state?il::class_get_field_from_name(state,name):nullptr;return f&&type&&il::field_get_offset(f)==offset&&!strcmp(il::type_get_name(type(f)),expected);};uint32_t align{};
 bool layout=state&&size&&valueType&&valueType(state)&&size(state,&align)==StateSize&&ret&&fromType&&
  at(itemGetter,0xeadc90)&&!strcmp(il::type_get_name(ret(itemGetter)),"Awaken.TG.Main.Heroes.Items.Item")&&
  at(ownerGetter,0x74a6560)&&!strcmp(il::type_get_name(ret(ownerGetter)),"Awaken.TG.Main.Character.ICharacter")&&heroGetter&&
  field("<>1__state",16,"System.Int32")&&field("<>4__this",32,"Awaken.TG.Main.Heroes.Items.Buffs.ItemThrowable")&&
  field("shotPosition",40,"UnityEngine.Vector3")&&field("velocity",52,"UnityEngine.Vector3")&&
  field("offsetData",64,"System.Nullable<Awaken.TG.Main.AI.Fights.Projectiles.ProjectileOffsetData>")&&field("itemRotation",136,"System.Nullable<UnityEngine.Quaternion>");
 if(layout){auto offset=il::class_get_field_from_name(state,"offsetData");auto rotation=il::class_get_field_from_name(state,"itemRotation");auto offsetClass=fromType(type(offset)),rotationClass=fromType(type(rotation));layout=offsetClass&&rotationClass&&size(offsetClass,&align)==72&&size(rotationClass,&align)==sizeof(NullableRotation);}
 auto m=state?il::Find(state,"MoveNext",0):nullptr;auto p=m?((il::Method*)m)->pointer:nullptr;
 const uint8_t prefix[]={0x48,0x8b,0xc4,0x48,0x89,0x58,0x10,0x48,0x89,0x48,0x08,0x56,0x57,0x41,0x54};
 if(layout&&at(m,0x7523030)&&!strcmp(il::type_get_name(ret(m)),"System.Void")&&p&&!memcmp(p,prefix,sizeof(prefix))){auto c=MH_CreateHook(p,&Move,(void**)&original);auto e=c==MH_OK?MH_EnableHook(p):MH_ERROR_NOT_CREATED;available=c==MH_OK&&e==MH_OK;Log("Motion throwable launch hook=%d/%d available=%d state=176; owner-scoped initial right-hand aim",c,e,available);}else Log("Motion throwable launch validation failed; native throws retained");
 return available;
}
void Report(){Log("Motion throwable ready=%d launches=%llu redirected=%llu nativeRetained=%llu",available,seen.exchange(0),redirected.exchange(0),declined.exchange(0));}
}
