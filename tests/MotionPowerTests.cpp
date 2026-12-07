#include "MotionPowerMath.h"
#include "MotionMeleeMath.h"
#include <cassert>
#include <limits>
using namespace meleepower;
static Quat Yaw(float a){return {0,std::sin(a*.5f),0,std::cos(a*.5f)};}
int main(){
 // The old120ms rotation allowance admits this slow wrist turn. Calibrated
 // controller power excludes it irrespective of the weapon's lever arm.
 Signal tiny;meleemath::Intent old;Stroke gate;unsigned paid{},oldAllows{};
 for(uint64_t t=10;t<=3000;t+=10){Vec3 p{.001f*std::sin(float(t)*.04f),0,0};auto q=Yaw(float(t)*.0018f);
  old.Update(t,p,q);oldAllows+=old.Allows();if(tiny.Update(t,p,q))paid+=gate.Update(t,tiny.valid,tiny.Strength(),DefaultThreshold);}
 assert(oldAllows>0&&paid==0&&tiny.Strength()<DefaultThreshold);
 // Exact5s window, independent hand maxima and no samples from the other
 // hand. Slow/no-motion calibration retains a zero peak, so cannot replace
 // the previous threshold. Largest measured swing is the saved threshold.
 Calibration cal;cal.Start(100);assert(cal.Seconds(100)==5&&!cal.Finished(5099)&&cal.Finished(5100));
 for(uint64_t t=10;t<=500;t+=10){cal.Observe(0,t,{float(t)*.001f,0,0},{});cal.Observe(1,t,{float(t)*.003f,0,0},{});}
 assert(std::abs(cal.peaks[0]-1)<.0001f&&std::abs(cal.peaks[1]-3)<.0001f);
 cal.Observe(1,510,{1.53f,0,0},{});assert(std::abs(cal.peaks[1]-3)<.0001f);
 Calibration still;still.Start(0);for(uint64_t t=10;t<5000;t+=10)still.Observe(0,t,{float(t)*.0001f,0,0},{});assert(still.peaks[0]==0&&still.peaks[1]==0);
 cal.Cancel();assert(!cal.active&&!cal.Finished(9999));cal.Observe(0,600,{100,0,0},{});assert(cal.peaks[0]==0);
 // Real strikes reach a threshold learned with the SAME sampled metric.
 Signal swing;Stroke stroke;unsigned strikes{};for(uint64_t t=10;t<=400;t+=10){float x=t<=210?0:float(t-210)*.003f;
  if(swing.Update(t,{x,0,0},{}))strikes+=stroke.Update(t,swing.valid,swing.Strength(),2.9f);}
 assert(strikes==1&&stroke.active&&!stroke.ready);
 // Repeated high velocity, or dips above release hysteresis, cannot renew
 // even if native collision/payment refuses or an air attack ends.
 for(uint64_t t=410;t<=3000;t+=10)assert(!stroke.Update(t,true,t%30?6.f:1.5f,2.9f));
 for(uint64_t t=3010;t<3100;t+=10)assert(!stroke.Update(t,true,0,2.9f));assert(!stroke.ready);
 assert(!stroke.Update(3110,true,0,2.9f)&&stroke.ready);assert(stroke.Update(3120,true,3,2.9f));
 // Native attack closure must not charge again during the SAME power
 // excursion. One-hit-per-contact, withdrawal and the native cost remain
 // separate gates; a fresh crossing after a pause can start another miss.
 meleemath::Swing native;Stroke power;unsigned charges{};
 for(uint64_t t=10;t<=1500;t+=10){float strength=t>210&&t<700?3.f:t>=1000?3.f:0;
  bool start=power.Update(t,true,strength,2.f);auto q=Yaw(t>210?float(t-200)*.003f:0);
  charges+=native.Update(t,{},q,1.1f,1.1f,power.active,start);}
 assert(charges==2);
 // Fists exclude angular velocity. A support hand authorizes through its
 // translation normalized to ITS threshold, without adding both hands.
 Signal wrist;for(uint64_t t=10;t<=200;t+=10)wrist.Update(t,{},Yaw(float(t)*.012f));
 assert(wrist.Strength()>2.9f&&wrist.Strength(false)==0);
 Stroke supported;for(uint64_t t=10;t<=150;t+=10)assert(!supported.Update(t,true,0,1));
 assert(supported.Update(160,true,std::max(.1f/2.f,3.f/2.5f),1));
 // Duplicate/coarse/backward/invalid timing and teleports cannot create
 // power; a reset also loses its ready latch and needs quiet tracking.
 Signal clock;clock.Update(1000,{},{});assert(!clock.Update(1001,{.1f,0,0},{})&&clock.count==1);
 assert(clock.Update(1040,{.08f,0,0},{})&&clock.valid);assert(std::abs(clock.Strength()-2)<.0001f);
 clock.Update(1200,{.3f,0,0},{});assert(!clock.valid);clock.Update(1100,{},{});assert(!clock.valid);
 clock.Update(1110,{2,0,0},{});assert(!clock.valid&&clock.count==0);clock.Update(1120,{NAN,0,0},{});assert(!clock.valid);
 power.Update(2000,false,5,2);assert(!power.ready&&!power.active&&!power.Update(2010,true,5,2));
 assert(!ValidThreshold(0)&&!ValidThreshold(NAN)&&!ValidThreshold(21)&&ValidThreshold(DefaultThreshold));
}
