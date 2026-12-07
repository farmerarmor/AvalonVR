#include "SettingsMenu.h"
#include "MotionInput.h"
#include "MotionControls.h"
#include "MotionMelee.h"
#include "Log.h"
#include <cassert>
namespace settingsmenu {bool Preview(int,const wchar_t*);void KeyboardPreview(bool,bool,unsigned);}
namespace {motioninput::State input;unsigned powerRequests{},handMask{},liveWrites{};bool gameplayReady=true,hooksInstalled=true;}
namespace motioninput {State Read(){return input;}}
namespace motioncontrols {void Calibrate(){}void CancelCalibration(const char*){}void RequestHandCalibration(unsigned mask){handMask=mask;}bool InputReady(bool){return gameplayReady;}bool Installed(){return hooksInstalled;}}
namespace motionmelee {void RequestPowerCalibration(){++powerRequests;}}
namespace motionguard {void Reset(){}}
void RequestStereoRecenter(){}
bool StereoMenuSetting(const char*,const char*,float&,bool write){if(write)++liveWrites;return false;}
namespace xr {bool MenuSetting(const char*,const char*,float&,bool){return false;}}
int wmain(int argc,wchar_t** argv){if(argc<2)return 2;modulePath=std::filesystem::absolute(argv[0]);
 if(!wcscmp(argv[1],L"--smoke")){using namespace settingsmenu;auto directory=modulePath.parent_path()/L"settings-menu-smoke";std::filesystem::create_directories(directory);modulePath=directory/L"fixture.exe";
  auto ini=directory/L"AvalonVR.ini";FILE* file{};_wfopen_s(&file,ini.c_str(),L"wb");assert(file);fputs("[MotionControls]\nGripDistanceCm=20\nBlockEnterCm=15\nBlockExitCm=19\n",file);fclose(file);
  auto tick=[](){Sleep(20);Tick();};auto confirm=[&](){input.hands[1].primary=true;tick();input.hands[1].primary=false;tick();};
  auto down=[&](){input.hands[0].stick.y=-1;tick();input.hands[0].stick.y=0;tick();};auto back=[&](){input.hands[1].secondary=true;tick();input.hands[1].secondary=false;tick();};
  input.focused=input.headTracked=true;for(auto& hand:input.hands)hand.tracked=true;
  auto open=[&](){input.hands[1].stickClick=input.hands[0].secondary=true;tick();assert(Active()&&BlocksInput());tick();assert(Active());input.hands[1].stickClick=input.hands[0].secondary=false;tick();tick();};
  open();std::vector<uint32_t> pixels;uint64_t revision{};assert(Image(pixels,revision)&&revision&&pixels.size()==size_t(Width)*Height);for(auto p:pixels)assert((p>>24)==255);auto before=revision;tick();Image(pixels,revision);assert(before==revision);
  // Sticks cannot launch calibration; A opens the category, then a NEW A
  // press starts it. Held confirm must not start repeated calibrations.
  input.hands[1].stick.x=1;tick();assert(!powerRequests);input.hands[1].stick.x=0;tick();
  input.hands[1].primary=true;tick();tick();assert(Active()&&!powerRequests);input.hands[1].primary=false;tick();gameplayReady=false;confirm();assert(Active()&&!powerRequests);gameplayReady=true;confirm();assert(!Active()&&powerRequests==1);tick();assert(!BlocksInput());
  open();down();confirm();down();input.hands[1].stick.x=1;tick();input.hands[1].stick.x=0;tick();assert(GetPrivateProfileIntW(L"MotionControls",L"GripDistanceCm",0,ini.c_str())==21&&liveWrites==1);back();assert(Active());back();assert(!Active()&&!BlocksInput());
  open();confirm();down();confirm();assert(!Active()&&handMask==1);tick();assert(!BlocksInput());
  // Cold-start enable is saved for restart; a hot disable applies live.
  hooksInstalled=false;unsigned writes=liveWrites;open();confirm();for(int i=0;i<5;++i)down();confirm();assert(GetPrivateProfileIntW(L"MotionControls",L"Enabled",-1,ini.c_str())==1&&liveWrites==writes);back();back();assert(!Active());
  hooksInstalled=true;open();confirm();for(int i=0;i<5;++i)down();confirm();assert(GetPrivateProfileIntW(L"MotionControls",L"Enabled",-1,ini.c_str())==0&&liveWrites==writes+1);back();back();assert(!Active());
  // Focus loss closes the overlay and releases capture only after neutral.
  open();input.hands[1].primary=true;input.focused=false;tick();assert(!Active()&&BlocksInput());input.hands[1].primary=false;tick();assert(!BlocksInput());
  // Cold motion-OFF has no controller action set/focus. Exercise the real
  // keyboard menu path without sending desktop input or stealing focus.
  hooksInstalled=false;input={};KeyboardPreview(true,true,3);tick();assert(Active());KeyboardPreview(true,true,0);tick();assert(Active()&&Image(pixels,revision));
  KeyboardPreview(true,true,4);tick();KeyboardPreview(true,true,0);tick();assert(Active());
  KeyboardPreview(true,true,8);tick();KeyboardPreview(true,true,0);tick();assert(Active());KeyboardPreview(true,true,8);tick();KeyboardPreview(true,true,0);tick();assert(!Active());
  KeyboardPreview(true,true,3);tick();KeyboardPreview(true,true,0);tick();assert(Active());KeyboardPreview(true,false,0);tick();assert(!Active());KeyboardPreview(false,false,0);
  puts("Settings menu real input, paint, save and release smoke passed");return 0;
 }
 std::filesystem::path folder=argv[1];std::filesystem::create_directories(folder);
 for(auto category:{-1,0,1,2,3,4,5})if(!settingsmenu::Preview(category,(folder/(L"settings-"+std::to_wstring(category)+L".bmp")).c_str()))return 1;
 return 0;
}
