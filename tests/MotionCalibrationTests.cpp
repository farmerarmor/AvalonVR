#include "MotionCalibration.h"
#include "MotionButtons.h"
#include <cassert>
static void ThreeButtonCalibration(){using namespace motioncal;
 // A stick click, attack, grip, or any two-button combination must never
 // arm calibration, even when held longer than the full calibration delay.
 for(unsigned mask=0;mask<7;++mask){Hold partial;
  for(uint64_t t=0;t<=4000;t+=10){bool held=ChordHeld((mask&1)!=0,(mask&2)?1.f:0.f,(mask&4)?1.f:0.f,partial.phase!=Phase::Idle);
   assert(partial.Update(held,true,t)==Event::None&&partial.phase==Phase::Idle);
  }
 }
 const unsigned orders[6][3]={{1,2,4},{1,4,2},{2,1,4},{2,4,1},{4,1,2},{4,2,1}};
 for(auto& order:orders)for(unsigned released:{1u,2u,4u}){Hold hold;unsigned mask{};uint64_t t=1000;
  auto tick=[&](uint64_t at,bool valid=true){return hold.Update(ChordHeld((mask&1)!=0,(mask&2)?1.f:0.f,(mask&4)?1.f:0.f,hold.phase!=Phase::Idle),valid,at);};
  for(auto button:order){mask|=button;assert(tick(t)==Event::None);t+=100;}
  assert(hold.phase==Phase::Arming);assert(tick(4199)==Event::None);assert(tick(4200)==Event::Start);
  assert(hold.Active());mask&=~released;assert(tick(4210)==Event::Save&&!hold.Active());
  mask=0;assert(tick(4220)==Event::None); // No delayed release action or second save.
 }
 assert(!ChordHeld(true,.64f,1));assert(ChordHeld(true,.7f,.7f));
 assert(ChordHeld(true,.4f,.4f,true)&&!ChordHeld(true,.34f,1,true));
 assert(!ChordHeld(false,1,1,true)&&!ChordHeld(true,NAN,1,true));
 Hold lost;lost.Update(ChordHeld(true,1,1),true,1000);
 assert(lost.Update(ChordHeld(true,1,1,true),true,4000)==Event::Start);
 assert(lost.Update(true,false,4010)==Event::Cancel&&!lost.Active());
 assert(lost.Update(true,true,9000)==Event::None&&lost.phase==Phase::Blocked);
 assert(lost.Update(false,true,9010)==Event::None&&lost.phase==Phase::Idle);
}
int main(){using namespace motioncal;Hold h;assert(h.Update(true,true,10)==Event::None);assert(h.Update(true,true,3009)==Event::None);assert(h.Update(true,true,3010)==Event::Start);assert(h.Active());assert(h.Update(true,true,4000)==Event::None);assert(h.Update(false,true,4001)==Event::Save);assert(!h.Active());h.Update(true,true,5000);assert(h.Update(false,true,5100)==Event::Tap);h.Update(true,true,6000);assert(h.Update(true,true,9000)==Event::Start);assert(h.Update(true,false,9001)==Event::Cancel);assert(h.Update(true,true,15000)==Event::None);assert(h.Update(false,true,15001)==Event::None);h.Update(true,true,16000);assert(h.Update(true,true,19000)==Event::Start);assert(h.Update(false,false,19001)==Event::Cancel);assert(!h.Active());
 Hold left,right;left.Update(true,true,0);right.Update(true,true,1000);assert(left.Update(true,true,3000)==Event::Start);assert(right.Update(true,true,4000)==Event::Start);assert(left.Update(false,true,4001)==Event::Save);assert(right.Active());assert(right.Update(false,true,4002)==Event::Save);
 for(float yaw:{0.f,.5f,1.5f,3.f}){Pose controller{{1,2,3},{0,std::sin(yaw*.5f),0,std::cos(yaw*.5f)}},prior{{.03f,-.05f,.07f},{.1f,.2f,.3f,.92736185f}};prior.rotation=motionmath::Normalize(prior.rotation);auto frozen=Apply(controller,prior);Pose moved=controller;moved.position=moved.position+Vec3{.1f,-.2f,.1f};moved.rotation=motionmath::Normalize(Mul(controller.rotation,{0,.2f,0,.9797959f}));Pose offset{};assert(Offset(moved,frozen,offset));auto reapplied=Apply(moved,offset);assert(motionmath::Length(reapplied.position-frozen.position)<1e-5f);assert(motionmath::Length(Rotate(reapplied.rotation,{0,0,1})-Rotate(frozen.rotation,{0,0,1}))<1e-5f);}
 Pose result{{1,2,3},{}};assert(!Offset({},{{2,0,0},{}},result));assert(result.position.x==1);assert(!Offset({{NAN,0,0},{}},{},result));
 ThreeButtonCalibration();
}
