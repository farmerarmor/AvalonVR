#include "MotionAim.h"
#include "MotionControls.h"
#include "MotionShotData.h"
#include "MotionThrow.h"
#include "Il2Cpp.h"
#include <MinHook.h>
#include <string>
#include <cctype>
#include <atomic>
namespace motionaim {namespace {
void*(*original)(const motionshot::Data*,const Vec3*,void*,void*);bool installed{},simpleReady{};std::atomic<uint64_t> seen{},redirected{},other{},simpleSeen{},simpleRedirected{};void* getHero{};
void(*simpleOriginal)(void*,void*,void*,void*);void(*velocityOriginal)(void*,const Vec3*,const void*,void*);void(*homingVelocityOriginal)(void*,const Vec3*,const void*,void*);
void(*bowLaunchOriginal)(void*,void*,const Vec3*,float,void*,const void*,void*);
void* bowOwnerGetter{};void* getComponent{};void* projectileClass{};bool bowReady{};
std::atomic<uint64_t> bowSeen{},bowRedirected{};thread_local bool activeBow{};
void* shooterField{};void* slotField{};thread_local void* activeProjectile{};thread_local unsigned activeHand{};thread_local unsigned velocityDepth{};
void BowLaunch(void* self,void* object,const Vec3* velocity,float strength,void* firePoint,const void* offset,void* method){
    ++bowSeen;
    auto previous=activeProjectile;auto previousHand=activeHand;bool previousBow=activeBow;
    if(bowReady&&object&&motioncontrols::OnGameThread()){
        auto hero=il::Invoke(getHero);auto owner=il::Invoke(bowOwnerGetter,self);
        Vec3 origin{},direction{},up{};
        if(hero&&owner==hero&&motioncontrols::BowAim(origin,direction,up)){
            void* args[]={il::type_get_object(il::class_get_type(projectileClass))};
            void* exception{};auto projectile=il::runtime_invoke(getComponent,object,args,&exception);
            if(projectile&&!exception){activeProjectile=projectile;activeHand=0;activeBow=true;}
        }
    }
    bowLaunchOriginal(self,object,velocity,strength,firePoint,offset,method);
    activeProjectile=previous;activeHand=previousHand;activeBow=previousBow;
}
std::string Slot(const motionshot::Data* data){void* object{};memcpy(&object,data->data()+104,sizeof(object));if(!object)return {};void* text{};for(auto c=((il::Object*)object)->klass;c;c=il::class_get_parent(c))if(auto f=il::class_get_field_from_name(c,"<EnumName>k__BackingField")){il::field_get_value(object,f,&text);break;}if(!text)return {};auto p=(char*)text;int n=*(int*)(p+16);if(n<0||n>100)return {};auto chars=(wchar_t*)(p+20);std::string out;for(int i=0;i<n;++i)if(chars[i]<128)out+=char(std::tolower(char(chars[i])));return out;}
unsigned HandForSlot(void* slot){motionshot::Data data{};memcpy(data.data()+104,&slot,sizeof(slot));auto name=Slot(&data);return name.find("offhand")!=std::string::npos||name.find("lefthand")!=std::string::npos?0:1;}
void Simple(void* self,void* object,void* projectile,void* method){++simpleSeen;auto previous=activeProjectile;auto previousHand=activeHand;bool previousBow=activeBow;void* owner{};void* slot{};
 if(simpleReady&&motioncontrols::OnGameThread()){il::field_get_value(self,shooterField,&owner);auto hero=il::Invoke(getHero);if(owner==hero&&hero){Vec3 origin{},direction{},up{};il::field_get_value(self,slotField,&slot);auto hand=HandForSlot(slot);if(motioncontrols::AimHand(hand,origin,direction,up)){activeProjectile=projectile;activeHand=hand;activeBow=false;}}}
 simpleOriginal(self,object,projectile,method);activeProjectile=previous;activeHand=previousHand;activeBow=previousBow;
}
template<bool Homing>void Velocity(void* self,const Vec3* velocity,const void* offset,void* method){auto forward=Homing?homingVelocityOriginal:velocityOriginal;
 if(simpleReady&&self==activeProjectile&&velocityDepth==0&&velocity&&motioncontrols::OnGameThread()){
  Vec3 origin{},direction{},up{},changed{};auto speed=motionmath::Length(*velocity);
  bool aimed=activeBow?motioncontrols::BowAim(origin,direction,up):motioncontrols::AimHand(activeHand,origin,direction,up);
  if(aimed&&motionshot::RedirectVelocity(*velocity,direction,changed)){
   auto transform=il::Call(self,"get_transform");void* args[]={&origin};void* exception{};auto set=transform?il::Find(((il::Object*)transform)->klass,"set_position",1):nullptr;if(set)il::runtime_invoke(set,transform,args,&exception);
   if(set&&!exception){alignas(16) std::array<uint8_t,72> noOffset{};++velocityDepth;forward(self,&changed,noOffset.data(),method);--velocityDepth;if(activeBow)++bowRedirected;else ++simpleRedirected;Log("Motion %s redirected hand=%u speed=%.3f origin=(%.3f %.3f %.3f) direction=(%.3f %.3f %.3f)",activeBow?"bow":"simple spell",activeHand,speed,origin.x,origin.y,origin.z,direction.x,direction.y,direction.z);return;}
  }
 }forward(self,velocity,offset,method);
}
void* Shoot(const motionshot::Data* data,const Vec3* direction,void* parent,void* method){++seen;if(data&&direction&&motioncontrols::OnGameThread()){
 void* owner{};memcpy(&owner,data->data(),sizeof(owner));auto hero=il::Invoke(getHero);if(owner==hero&&hero){auto slot=Slot(data);unsigned hand=slot.find("offhand")!=std::string::npos||slot.find("lefthand")!=std::string::npos?0:1;Vec3 origin{},aim{},up{};alignas(16) motionshot::Data copy{};
  if(motioncontrols::AimHand(hand,origin,aim,up)&&motionshot::Redirect(*data,(uintptr_t)hero,origin,aim,up,copy)){++redirected;Log("Motion player shot hand=%u slot=%s origin=(%.3f %.3f %.3f) direction=(%.3f %.3f %.3f)",hand,slot.c_str(),origin.x,origin.y,origin.z,aim.x,aim.y,aim.z);return original(&copy,&aim,parent,method);}
 }else ++other;
 }return original(data,direction,parent,method);}
bool Field(void* cls,const char* name,size_t offset,const char* type){auto mod=GetModuleHandleW(L"GameAssembly.dll");auto get=(void*(*)(void*))GetProcAddress(mod,"il2cpp_field_get_type");auto f=cls?il::class_get_field_from_name(cls,name):nullptr;return f&&get&&il::field_get_offset(f)==offset&&!strcmp(il::type_get_name(get(f)),type);}
}
bool Install(){auto mod=GetModuleHandleW(L"GameAssembly.dll");auto vg=il::Class("Awaken.TG.Main.VisualGraphUtils","VGUtils");auto nested=(void*(*)(void*,void**))GetProcAddress(mod,"il2cpp_class_get_nested_types");auto size=(int(*)(void*,uint32_t*))GetProcAddress(mod,"il2cpp_class_value_size");void* params{};void* it{};while(vg&&nested){auto c=nested(vg,&it);if(!c)break;if(!strcmp(il::class_get_name(c),"ShootParams")){params=c;break;}}uint32_t align{};
 bool okay=params&&size&&size(params,&align)==136&&Field(params,"shooter",16,"Awaken.TG.Main.Character.ICharacter")&&Field(params,"startPosition",80,"UnityEngine.Vector3")&&Field(params,"upDirection",92,"UnityEngine.Vector3")&&Field(params,"projectileSlotType",120,"Awaken.TG.Main.Heroes.Items.EquipmentSlotType");
 void* method{};it=nullptr;while(vg){auto m=il::class_get_methods(vg,&it);if(!m)break;if(strcmp(il::method_get_name(m),"ShootProjectile")||il::method_get_param_count(m)!=3)continue;if(!strcmp(il::type_get_name(il::method_get_param(m,0)),"Awaken.TG.Main.VisualGraphUtils.VGUtils.ShootParams")&&!strcmp(il::type_get_name(il::method_get_param(m,1)),"UnityEngine.Vector3")&&!strcmp(il::type_get_name(il::method_get_param(m,2)),"UnityEngine.Transform"))method=m;}
 auto p=method?((il::Method*)method)->pointer:nullptr;const uint8_t prefix[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x4c,0x89,0x74,0x24,0x20};getHero=il::Find("Awaken.TG.Main.Heroes","Hero","get_Current",0);okay=okay&&getHero&&p&&(uintptr_t)p-(uintptr_t)mod==0x6d96500&&!memcmp(p,prefix,sizeof(prefix));
 if(okay){auto c=MH_CreateHook(p,&Shoot,(void**)&original),e=c==MH_OK?MH_EnableHook(p):MH_ERROR_NOT_CREATED;installed=c==MH_OK&&e==MH_OK;Log("Motion canonical projectile hook=%d/%d layout=136; player owner only",c,e);}else Log("Motion canonical projectile validation failed; controller aim remains unavailable");
 auto simple=il::Class("Awaken.TG.Main.AI.Fights.Projectiles","ConfigureShotProjectileSimple");shooterField=simple?il::class_get_field_from_name(simple,"_shooter"):nullptr;slotField=simple?il::class_get_field_from_name(simple,"_slotType"):nullptr;auto nullable=simple?il::class_get_field_from_name(simple,"_offsetParams"):nullptr;auto fieldType=(void*(*)(void*))GetProcAddress(mod,"il2cpp_field_get_type");auto classFromType=(void*(*)(void*))GetProcAddress(mod,"il2cpp_class_from_type");auto nullableClass=nullable&&fieldType&&classFromType?classFromType(fieldType(nullable)):nullptr;
 bool layout=installed&&size&&nullableClass&&size(nullableClass,&align)==72&&Field(simple,"_shooter",32,"Awaken.TG.Main.Character.ICharacter")&&Field(simple,"_slotType",40,"Awaken.TG.Main.Heroes.Items.EquipmentSlotType")&&Field(simple,"_projectileVelocity",16,"UnityEngine.Vector3");
 auto hook=[&](const char* cls,const char* name,uintptr_t rva,const uint8_t* prefix,size_t length,void* replacement,void** trampoline){auto c=il::Class("Awaken.TG.Main.AI.Fights.Projectiles",cls);auto m=c?il::Find(c,name,2):nullptr;auto pointer=m?((il::Method*)m)->pointer:nullptr;bool apply=!strcmp(name,"ApplyToProjectile");bool signature=m&&!strcmp(il::type_get_name(il::method_get_param(m,0)),apply?"UnityEngine.GameObject":"UnityEngine.Vector3")&&!strcmp(il::type_get_name(il::method_get_param(m,1)),apply?"Awaken.TG.Main.AI.Fights.Projectiles.Projectile":"System.Nullable<Awaken.TG.Main.AI.Fights.Projectiles.ProjectileOffsetData>");if(!layout||!signature||!pointer||(uintptr_t)pointer-(uintptr_t)mod!=rva||memcmp(pointer,prefix,length))return false;auto a=MH_CreateHook(pointer,replacement,trampoline),b=a==MH_OK?MH_EnableHook(pointer):MH_ERROR_NOT_CREATED;Log("Motion simple projectile %s hook=%d/%d",cls,a,b);return a==MH_OK&&b==MH_OK;};
 const uint8_t s[]={0x40,0x56,0x57,0x48,0x81,0xec,0xb8,0,0,0},v[]={0x40,0x55,0x53,0x57,0x41,0x57},h[]={0x48,0x8b,0xc4,0x48,0x89,0x58,0x10,0x56};
 simpleReady=hook("ConfigureShotProjectileSimple","ApplyToProjectile",0x77f9de0,s,sizeof(s),(void*)&Simple,(void**)&simpleOriginal)&&hook("DamageDealingProjectile","SetVelocityAndForward",0x77e6830,v,sizeof(v),(void*)&Velocity<false>,(void**)&velocityOriginal)&&hook("HomingProjectile","SetVelocityAndForward",0x77ef150,h,sizeof(h),(void*)&Velocity<true>,(void**)&homingVelocityOriginal);
 auto bowClass=il::Class("Awaken.TG.Main.Animations.FSM.Heroes.Machines","BowFSM");
 auto bowMethod=il::Find(bowClass,"FireProjectileInternal",5);
 bowOwnerGetter=il::Find(bowClass,"get_ParentModel",0);
 auto returnType=reinterpret_cast<void*(*)(void*)>(GetProcAddress(mod,"il2cpp_method_get_return_type"));
 auto methodFlags=reinterpret_cast<uint32_t(*)(void*,uint32_t*)>(GetProcAddress(mod,"il2cpp_method_get_flags"));
 uint32_t implementation{};
 projectileClass=il::Class("Awaken.TG.Main.AI.Fights.Projectiles","Projectile");
 auto objectClass=il::Class("UnityEngine","GameObject");it=nullptr;
 while(objectClass){
  auto candidate=il::class_get_methods(objectClass,&it);if(!candidate)break;
  if(!strcmp(il::method_get_name(candidate),"GetComponent")&&il::method_get_param_count(candidate)==1&&
     !strcmp(il::type_get_name(il::method_get_param(candidate,0)),"System.Type"))getComponent=candidate;
 }
 const char* bowTypes[]={"UnityEngine.GameObject","UnityEngine.Vector3","System.Single","UnityEngine.Transform","System.Nullable<Awaken.TG.Main.AI.Fights.Projectiles.ProjectileOffsetData>"};
 bool bowLayout=simpleReady&&bowMethod&&bowOwnerGetter&&getComponent&&projectileClass&&returnType&&methodFlags&&
     !(methodFlags(bowMethod,&implementation)&0x10)&&
     !strcmp(il::type_get_name(returnType(bowOwnerGetter)),"Awaken.TG.Main.Heroes.Hero")&&
     reinterpret_cast<uintptr_t>(static_cast<il::Method*>(bowOwnerGetter)->pointer)-reinterpret_cast<uintptr_t>(mod)==0xeadc90;
 for(unsigned i=0;bowLayout&&i<5;++i)bowLayout=!strcmp(il::type_get_name(il::method_get_param(bowMethod,i)),bowTypes[i]);
 auto bowTarget=bowMethod?static_cast<il::Method*>(bowMethod)->pointer:nullptr;
 constexpr uint8_t bowPrefix[]={0x48,0x8b,0xc4,0x48,0x89,0x58,0x08,0x48,0x89,0x70,0x20,0x4c,0x89,0x40,0x18};
 if(bowLayout&&bowTarget&&reinterpret_cast<uintptr_t>(bowTarget)-reinterpret_cast<uintptr_t>(mod)==0x72923b0&&!memcmp(bowTarget,bowPrefix,sizeof(bowPrefix))){
  auto create=MH_CreateHook(bowTarget,&BowLaunch,reinterpret_cast<void**>(&bowLaunchOriginal));
  auto enable=create==MH_OK?MH_EnableHook(bowTarget):MH_ERROR_NOT_CREATED;
  bowReady=create==MH_OK&&enable==MH_OK;
  Log("Motion BowFSM left-hand launch hook=%d/%d ready=%d",create,enable,bowReady);
 }else Log("Motion BowFSM left-hand launch unavailable");
 if(installed)motionthrow::Install();
 Log("Motion simple projectile redirect ready=%d nullableOffset=72; configuration owner scope only",simpleReady);return installed;
}
void Report(){Log("Motion projectiles available=%d seen=%llu playerRedirected=%llu otherOwners=%llu simpleReady=%d simpleSeen=%llu simpleRedirected=%llu bowReady=%d bowSeen=%llu bowRedirected=%llu",installed,seen.exchange(0),redirected.exchange(0),other.exchange(0),simpleReady,simpleSeen.exchange(0),simpleRedirected.exchange(0),bowReady,bowSeen.exchange(0),bowRedirected.exchange(0));motionthrow::Report();}
}
