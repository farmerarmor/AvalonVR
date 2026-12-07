#include "LightingDiagnostics.h"
#include "Il2Cpp.h"
#include <array>
#include <string>
namespace {
bool attempted{},ready{};void* settingsField{};void* maskField{};int mode{};
const char* features[]={nullptr,"SSR","Volumetrics","Bloom","SSAO","ScreenSpaceShadows","LowResTransparent"};
const char* titles[]={nullptr,"Lighting test: SSR disabled","Lighting test: volumetrics disabled","Lighting test: bloom disabled","Lighting test: SSAO disabled","Lighting test: screen-space shadows disabled","Lighting test: low-resolution transparency disabled"};
int indices[7]{};
constexpr size_t settingsSize=72,maskSize=16;
bool Bit(const void* data,int index){return (((const uint8_t*)data)[index/8]&(1u<<(index%8)))!=0;}
void Bit(void* data,int index,bool value){auto& byte=((uint8_t*)data)[index/8];auto mask=(uint8_t)(1u<<(index%8));byte=value?byte|mask:byte&~mask;}
bool Initialize(){
 if(attempted)return ready;attempted=true;
 auto mod=GetModuleHandleW(L"GameAssembly.dll");auto size=(int(*)(void*,uint32_t*))GetProcAddress(mod,"il2cpp_class_value_size");
 auto fs=il::Class("UnityEngine.Rendering.HighDefinition","FrameSettings"),ms=il::Class("UnityEngine.Rendering.HighDefinition","FrameSettingsOverrideMask"),hd=il::Class("UnityEngine.Rendering.HighDefinition","HDAdditionalCameraData"),en=il::Class("UnityEngine.Rendering.HighDefinition","FrameSettingsField");
 uint32_t alignment{};if(!size||!fs||!ms||!hd||!en||size(fs,&alignment)!=settingsSize||size(ms,&alignment)!=maskSize){Log("Lighting comparison layout validation failed");return false;}
 auto bits=il::class_get_field_from_name(fs,"bitDatas"),mask=il::class_get_field_from_name(ms,"mask");
 settingsField=il::class_get_field_from_name(hd,"m_RenderingPathCustomFrameSettings");maskField=il::class_get_field_from_name(hd,"renderingPathCustomFrameSettingsOverrideMask");
 if(!bits||!mask||!settingsField||!maskField||il::field_get_offset(bits)!=sizeof(il::Object)||il::field_get_offset(mask)!=sizeof(il::Object)){Log("Lighting comparison bit layout validation failed");return false;}
 for(int i=1;i<7;++i){auto f=il::class_get_field_from_name(en,features[i]);if(!f)return false;il::field_static_get_value(f,&indices[i]);if(indices[i]<0||indices[i]>=128)return false;Log("Lighting test mode=%d feature=%s enum=%d",i,features[i],indices[i]);}
 ready=true;Log("Lighting comparison ready settingsSize=%zu maskSize=%zu; live config only",settingsSize,maskSize);return true;
}
template<class T>T Field(void* o,const char* name){if(o)for(auto c=((il::Object*)o)->klass;c;c=il::class_get_parent(c))if(auto f=il::class_get_field_from_name(c,name)){T v{};il::field_get_value(o,f,&v);return v;}return {};}
void Volume(void* stack,const char* name){
 if(!stack)return;auto cls=il::Class("UnityEngine.Rendering.HighDefinition",name);if(!cls)return;void* method{};for(auto c=((il::Object*)stack)->klass;c&&!method;c=il::class_get_parent(c)){void* it{};while(auto m=il::class_get_methods(c,&it))if(!strcmp(il::method_get_name(m),"GetComponent")&&il::method_get_param_count(m)==1&&!strcmp(il::type_get_name(il::method_get_param(m,0)),"System.Type")){method=m;break;}}
 if(!method)return;void* args[]={il::type_get_object(il::class_get_type(cls))};auto component=il::Invoke(method,stack,args);Log("Eye volume %s object=%p active=%d",name,component,Field<bool>(component,"active"));if(!component)return;
 for(auto key:{"intensity","enabled","enable","enableVolumetricFog","fullResolutionSS","m_FullResolution","depthBufferThickness","m_MaximumRadiusInPixels"}){void* field=il::class_get_field_from_name(cls,key);if(!field)continue;void* parameter{};il::field_get_value(component,field,&parameter);if(!parameter)continue;auto type=il::class_get_name(((il::Object*)parameter)->klass);auto v=il::Call(parameter,"get_value");if(strstr(type,"BoolParameter"))Log(" Eye volume %s.%s=%d",name,key,il::Value<bool>(v));else if(strstr(type,"FloatParameter"))Log(" Eye volume %s.%s=%f",name,key,il::Value<float>(v));else if(strstr(type,"IntParameter"))Log(" Eye volume %s.%s=%d",name,key,il::Value<int>(v));}
}
}
bool lighting::Tick(){
 static uint64_t nextRead{};auto now=GetTickCount64();if(now<nextRead)return false;nextRead=now+250;
 auto ini=modulePath.parent_path()/L"AvalonVR.ini";int requested=GetPrivateProfileIntW(L"Diagnostics",L"EffectTest",0,ini.c_str());if(requested<0||requested>=7)requested=0;
 if(requested==mode||!Initialize())return false;mode=requested;Log("Lighting EffectTest=%d feature=%s disabled; native input unchanged",mode,mode?features[mode]:"none");return true;
}
const char* lighting::TestTitle(){return titles[mode];}
void lighting::Apply(void* hd){
 if(!mode||!hd||!Initialize())return;
 // Source CopyTo refreshes these dedicated-eye values each frame. Change only
 // one feature bit and its override bit, preserving all other overrides.
 std::array<uint8_t,settingsSize> settings{};std::array<uint8_t,maskSize> mask{};
 il::field_get_value(hd,settingsField,settings.data());il::field_get_value(hd,maskField,mask.data());Bit(settings.data(),indices[mode],false);Bit(mask.data(),indices[mode],true);
 il::field_set_value(hd,settingsField,settings.data());il::field_set_value(hd,maskField,mask.data());bool yes=true;il::Set(hd,"customRenderingSettings",&yes);
}
void lighting::Report(void* hd,int eye){
 if(!hd||!Initialize())return;std::array<uint8_t,settingsSize> settings{};auto cls=((il::Object*)hd)->klass;auto field=il::class_get_field_from_name(cls,"<frameSettings>k__BackingField");if(!field){Log("Eye %d effective feature field unavailable",eye);return;}il::field_get_value(hd,field,settings.data());
 auto en=il::Class("UnityEngine.Rendering.HighDefinition","FrameSettingsField");
 for(auto name:{"SSR","SSAO","SSGI","ScreenSpaceShadows","ContactShadows","Bloom","Volumetrics","LowResTransparent","AsymmetricProjection","CustomPass","CustomPostProcess"}){auto f=il::class_get_field_from_name(en,name);if(!f)continue;int index{};il::field_static_get_value(f,&index);if(index>=0&&index<128)Log("Eye %d effective feature %s=%d EffectTest=%d",eye,name,Bit(settings.data(),index),mode);}
 auto stack=il::Call(hd,"get_volumeStack");Log("Eye %d volumeStack=%p",eye,stack);
 for(auto name:{"Bloom","Fog","ScreenSpaceReflection","ScreenSpaceAmbientOcclusion","GlobalIllumination"})Volume(stack,name);
}
