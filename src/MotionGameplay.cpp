#include "SettingsMenu.h"
#include "MotionGameplay.h"
#include "MotionControls.h"
#include "MotionInput.h"
#include "MotionButtons.h"
#include "MotionGamepad.h"
#include "MotionGuard.h"
#include "MotionGrip.h"
#include "MotionCombat.h"
#include "MotionInputPolicy.h"
#include "Il2Cpp.h"
#include "StereoCamera.h"
#include <MinHook.h>
#include <array>
#include <string>
#include <algorithm>
namespace motiongame {namespace {
struct Binding {const char* name;int id{-1};void* action{};uintptr_t root{};motionbuttons::Button state;};
enum Key {Attack,Heavy,Block,Jump,Interact,Weapon,Inventory,Sprint,Crouch,Menu,Accept,Cancel,Count};
Binding bindings[Count]={{"Attack"},{"AttackHeavy"},{"Block"},{"Jump"},{"Interact"},{"ToggleWeapon"},{"Inventory"},{"Sprint"},{"Crouch"},{"Menu"},{"Accept"},{"Cancel"}};
bool installed{},enabled{},resolved{},attempted{};int frame{-1},deliveredFrame{-1};uint64_t configAt{},polls{},events{},axes{};void* player{};uintptr_t playerRoot{};
bool xbox{};
motionbuttons::RightStickChord rightStickChord;
motionbuttons::MenuPress menuPress[2];
motionbuttons::VerticalActions verticalActions;
motionbuttons::ChordOutput chord;
bool xboxBackendReady{},xboxBackendFailed{};
bool Injecting(){return motionpolicy::InputEnabled(motioncontrols::Enabled(),enabled);}
void* frameMethod{};int(*frameCount)(void*);int(*getId)(void*,void*);void* idMethod{};void* createButton{};void* deliver{};bool inDispatch{};thread_local bool gamepadScope{},insideStringAxis{};
float moveX{},moveY{},turnX{},turnY{};int axisIds[4]{-1,-1,-1,-1};
void(*uiOriginal)(void*,float,void*);void(*rotationOriginal)(void*,float,void*);int(*activeDeviceOriginal)(void*);void* sensitivityField{};void* speedMultiplierField{};float turnSpeed{120};uint64_t nativeTurns{};
std::string String(void* object){if(!object)return {};auto p=(char*)object;int n=*(int*)(p+16);if(n<0||n>128)return {};auto chars=(wchar_t*)(p+20);std::string out;for(int i=0;i<n;++i)out+=chars[i]<128?char(chars[i]):'?';return out;}
void* Exact(void* cls,const char* name,std::initializer_list<const char*> types){for(;cls;cls=il::class_get_parent(cls)){void* it{};while(auto m=il::class_get_methods(cls,&it)){if(strcmp(il::method_get_name(m),name)||il::method_get_param_count(m)!=types.size())continue;bool okay=true;unsigned i{};for(auto t:types)okay&=!strcmp(il::type_get_name(il::method_get_param(m,i++)),t);if(okay)return m;}}return nullptr;}
bool Invoke(void* method,void* object,void** args){if(!method)return false;void* exception{};il::runtime_invoke(method,object,args,&exception);if(exception)Log("Motion game invocation failed method=%s exception=%p",il::method_get_name(method),exception);return !exception;}
bool PrepareXboxBackend(){
    if(!xbox||xboxBackendReady||xboxBackendFailed)return true;
    auto ready=il::Find("Rewired","ReInput","get_isReady",0);
    if(!il::Value<bool>(il::Invoke(ready)))return false;
    auto config=il::Invoke(il::Find("Rewired","ReInput","get_configuration",0));
    auto cls=config?static_cast<il::Object*>(config)->klass:nullptr;
    auto getXInput=Exact(cls,"get_useXInput",{});
    auto getWGI=Exact(cls,"get_useWindowsGamingInput",{});
    auto setXInput=Exact(cls,"set_useXInput",{"System.Boolean"});
    auto setWGI=Exact(cls,"set_useWindowsGamingInput",{"System.Boolean"});
    auto helperClass=il::Class("Awaken.TG.Main.Utility.UI","RewiredHelper");
    auto resetControllerCache=Exact(helperClass,"EDITOR_RuntimeReset",{});
    auto module=reinterpret_cast<uintptr_t>(GetModuleHandleW(L"GameAssembly.dll"));
    auto matches=[&](void* method,uintptr_t rva){return method&&reinterpret_cast<uintptr_t>(static_cast<il::Method*>(method)->pointer)-module==rva;};
    if(!config||!matches(getXInput,0x60f5420)||!matches(getWGI,0x60f5a50)||
       !matches(setXInput,0x60f5570)||!matches(setWGI,0x60f5ba0)||!matches(resetControllerCache,0x6f63940)){
        xboxBackendFailed=true;
        Log("Motion Xbox native backend configuration unavailable");
        return true;
    }
    bool xinput=il::Value<bool>(il::Invoke(getXInput,config));
    bool wgi=il::Value<bool>(il::Invoke(getWGI,config));
    if(!xinput||wgi){
        // Rewired recreates its controllers and Players when either setting changes.
        // Resolve the native Player and Actions on the following UI update.
        bool value=!xinput;void* args[]={&value};
        bool success=Invoke(xinput?setWGI:setXInput,config,args);
        // The game retains the active Controller across a Rewired reset. Its
        // native cache reset releases that reference before UI polling resumes.
        if(success)success=Invoke(resetControllerCache,nullptr,nullptr);
        xboxBackendFailed=!success;
        Log("Motion Xbox native backend useXInput=%d useWindowsGamingInput=%d requested=%s success=%d",xinput,wgi,xinput?"WindowsGamingInput OFF":"XInput ON",success);
        return false;
    }
    xboxBackendReady=true;
    auto controllers=il::Invoke(il::Find("Rewired","ReInput","get_controllers",0));
    Log("Motion Xbox native backend ready=1 useXInput=1 useWindowsGamingInput=0 joysticks=%d",il::Value<int>(il::Call(controllers,"get_joystickCount")));
    return true;
}
bool Resolve(){if(attempted)return resolved;attempted=true;
 auto getMapping=il::Find("Rewired","ReInput","get_mapping",0);auto mapping=il::Invoke(getMapping);auto all=il::Call(mapping,"get_Actions");int count=il::Value<int>(il::Call(all,"get_Count"));if(count<1||count>512)return false;
 for(int i=0;i<count;++i){void* args[]={&i};auto action=il::Call(all,"get_Item",1,args);auto name=String(il::Call(action,"get_name"));auto id=il::Value<int>(il::Call(action,"get_id"));for(auto& b:bindings)if(name==b.name){b.id=id;b.action=action;b.root=il::gchandle_new(action,false);}const char* axisNames[]={"Horizontal","Vertical","CameraHorizontal","CameraVertical"};for(unsigned a=0;a<4;++a)if(name==axisNames[a])axisIds[a]=id;}
 auto getter=il::Find("Awaken.TG.Main.Utility.UI","RewiredHelper","get_Player",0);player=il::Invoke(getter);if(player)playerRoot=il::gchandle_new(player,false);
 auto eventClass=il::Class("Awaken.TG.MVC.UI.Events","UIAction");createButton=Exact(eventClass,"CreateButton",{"Awaken.TG.MVC.UI.GameUI","Awaken.TG.MVC.UI.UIPosition","Rewired.Player","Rewired.InputAction","Awaken.TG.MVC.UI.Events.InputActionData"});
 deliver=Exact(il::Class("Awaken.TG.MVC.UI","GameUI"),"DeliverReInputEvent",{"Rewired.InputAction","Awaken.TG.MVC.UI.Events.UIAction"});
 auto data=il::Class("Awaken.TG.MVC.UI.Events","InputActionData");auto size=(int(*)(void*,uint32_t*))GetProcAddress(GetModuleHandleW(L"GameAssembly.dll"),"il2cpp_class_value_size");uint32_t align{};
 resolved=player&&getId(player,idMethod)==0&&createButton&&deliver&&data&&size&&size(data,&align)==24;for(auto& b:bindings)resolved&=b.id>=0&&b.root!=0;for(auto id:axisIds)resolved&=id>=0;
 Log("Motion native action mapping ready=%d player=%p axes=%d/%d/%d/%d",resolved,player,axisIds[0],axisIds[1],axisIds[2],axisIds[3]);for(auto& b:bindings)Log("Motion native action %s id=%d",b.name,b.id);return resolved;
}
SHORT XboxAxis(float value) {
    return std::isfinite(value) ? static_cast<SHORT>(std::lround(std::clamp(value,-1.f,1.f)*32767)) : 0;
}
BYTE XboxTrigger(float value) {
    return std::isfinite(value) ? static_cast<BYTE>(std::lround(std::clamp(value,0.f,1.f)*255)) : 0;
}

void TickXbox(const motioninput::Hand& l,const motioninput::Hand& r,bool left,bool right,bool play) {
    using motionbuttons::Dpad;
    XINPUT_GAMEPAD pad{};
    if(left&&right)switch (chord.dpad) {
        case Dpad::Left: pad.wButtons = XINPUT_GAMEPAD_DPAD_LEFT; break;
        case Dpad::Right: pad.wButtons = XINPUT_GAMEPAD_DPAD_RIGHT; break;
        case Dpad::Up: pad.wButtons = XINPUT_GAMEPAD_DPAD_UP; break;
        case Dpad::Down: pad.wButtons = XINPUT_GAMEPAD_DPAD_DOWN; break;
        case Dpad::Center: break;
    }
    if (left) {
        if (l.primary && !chord.suppressX) pad.wButtons |= XINPUT_GAMEPAD_X;
        if (l.secondary) pad.wButtons |= XINPUT_GAMEPAD_Y;
        if (l.squeeze > .55f && !motiongrip::ReservesLeftSqueeze()) pad.wButtons |= XINPUT_GAMEPAD_LEFT_SHOULDER;
        if (l.stickClick) pad.wButtons |= XINPUT_GAMEPAD_LEFT_THUMB;
        pad.bLeftTrigger = XboxTrigger(l.trigger);
        if (!chord.suppressLeftStick) {
            pad.sThumbLX = XboxAxis(l.stick.x);
            pad.sThumbLY = XboxAxis(l.stick.y);
        }
    }
    if (right) {
        if (r.primary) pad.wButtons |= XINPUT_GAMEPAD_A;
        if (r.secondary) pad.wButtons |= XINPUT_GAMEPAD_B;
        if (r.squeeze > .55f) pad.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
        if (chord.rightClick && !play) pad.wButtons |= XINPUT_GAMEPAD_RIGHT_THUMB;
        pad.bRightTrigger = XboxTrigger(r.trigger);
        if (!r.stickClick) {
            pad.sThumbRX = XboxAxis(r.stick.x);
            if (!play) pad.sThumbRY = XboxAxis(r.stick.y);
        }
    }
    motionpad::Publish(Injecting(),left||right,pad);
}

void Tick(){
    if(!installed||!motioncontrols::OnGameThread())return;
    settingsmenu::Tick();
    int nowFrame=frameCount(frameMethod);if(nowFrame==frame)return;frame=nowFrame;
    auto now=GetTickCount64();
    if(now>=configAt){
        configAt=now+1000;
        auto ini=modulePath.parent_path()/L"AvalonVR.ini";
        enabled=GetPrivateProfileIntW(L"MotionControls",L"GameInput",0,ini.c_str())!=0;
        turnSpeed=float(std::clamp(GetPrivateProfileIntW(L"MotionControls",L"TurnSpeedDegrees",120,ini.c_str()),30u,360u));
    }
    motioncontrols::TickCalibration();
    auto input=motioninput::Read();
    const auto& l=input.hands[0];const auto& r=input.hands[1];
    bool ui=Injecting()&&motioncontrols::InputReady(true);
    if(xbox){
        const bool valid=ui&&!motioncontrols::CalibrationBlocksInput();
        chord=rightStickChord.Update(valid&&r.tracked,r.stickClick,valid&&l.tracked,l.primary,l.stick.x,l.stick.y);
    }
    bool blocked=motioncontrols::CalibrationBlocksInput(),play=ui&&motioncontrols::InputReady()&&!blocked;
    bool left=ui&&!blocked&&l.tracked,right=ui&&!blocked&&r.tracked;
    auto combat=motioncombat::Update(play,input);auto filteredRight=r;if(play)filteredRight.trigger=combat.rightTrigger;
    motiongrip::InputContext(play&&right,input);
    turnX=play&&right&&!r.stickClick?motionbuttons::Axis(r.stick.x):0;
    bool values[Count]{};
    if(xbox){
        moveX=moveY=0;
        TickXbox(l,filteredRight,left,right,play);
        if(chord.recenter&&!blocked)RequestStereoRecenter();
        auto leftMenu=menuPress[0].Update(left,l.menu,now);
        auto rightMenu=menuPress[1].Update(right,r.menu,now);
        values[Menu]=leftMenu==motionbuttons::MenuAction::Pause||rightMenu==motionbuttons::MenuAction::Pause;
        values[Inventory]=!values[Menu]&&(leftMenu==motionbuttons::MenuAction::Inventory||rightMenu==motionbuttons::MenuAction::Inventory);
    }else{
        moveX=play&&left?motionbuttons::Axis(l.stick.x):0;
        moveY=play&&left?motionbuttons::Axis(l.stick.y):0;
        if(motioncontrols::CalibrationClickHeld(1))turnX=0;
        bool trigger=right&&filteredRight.trigger>.55f,heavy=right&&r.squeeze>.65f;
        values[Attack]=play&&trigger&&!heavy;values[Heavy]=play&&trigger&&heavy;values[Block]=play&&left&&l.trigger>.55f;
        values[Interact]=play&&right&&r.secondary;values[Weapon]=play&&left&&l.primary;
        values[Inventory]=left&&l.secondary;values[Sprint]=play&&left&&l.stickClick;
        values[Menu]=ui&&l.tracked&&l.menu;values[Accept]=!play&&right&&r.primary;values[Cancel]=!play&&right&&r.secondary;
    }
    auto vertical=verticalActions.Update(play&&right,r.stickClick||motioncontrols::CalibrationClickHeld(1),r.stick.x,r.stick.y);
    values[Jump]=vertical.jump;values[Crouch]=vertical.crouch;
    values[Block]=motionguard::Update(play)||combat.block||values[Block];values[Attack]=values[Attack]||combat.attack;
    for(unsigned i=0;i<Count;++i){
        if(!Injecting()||(blocked&&i!=Menu))bindings[i].state={};else bindings[i].state.Update(values[i],now);
    }
}
bool ThisPlayer(void* self){return installed&&self&&self==player&&motioncontrols::OnGameThread();}
Binding* Find(int id){for(auto& b:bindings)if(b.id==id)return &b;return nullptr;}
template<int Phase>bool(*buttonOriginal)(void*,int,void*);
template<int Phase>bool Button(void* self,int id,void* method){bool native=buttonOriginal<Phase>(self,id,method);if(!ThisPlayer(self))return native;Tick();if(settingsmenu::BlocksInput())return false;if(!Injecting())return native;if(motioncontrols::CalibrationBlocksInput()&&id!=bindings[Menu].id&&id!=bindings[Cancel].id)return false;auto b=Find(id);if(!b)return native;auto& s=b->state;bool value=Phase==0?s.held:Phase==1?s.down:Phase==2?s.up:Phase==3?s.longHeld:Phase==4?s.longDown:s.longUp;if(value)++polls;return native||value;}
template<int Raw>float(*axisOriginal)(void*,int,void*);
float VirtualAxis(int id){if(xbox)return 0;if(id==axisIds[0])return moveX;if(id==axisIds[1])return moveY;if(id==axisIds[2])return turnX;if(id==axisIds[3])return turnY;return 0;}
template<int Raw>float Axis(void* self,int id,void* method){float native=axisOriginal<Raw>(self,id,method);if(insideStringAxis||!ThisPlayer(self))return native;Tick();if(settingsmenu::BlocksInput())return 0;if(!Injecting())return native;if(motioncontrols::CalibrationBlocksInput())return 0;float value=VirtualAxis(id);if(value){++axes;return std::clamp(native+value,-1.f,1.f);}return native;}
template<int Raw>float(*stringAxisOriginal)(void*,void*,void*);
template<int Raw>float StringAxis(void* self,void* name,void* method){bool before=insideStringAxis;insideStringAxis=true;float native=stringAxisOriginal<Raw>(self,name,method);insideStringAxis=before;if(before||!ThisPlayer(self))return native;Tick();if(settingsmenu::BlocksInput())return 0;if(!Injecting())return native;if(motioncontrols::CalibrationBlocksInput())return 0;auto text=String(name);const char* names[]={"Horizontal","Vertical","CameraHorizontal","CameraVertical"};float value{};for(unsigned i=0;i<4;++i)if(text==names[i])value=VirtualAxis(axisIds[i]);if(value){++axes;return std::clamp(native+value,-1.f,1.f);}return native;}
void UIUpdate(void* self,float dt,void* method){
 Tick();if(Injecting()&&!PrepareXboxBackend())return;
 if(Injecting())Resolve();uiOriginal(self,dt,method);if(!Injecting()||!installed||!resolved||inDispatch||frame==deliveredFrame)return;deliveredFrame=frame;inDispatch=true;
 auto position=il::Call(self,"get_MousePosition");if(position)for(auto& b:bindings){if(!b.state.held&&!b.state.up)continue;
  struct Data {void* player;void* name;int id;int padding;}data{player,il::Call(b.action,"get_name"),b.id,0};static_assert(sizeof(Data)==24);void* args[]={self,il::object_unbox(position),player,b.action,&data};void* exception{};auto event=il::runtime_invoke(createButton,nullptr,args,&exception);
  if(exception){Log("Motion native UIAction creation failed action=%s",b.name);continue;}if(event){void* deliverArgs[]={b.action,event};if(Invoke(deliver,self,deliverArgs))++events;}
 }inDispatch=false;
}
void Rotation(void* self,float dt,void* method){bool before=gamepadScope;Tick();if(!Injecting()){rotationOriginal(self,dt,method);return;}if(motioncontrols::CalibrationFrozen())return;gamepadScope=installed&&motioncontrols::InputReady()&&std::abs(turnX)>.001f;float saved{},multiplier{};bool scoped=false;
 if(gamepadScope&&sensitivityField&&speedMultiplierField){il::field_get_value(self,sensitivityField,&saved);il::field_get_value(self,speedMultiplierField,&multiplier);if(std::isfinite(saved)&&std::isfinite(multiplier)&&multiplier>.01f&&multiplier<10000){float sensitivity=turnSpeed/multiplier;il::field_set_value(self,sensitivityField,&sensitivity);scoped=true;++nativeTurns;}}
 rotationOriginal(self,dt,method);if(scoped)il::field_set_value(self,sensitivityField,&saved);gamepadScope=before;}
int ActiveDevice(void* method){return gamepadScope?2:activeDeviceOriginal(method);}
bool Hook(void* method,uintptr_t rva,const uint8_t* prefix,size_t length,void* replacement,void** original){auto p=method?((il::Method*)method)->pointer:nullptr;if(!p||(uintptr_t)p-(uintptr_t)GetModuleHandleW(L"GameAssembly.dll")!=rva||memcmp(p,prefix,length))return false;auto c=MH_CreateHook(p,replacement,original),e=c==MH_OK?MH_EnableHook(p):MH_ERROR_NOT_CREATED;return c==MH_OK&&e==MH_OK;}
}
bool Install(){auto playerClass=il::Class("Rewired","Player");idMethod=il::Find(playerClass,"get_id",0);getId=idMethod?(decltype(getId))((il::Method*)idMethod)->pointer:nullptr;frameMethod=il::Find("UnityEngine","Time","get_frameCount",0);frameCount=frameMethod?(decltype(frameCount))((il::Method*)frameMethod)->pointer:nullptr;if(!getId||!frameCount)return false;
 const uint8_t p[]={0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x30};bool okay=true;
#define B(PHASE,NAME,RVA) okay=Hook(Exact(playerClass,NAME,{"System.Int32"}),RVA,p,sizeof(p),(void*)&Button<PHASE>,(void**)&buttonOriginal<PHASE>)&&okay
 B(0,"GetButton",0x60948d0);B(1,"GetButtonDown",0x6094a70);B(2,"GetButtonUp",0x6094c10);B(3,"GetButtonLongPress",0x6096e20);B(4,"GetButtonLongPressDown",0x6096fe0);B(5,"GetButtonLongPressUp",0x60971a0);
#undef B
 okay=Hook(Exact(playerClass,"GetAxis",{"System.Int32"}),0x609b2e0,p,sizeof(p),(void*)&Axis<0>,(void**)&axisOriginal<0>)&&okay;okay=Hook(Exact(playerClass,"GetAxisRaw",{"System.Int32"}),0x609b480,p,sizeof(p),(void*)&Axis<1>,(void**)&axisOriginal<1>)&&okay;
 okay=Hook(Exact(playerClass,"GetAxis",{"System.String"}),0x609b210,p,sizeof(p),(void*)&StringAxis<0>,(void**)&stringAxisOriginal<0>)&&okay;okay=Hook(Exact(playerClass,"GetAxisRaw",{"System.String"}),0x609b3b0,p,sizeof(p),(void*)&StringAxis<1>,(void**)&stringAxisOriginal<1>)&&okay;
 auto cameraClass=il::Class("Awaken.TG.Main.Heroes.Combat","HeroCamera");sensitivityField=cameraClass?il::class_get_field_from_name(cameraClass,"_sensitivity"):nullptr;speedMultiplierField=cameraClass?il::class_get_field_from_name(cameraClass,"_gamepadWorldCameraLookSpeedMultiplier"):nullptr;auto fieldType=(void*(*)(void*))GetProcAddress(GetModuleHandleW(L"GameAssembly.dll"),"il2cpp_field_get_type");okay=okay&&sensitivityField&&speedMultiplierField&&fieldType&&il::field_get_offset(sensitivityField)==152&&il::field_get_offset(speedMultiplierField)==52&&!strcmp(il::type_get_name(fieldType(sensitivityField)),"System.Single")&&!strcmp(il::type_get_name(fieldType(speedMultiplierField)),"System.Single");
 const uint8_t u[]={0x40,0x53,0x48,0x83,0xec,0x50,0x0f,0x10,0x81,0x8c,0,0,0},r[]={0x40,0x55,0x53,0x57,0x41,0x54,0x41,0x57},g[]={0x48,0x83,0xec,0x28,0x80,0x3d,0x1e,0x0a,0x41,0x05,0};
 okay=Hook(Exact(il::Class("Awaken.TG.MVC.UI","GameUI"),"OnUpdate",{"System.Single"}),0x78bad10,u,sizeof(u),(void*)&UIUpdate,(void**)&uiOriginal)&&okay;
 okay=Hook(Exact(il::Class("Awaken.TG.Main.Heroes.Combat","HeroCamera"),"WorldCameraRotation",{"System.Single"}),0x76c8bc0,r,sizeof(r),(void*)&Rotation,(void**)&rotationOriginal)&&okay;
 okay=Hook(Exact(il::Class("Awaken.TG.Main.Utility.UI","RewiredHelper"),"ActiveController",{}),0x6f639f0,g,sizeof(g),(void*)&ActiveDevice,(void**)&activeDeviceOriginal)&&okay;
 installed=okay;
 auto ini=modulePath.parent_path()/L"AvalonVR.ini";
 if(installed&&GetPrivateProfileIntW(L"MotionControls",L"XboxGamepad",1,ini.c_str())){
     xbox=motionpad::Install();
     if(xbox)motionpad::Publish(motionpolicy::InputEnabled(motioncontrols::Enabled(),GetPrivateProfileIntW(L"MotionControls",L"GameInput",0,ini.c_str())!=0),false,{});
 }
 Log("Motion native gameplay hooks ready=%d XboxGamepad=%d; normal menu action dispatcher, scoped gamepad yaw",installed,xbox);
 if(installed)motionguard::Install();
 return installed;
}
bool ModifierInUse(const motioninput::State& input){
    const auto& l=input.hands[0];
    return xbox&&Injecting()&&input.hands[1].stickClick&&(chord.modifierUsed||
        (l.tracked&&(l.primary||std::abs(l.stick.x)>=motionbuttons::DpadEngage||std::abs(l.stick.y)>=motionbuttons::DpadEngage)));
}
void Report(){Log("Motion native gameplay enabled=%d ready=%d mappings=%d buttonValues=%llu dispatched=%llu axes=%llu virtual=(%.3f %.3f %.3f) nativeGamepadTurns=%llu speed=%.1fdeg/s",enabled,installed,resolved,polls,events,axes,moveX,moveY,turnX,nativeTurns,turnSpeed);motionguard::Report();motioncombat::Report();if(xbox)motionpad::Report();struct V2 {float x,y;};auto hero=il::Invoke(il::Find("Awaken.TG.Main.Heroes","Hero","get_Current",0));auto input=il::Call(il::Call(hero,"get_VHeroController"),"get_Input");auto move=il::Value<V2>(il::Call(input,"get_MoveInput")),look=il::Value<V2>(il::Call(input,"get_LookInput"));Log("Motion native player fields move=(%.3f %.3f) look=(%.3f %.3f)",move.x,move.y,look.x,look.y);polls=events=axes=nativeTurns=0;}
}
