#include "SettingsMenu.h"
#include "SettingsMenuModel.h"
#include "SettingsCatalog.h"
#include "MotionInput.h"
#include "MotionControls.h"
#include "MotionMelee.h"
#include "MotionGuard.h"
#include "MotionInputPolicy.h"
#include "StereoCamera.h"
#include "OpenXRBridge.h"
#include "KeyEdges.h"
#include "Log.h"
#include <Windows.h>
#include <atomic>
#include <mutex>
#include <string>
#include <cstdio>
namespace settingsmenu {namespace {
InputGate gate;KeyEdges keys;Repeat vertical,horizontal;bool previousChord{},confirmHeld{},backHeld{};
std::atomic<bool> active{},blocked{};std::atomic<uint64_t> generation{};
std::mutex imageMutex;std::vector<uint32_t> image;uint64_t imageRevision{};
int group=-1,selected{},first{},deferred{};bool redraw{};std::string notice;
std::wstring Wide(const char* s){return {s,s+strlen(s)};}
bool MotionMaster(const Setting& setting){return !strcmp(setting.section,"MotionControls")&&!strcmp(setting.key,"Enabled");}
bool NeedsRestart(const Setting& setting,float value){return MotionMaster(setting)?motionpolicy::RestartRequired(value>=.5f,motioncontrols::Installed()):setting.restart;}
#ifdef AVALON_SETTINGS_PREVIEW
bool keyboardOverride{},keyboardFocus{};unsigned keyboardMask{};
#endif
uint16_t StateForKey(int key){
#ifdef AVALON_SETTINGS_PREVIEW
 if(keyboardOverride){unsigned bit=key==VK_CONTROL?1:key==VK_F7?2:key==VK_RETURN?4:key==VK_ESCAPE?8:key==VK_UP?16:key==VK_DOWN?32:key==VK_LEFT?64:key==VK_RIGHT?128:0;return keyboardMask&bit?0x8000:0;}
#endif
 return uint16_t(GetAsyncKeyState(key));
}
bool Neutral(const motioninput::State& input){for(auto& hand:input.hands)if(hand.tracked&&(hand.primary||hand.secondary||hand.menu||hand.stickClick||hand.trigger>.15f||hand.squeeze>.15f||std::abs(hand.stick.x)>.25f||std::abs(hand.stick.y)>.25f))return false;return true;}
float Read(const Setting& setting){float value{};if(!setting.restart&&(StereoMenuSetting(setting.section,setting.key,value,false)||xr::MenuSetting(setting.section,setting.key,value,false)))return value;
 wchar_t text[80]{};auto fallback=std::to_wstring(setting.initial);GetPrivateProfileStringW(Wide(setting.section).c_str(),Wide(setting.key).c_str(),fallback.c_str(),text,80,(modulePath.parent_path()/L"AvalonVR.ini").c_str());
 wchar_t* end{};value=wcstof(text,&end);return end==text||!std::isfinite(value)?setting.initial:std::clamp(value,setting.low,setting.high);}
struct Row {std::string label,value,help;const Setting* setting{};int action{};};
std::vector<Row> Rows(){std::vector<Row> rows;if(group<0){for(int i=0;i<6;++i)rows.push_back({Groups[i],">","Open this category.",nullptr,100+i});rows.push_back({"Recenter headset & panels","Run","Recenter the tracked view and anchored panels.",nullptr,5});rows.push_back({"Close settings","Close","Return to the game.",nullptr,6});return rows;}
 if(group==0){rows.push_back({"Calibrate swing strength","5 seconds","Swing each hand at the strength to require for physical attacks. No damage or stamina cost while measuring.",nullptr,1});
  rows.push_back({"Calibrate LEFT controller pose","Start","Release all buttons, hold any left-controller button to freeze, reposition the controller, then release to save.",nullptr,2});
  rows.push_back({"Calibrate RIGHT controller pose","Start","Release all buttons, hold any right-controller button to freeze, reposition the controller, then release to save.",nullptr,3});
  rows.push_back({"Calibrate BOTH controller poses","Start","Hold any button on each controller to adjust that hand; release the chosen button to save.",nullptr,4});
  rows.push_back({"Align both wrist rotations","Run","Hold both controllers naturally forward. Capture the native wrist orientation.",nullptr,7});}
 for(auto& setting:Settings)if(setting.group==group){float value=Read(setting);std::string text;
  if(setting.low==0&&setting.high==1)text=value>=.5f?"ON":"OFF";
  else if(!strcmp(setting.key,"UpscalerPreset")){static const char* names[]={"Quality","Balanced","Performance","Ultra Performance","Spatial 40%","STP 40%","DLSS fixed 40%"};text=names[std::clamp(int(value),1,7)-1];}
  else{char number[64]{};snprintf(number,sizeof(number),setting.step<1?"%.2f":"%.0f",value);text=number;}
  if(MotionMaster(setting)){if(!motioncontrols::Installed())text+="  [restart to enable]";}else if(setting.restart)text+="  [restart]";rows.push_back({setting.label,text,setting.help,&setting,0});}
 return rows;}
void Close(){gate.Close();active=false;blocked=true;generation.fetch_add(1);vertical={};horizontal={};Log("AvalonVR settings closed");}
void Toggle(){if(gate.open){Close();return;}motioncontrols::CancelCalibration("settings opened");motionguard::Reset();gate.Toggle();active=true;blocked=true;group=-1;selected=first=0;notice.clear();redraw=true;generation.fetch_add(1);Log("AvalonVR settings opened; native anchored OpenXR panel");}
void Select(const Row& row,int direction){if(row.setting){auto& setting=*row.setting;float current=Read(setting),value=setting.low==0&&setting.high==1?(current>=.5f?0.f:1.f):Adjust(current,setting.step,setting.low,setting.high,direction);
  auto ini=modulePath.parent_path()/L"AvalonVR.ini";
  if(!strcmp(setting.key,"BlockEnterCm"))value=std::min(value,float(GetPrivateProfileIntW(L"MotionControls",L"BlockExitCm",19,ini.c_str())));
  if(!strcmp(setting.key,"BlockExitCm"))value=std::max(value,float(GetPrivateProfileIntW(L"MotionControls",L"BlockEnterCm",15,ini.c_str())));
  auto text=std::to_wstring(value);bool saved=WritePrivateProfileStringW(Wide(setting.section).c_str(),Wide(setting.key).c_str(),text.c_str(),ini.c_str())!=0;
  bool restart=NeedsRestart(setting,value);
  if(saved){if(!restart){StereoMenuSetting(setting.section,setting.key,value,true);xr::MenuSetting(setting.section,setting.key,value,true);}notice=restart?"Saved. This setting takes effect after restarting the game.":"Saved. Applied now (polled options update within one second).";}
  else notice="Could not save setting. Previous value kept.";
  Log("AvalonVR menu setting [%s] %s=%.5f saved=%d restart=%d",setting.section,setting.key,value,saved,restart);redraw=true;return;
 }
 if(row.action>=100){group=row.action-100;selected=first=0;notice.clear();redraw=true;return;}
 if(((row.action>=1&&row.action<=4)||row.action==7)&&!motioncontrols::InputReady()){notice="Enable motion controls, load into gameplay and close game menus before calibrating.";redraw=true;return;}
 int action=row.action;Close();
 if(action==1)motionmelee::RequestPowerCalibration();
 if(action>=2&&action<=4)motioncontrols::RequestHandCalibration(action==2?1:action==3?2:3);
 if(action==5)RequestStereoRecenter();if(action==7)deferred=7;
}
void Paint(const std::vector<Row>& rows){
 HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO bitmap{};bitmap.bmiHeader={sizeof(BITMAPINFOHEADER),LONG(Width),-LONG(Height),1,32,BI_RGB};void* bits{};
 HBITMAP surface=CreateDIBSection(dc,&bitmap,DIB_RGB_COLORS,&bits,nullptr,0);if(!dc||!surface||!bits){if(surface)DeleteObject(surface);if(dc)DeleteDC(dc);return;}
 auto previous=SelectObject(dc,surface);SetBkMode(dc,TRANSPARENT);
 auto fill=[&](RECT r,COLORREF color){auto brush=CreateSolidBrush(color);FillRect(dc,&r,brush);DeleteObject(brush);};
 auto text=[&](const std::string& value,RECT r,int size,COLORREF color,UINT format=DT_LEFT|DT_VCENTER|DT_SINGLELINE){auto font=CreateFontW(-size,0,0,0,size>=40?FW_SEMIBOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto old=SelectObject(dc,font);SetTextColor(dc,color);DrawTextA(dc,value.c_str(),int(value.size()),&r,format|DT_NOPREFIX);SelectObject(dc,old);DeleteObject(font);};
 fill({0,0,LONG(Width),LONG(Height)},RGB(14,20,28));fill({0,0,LONG(Width),10},RGB(95,194,181));
 text("AVALON VR",{52,24,1380,85},48,RGB(235,240,244));
 text(group<0?"Settings":Groups[group],{52,92,1380,145},32,RGB(133,219,207));
 text("Stick / arrows: select & adjust     A / Enter: confirm     B / Esc: back",{52,151,1380,191},25,RGB(188,200,212));
 first=Scroll(selected,first,int(rows.size()));
 for(int i=first;i<std::min(int(rows.size()),first+11);++i){int top=211+(i-first)*53;
  if(i==selected)fill({38,top,1402,top+51},RGB(37,76,83));
  text(rows[i].label,{56,top,1005,top+51},30,RGB(235,240,244));text(rows[i].value,{1000,top,1380,top+51},28,i==selected?RGB(177,245,219):RGB(170,186,202),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
 }
 if(!rows.empty()){text(std::to_string(selected+1)+" / "+std::to_string(rows.size()),{55,803,1380,840},25,RGB(145,164,185),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
 text(rows[selected].help,{55,844,1380,930},27,RGB(200,215,226),DT_LEFT|DT_WORDBREAK);}
 text(notice.empty()?"Changes save to AvalonVR.ini. Ctrl+F7 or right-stick click + Y closes this panel.":notice,{55,946,1380,1018},25,RGB(133,219,207),DT_LEFT|DT_WORDBREAK);
 auto pixels=static_cast<uint32_t*>(bits);for(size_t i=0;i<size_t(Width)*Height;++i)pixels[i]|=0xff000000;
 {std::lock_guard lock(imageMutex);image.assign(pixels,pixels+size_t(Width)*Height);++imageRevision;}
 SelectObject(dc,previous);DeleteObject(surface);DeleteDC(dc);
}
}
bool Active(){return active.load();}bool BlocksInput(){return blocked.load();}uint64_t Generation(){return generation.load();}
bool Image(std::vector<uint32_t>& pixels,uint64_t& revision){if(!Active())return false;std::lock_guard lock(imageMutex);if(image.empty())return false;if(revision!=imageRevision){pixels=image;revision=imageRevision;}return true;}
#ifdef AVALON_SETTINGS_PREVIEW
void KeyboardPreview(bool enabled,bool focus,unsigned mask){keyboardOverride=enabled;keyboardFocus=focus;keyboardMask=mask;}
bool Preview(int category,const wchar_t* path){group=category;selected=first=0;notice.clear();Paint(Rows());BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);file.bfSize=file.bfOffBits+Width*Height*4;
 BITMAPINFOHEADER bitmap{sizeof(bitmap),LONG(Width),-LONG(Height),1,32,BI_RGB,Width*Height*4};FILE* output{};_wfopen_s(&output,path,L"wb");if(!output)return false;fwrite(&file,sizeof(file),1,output);fwrite(&bitmap,sizeof(bitmap),1,output);fwrite(image.data(),image.size()*4,1,output);fclose(output);return true;}
#endif
void Tick(){
 auto now=GetTickCount64();static uint64_t lastTick{};if(now<lastTick+8)return;lastTick=now;
 auto input=motioninput::Read();DWORD foreground{};GetWindowThreadProcessId(GetForegroundWindow(),&foreground);bool focus=foreground==GetCurrentProcessId();
#ifdef AVALON_SETTINGS_PREVIEW
 if(keyboardOverride)focus=keyboardFocus;
#endif
 bool hotkey=keys.Pressed(VK_F7,StateForKey(VK_F7))&&(StateForKey(VK_CONTROL)&0x8000);
 bool chord=input.focused&&input.hands[0].tracked&&input.hands[1].tracked&&input.hands[1].stickClick&&input.hands[0].secondary;
 bool toggle=(hotkey&&focus)||(chord&&!previousChord);previousChord=chord;
 if(toggle)Toggle();if(gate.open&&!input.focused&&!focus){Close();}
 if(!gate.open){gate.Observe(Neutral(input));blocked=gate.Blocked();if(!blocked&&deferred){int action=deferred;deferred=0;if(action==7)motioncontrols::Calibrate();}confirmHeld=backHeld=true;return;}
 if(gate.release){gate.Observe(Neutral(input));confirmHeld=backHeld=gate.release;if(!gate.release&&redraw){redraw=false;Paint(Rows());}return;}
 bool confirm=input.hands[1].tracked&&input.hands[1].primary,back=input.hands[1].tracked&&input.hands[1].secondary;
 bool enter=keys.Pressed(VK_RETURN,StateForKey(VK_RETURN)),escape=keys.Pressed(VK_ESCAPE,StateForKey(VK_ESCAPE));
 bool accept=(confirm&&!confirmHeld)||(enter&&focus),cancel=(back&&!backHeld)||(escape&&focus);confirmHeld=confirm;backHeld=back;
 auto key=[&](int k){return focus&&(StateForKey(k)&0x8000);};
 int y=key(VK_UP)?-1:key(VK_DOWN)?1:0,x=key(VK_RIGHT)?1:key(VK_LEFT)?-1:0;
 for(auto& hand:input.hands)if(hand.tracked){if(!y)y=-Axis(hand.stick.y);if(!x)x=Axis(hand.stick.x);}
 if(y)x=0;
 auto rows=Rows();if(rows.empty())return;
 if(cancel){if(group<0)Close();else{group=-1;selected=first=0;notice.clear();redraw=true;}return;}
 if(int step=vertical.Update(y,now)){selected=(selected+step+int(rows.size()))%int(rows.size());redraw=true;}
 int step=horizontal.Update(x,now);if(accept||(step&&rows[selected].setting)){Select(rows[selected],step?step:1);if(!Active())return;rows=Rows();}
 if(redraw){redraw=false;Paint(rows);}
}
}
