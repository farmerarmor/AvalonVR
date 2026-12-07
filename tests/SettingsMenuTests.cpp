#include "SettingsMenuModel.h"
#include "SettingsCatalog.h"
#include "MotionCalibration.h"
#include "MotionInputPolicy.h"
#include <cassert>
#include <set>
#include <string>
#include <limits>
int main(){using namespace settingsmenu;
 assert(!motionpolicy::RestartRequired(false,false)&&!motionpolicy::RestartRequired(false,true)&&!motionpolicy::RestartRequired(true,true)&&motionpolicy::RestartRequired(true,false));
 InputGate gate;gate.Toggle();assert(gate.open&&gate.Blocked()&&gate.release);gate.Observe(false);assert(gate.release);
 gate.Observe(true);assert(gate.Blocked()&&!gate.release);gate.Close();assert(!gate.open&&gate.Blocked());gate.Observe(false);assert(gate.Blocked());gate.Observe(true);assert(!gate.Blocked());
 Repeat key;assert(key.Update(1,1000)==1&&key.Update(1,1010)==0&&key.Update(1,1399)==0);assert(key.Update(1,1400)==1&&key.Update(1,1579)==0&&key.Update(1,1580)==1);assert(key.Update(-1,1600)==-1);assert(key.Update(0,1610)==0&&key.Update(-1,1620)==-1);
 assert(Scroll(0,0,20)==0&&Scroll(11,0,20)==1&&Scroll(19,1,20)==9&&Scroll(2,9,20)==2);
 assert(Adjust(20,1,5,60,1)==21&&Adjust(60,1,5,60,1)==60&&Adjust(.6f,.1f,.6f,20,-1)>=.6f);
 assert(Axis(NAN)==0&&Axis(.4f)==0&&Axis(-.7f)==-1);
 std::set<std::string> keys;for(auto& setting:Settings){assert(setting.group>=0&&setting.group<6&&setting.low<=setting.initial&&setting.initial<=setting.high&&setting.step>0);assert(keys.insert(std::string(setting.section)+"/"+setting.key).second);assert(setting.label&&setting.help);}
 assert(keys.contains("MotionControls/GripDistanceCm")&&keys.contains("MotionControls/BlockEnterCm")&&keys.contains("MotionControls/BlockExitCm"));
 // A menu confirmation held into calibration cannot accidentally freeze
 // or save; each possible controller button works after a fresh release.
 using motioncal::GuidedHold;using motioncal::Event;
 for(uint32_t chosen:{1u,2u,4u,8u,16u,32u}){GuidedHold hold;assert(hold.Update(chosen,true)==Event::None&&!hold.Pending());hold.Arm();
  assert(hold.Update(chosen,true)==Event::None&&!hold.Active());assert(hold.Update(0,true)==Event::None&&!hold.Active());
  assert(hold.Update(chosen,true)==Event::Start&&hold.Active());assert(hold.Update(chosen,true)==Event::None);
  // Pressing a different button does not keep calibration alive when the
  // selected button is released; it is consumed by the release gate instead.
  assert(hold.Update(chosen==1?2:1,true)==Event::Save&&!hold.Pending());assert(hold.Update(0,true)==Event::None);
 }
 GuidedHold lost;lost.Arm();lost.Update(0,true);assert(lost.Update(1,true)==Event::Start);assert(lost.Update(1,false)==Event::Cancel&&!lost.Pending());assert(lost.Update(0,true)==Event::None);
 GuidedHold left,right;left.Arm();right.Arm();left.Update(0,true);right.Update(0,true);assert(left.Update(8,true)==Event::Start&&right.Update(16,true)==Event::Start);assert(left.Update(0,true)==Event::Save&&right.Active());right.Cancel();assert(!right.Pending());
}
