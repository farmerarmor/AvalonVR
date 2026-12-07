#include "MotionGuardMath.h"
#include "MotionButtons.h"
#include "VRStatusState.h"
#include <cassert>
int main(){using namespace guardmath;
 // Proximity alone controls block, with hysteresis and no weapon-axis test.
 Gesture radius;assert(!radius.Update(true,false,1000,1000,{.2f,0,0},{},{})&&radius.mode==Mode::Idle);
 assert(radius.Update(true,false,1020,1020,{.15f,0,0},{},{})&&radius.mode==Mode::Block);
 assert(radius.Update(true,false,1040,1040,{.19f,0,0},{},{}));
 assert(!radius.Update(true,false,1060,1060,{.191f,0,0},{},{})&&radius.mode==Mode::Idle);
 assert(!radius.Update(true,false,1080,1080,{.18f,0,0},{},{}));
 assert(radius.Update(true,false,1100,1100,{.149f,0,0},{},{}));
 for(uint64_t step:{11u,14u,33u}){
  Gesture g;motionbuttons::Button button;uint64_t t=1000;unsigned downs{},ups{};Vec3 hand{.075f,-.025f,.075f};
  auto tick=[&](Vec3 p,Native native=Native{false,false},bool valid=true){bool held=g.Update(valid,true,t,t+10000,p,{},{},native);button.Update(held,t);downs+=button.down;ups+=button.up;t+=step;return held;};
  for(unsigned i=0;i<60;++i)assert(tick(hand));assert(g.armed&&downs==1&&ups==0);
  hand.z+=.10f;assert(!tick(hand)&&g.mode==Mode::ParryReset&&ups==1);
  // Long block must finish its native exit before a fresh short press.
  for(unsigned i=0;i<6;++i)assert(!tick(hand));
  assert(tick(hand,{true,false})&&g.mode==Mode::ParryPress&&downs==2);
  for(unsigned i=0;i<8;++i)tick(hand,{false,false});
  assert(g.mode==Mode::ParryWait&&ups==2&&!button.held);
  // Holding the pushed-out hand still cannot repeatedly parry.
  hand.z=.55f;for(unsigned i=0;i<80;++i)assert(!tick(hand,{true,false}));assert(downs==2);
  hand={.075f,-.025f,.075f};assert(tick(hand,{true,false})&&g.mode==Mode::Block&&downs==3);
  for(unsigned i=0;i<12;++i)assert(tick(hand));
  // Headset movement by itself does not count as controller thrust.
  for(unsigned i=0;i<10;++i){assert(g.Update(true,true,t,t+10000,hand,{0,0,-.01f*float(i)},{},{false,false}));t+=step;}
  assert(g.mode==Mode::Block);
  assert(!tick(hand,{true,false},false)&&!g.seeded);
 }
 // An early block release can already enter native parry: do not pulse twice.
 Gesture early;Vec3 p{0,0,.1f};for(uint64_t t=1000;t<=1120;t+=20)assert(early.Update(true,true,t,t,p,{},{},{false,false}));
 assert(!early.Update(true,true,1140,1140,{0,0,.2f},{},{},{false,false}));
 assert(!early.Update(true,true,1160,1160,{0,0,.2f},{},{},{false,true})&&early.mode==Mode::ParryWait);
 assert(!early.Update(true,true,1800,1800,{0,0,.2f},{},{},{false,true})); // stale sample safely cancels
 // Leaving the hysteresis boundary triggers in any direction, even slowly
 // and with zero qualifying push speed. No minimum hold time or force gate.
 for(auto direction:{Vec3{1,0,0},Vec3{0,-1,0},Vec3{0,0,-1}}){Gesture g;Vec3 at=Scale(direction,.10f);assert(g.Update(true,true,1000,1000,at,{},{},{false,false}));
  bool left=false;for(uint64_t t=1020;t<=1700;t+=20){at=at+Scale(direction,.004f);g.Update(true,true,t,t,at,{},{},{false,false});if(g.mode==Mode::ParryReset){left=true;break;}}
  assert(left);}
 Gesture immediate;assert(immediate.Update(true,true,1000,1000,{0,0,.149f},{},{},{false,false}));
 assert(!immediate.Update(true,true,1011,1011,{0,0,.191f},{},{},{false,false})&&immediate.mode==Mode::ParryReset);
 // Block proximity is configurable; four extra centimetres of hysteresis
 // can be kept independently. A headset-relative exit also triggers parry.
 Gesture custom;assert(!custom.Update(true,true,1000,1000,{.13f,0,0},{},{},{},.10f,.14f));
 assert(custom.Update(true,true,1020,1020,{.10f,0,0},{},{},{},.10f,.14f));
 assert(custom.Update(true,true,1040,1040,{.14f,0,0},{},{},{},.10f,.14f));
 assert(!custom.Update(true,true,1060,1060,{.141f,0,0},{},{},{},.10f,.14f)&&custom.mode==Mode::ParryReset);
 Gesture headExit;assert(headExit.Update(true,true,1000,1000,{0,0,.10f},{},{},{}));
 assert(!headExit.Update(true,true,1020,1020,{0,0,.10f},{0,0,-.10f},{},{})&&headExit.mode==Mode::ParryReset);
 // Whole-body lean moves head and controller together, not a forward push.
 Gesture lean;for(uint64_t t=1000;t<=1200;t+=20)lean.Update(true,true,t,t,{0,0,.1f},{},{},{false,false});
 assert(lean.Update(true,true,1220,1220,{0,0,.2f},{0,0,.1f},{},{false,false})&&lean.mode==Mode::Block);
 // Duplicate pose data, tracking loss, discontinuities and optional parry off.
 Gesture bad;bad.Update(true,true,1000,1000,{0,0,.1f},{},{},{false,false});assert(!bad.Update(true,true,1200,1200,{0,0,.1f},{},{})&&!bad.seeded);
 bad.Update(true,true,1300,1300,{0,0,.1f},{},{});assert(!bad.Update(true,true,1320,1299,{0,0,.1f},{},{})&&!bad.seeded);
 bad.Update(true,true,1400,1400,{0,0,.1f},{},{});assert(!bad.Update(true,true,1420,1420,{1,0,.1f},{},{})&&!bad.seeded);
 bad.Update(true,true,1500,1500,{0,0,.1f},{},{});assert(!bad.Update(true,true,1520,1520,{NAN,0,0},{},{})&&!bad.seeded);
 Gesture optional;for(uint64_t t=1000;t<=1200;t+=20)optional.Update(true,false,t,t,{0,0,.1f},{},{},{false,false});
 assert(optional.Update(true,false,1220,1220,{0,0,.18f},{},{},{false,false})&&optional.mode==Mode::Block);
 Gesture duplicate;for(uint64_t t=1000;t<=1200;t+=20)duplicate.Update(true,true,t,t,{0,0,.1f},{},{},{false,false});
 assert(duplicate.Update(true,true,1220,1200,{0,0,.18f},{},{},{false,false})&&duplicate.mode==Mode::Block);
 // An unavailable native exit must never fire a long-delayed parry tap.
 Gesture timeout;for(uint64_t t=1000;t<=1200;t+=20)timeout.Update(true,true,t,t,{0,0,.1f},{},{},{false,false});
 assert(!timeout.Update(true,true,1220,1220,{0,0,.2f},{},{},{false,false}));
 for(uint64_t t=1240;t<=1520;t+=20)assert(!timeout.Update(true,true,t,t,{0,0,.2f},{},{},{false,false}));
 assert(!timeout.Update(true,true,1540,1540,{0,0,.2f},{},{},{true,false})&&timeout.mode==Mode::ParryWait);
 // The push direction is captured from the headset, independent of body yaw.
 for(float yaw:{-.9f,.8f,2.4f}){Quat q{0,std::sin(yaw*.5f),0,std::cos(yaw*.5f)};auto h=Rotate(q,{.05f,0,.1f});Gesture turned;
  for(uint64_t t=1000;t<=1200;t+=20)turned.Update(true,true,t,t,h,{},q,{false,false});
  assert(!turned.Update(true,true,1220,1220,h+Rotate(q,{0,0,.1f}),{},q,{false,false})&&turned.mode==Mode::ParryReset);
 }
 // Live gesture status has no six-second tail and does not erase unrelated
 // timed notices. Preset size refresh cannot revive an expired notice just
 // because the guard label currently keeps the shared canvas visible.
 using vrstatus::GuardStatus;vrstatus::StatusState label;
 assert(!label.Selected(1000));label.SetTimed("DLSS Quality",1000);
 label.guard=GuardStatus::Block;
 assert(std::string(label.Selected(2000)).find("Physical BLOCK")==0);
 assert(std::string(label.Selected(10000)).find("Physical BLOCK")==0); // Long hold stays visible.
 label.guard=GuardStatus::None;assert(!label.Selected(10000)); // Clear on release, no expiry wait.
 label.SetTimed("Calibration saved",10100);label.guard=GuardStatus::Block;
 label.SetTimed("Quad views ON",10200);assert(std::string(label.Selected(10200)).find("Physical BLOCK")==0);
 label.guard=GuardStatus::None;assert(std::string(label.Selected(10200))=="Quad views ON");
 label.guard=GuardStatus::Parry;assert(std::string(label.Selected(10300)).find("Physical PARRY")==0);
 label.guard=GuardStatus::None;assert(std::string(label.Selected(10300))=="Quad views ON");
 label.guard=GuardStatus::Block;assert(!label.SetTimed("Stale resolution refresh",20000,false));
 label.guard=GuardStatus::None;assert(!label.Selected(20000));
 assert(label.SetTimed("DLSS Performance",30000));assert(label.SetTimed("Updated input size",35000,false));
 assert(std::string(label.Selected(35999))=="Updated input size"&&!label.Selected(36000));
 label.showMessages=false;label.guard=GuardStatus::Block;assert(!label.Selected(36001));label.guard=GuardStatus::Parry;assert(!label.Selected(36002));
 label.SetTimed("Hidden calibration notice",37000);assert(!label.Selected(37001));label.guard=GuardStatus::None;label.showMessages=true;assert(label.Selected(37002));assert(!label.Selected(43000));
}
