#include "MotionMeleeMath.h"
#include "MotionGripMath.h"
#include <cassert>
#include <limits>
using namespace meleemath;
static void Idle(Swing& s,uint64_t end=210){for(uint64_t t=10;t<=end;t+=10)assert(!s.Update(t,{},{},.3f));}
static void PhysicalIntentRegression(){
 auto yaw=[](float a){return Quat{0,std::sin(a*.5f),0,std::cos(a*.5f)};};
 // Captured false starts had submillimetre hand travel and one-to-two-degree
 // controller rotations. A long blade crosses its old tip-speed threshold,
 // while the hand remains inside a small physical motion envelope.
 Intent tiny;Swing oldRule,safe;unsigned oldStarts{},safeStarts{};
 for(uint64_t t=10;t<=2000;t+=10){Vec3 p{.001f*std::sin(float(t)*.4f),.0005f*std::cos(float(t)*.4f),0};auto q=yaw(.04f*std::sin(float(t)*.13f));
  tiny.Update(t,p,q);assert(!tiny.Allows());oldStarts+=oldRule.Update(t,p,q,1.1f);safeStarts+=safe.Update(t,p,q,1.1f,1.1f,tiny.Allows());
 }assert(oldStarts>0&&safeStarts==0&&!safe.active);
 // A slow cumulative reposition must not use a minutes-old origin as intent.
 Intent drift;for(uint64_t t=10;t<=5000;t+=10){drift.Update(t,{float(t)*.00001f,0,0},{});assert(!drift.Allows());}
 // Real moving strokes and wrist flicks still enter the native attack path.
 Intent linear,angular;Swing strike,flick,punch;unsigned hits{},twists{},falsePunches{};
 for(uint64_t t=10;t<=330;t+=10){Vec3 p{t>210?float(t-210)*.002f:0,0,0};auto q=yaw(t>210?float(t-210)*.005f:0);
  linear.Update(t,p,{});angular.Update(t,{},q);
  hits+=strike.Update(t,p,{},.6f,1.1f,linear.Allows());
  twists+=flick.Update(t,{},q,.6f,1.1f,angular.Allows());falsePunches+=punch.Update(t,{},q,0,1.1f,angular.Allows(false));
 }assert(hits==1&&twists==1&&falsePunches==0);
 // Incidental tip-speed noise after a real air strike must close that
 // attack, not keep old native parameters/victim history active forever.
 for(uint64_t t=340;t<=650;t+=10){auto q=yaw(.6f+.03f*std::sin(float(t)*.13f));angular.Update(t,{},q);flick.Update(t,{},q,.6f,1.1f,angular.Allows());}
 assert(!flick.active);unsigned nextFlick{};
 for(uint64_t t=660;t<=760;t+=10){auto q=yaw(.6f+float(t-650)*.005f);angular.Update(t,{},q);nextFlick+=flick.Update(t,{},q,.6f,1.1f,angular.Allows());}
 assert(nextFlick==1);
 // Left-hand translation can steer a physical two-handed swing even with
 // the main controller held still. Virtual body movement is absent here.
 gripmath::Handle handle;handle.valid=true;handle.right={};handle.supportBase={0,0,.4f};
 motioncal::Pose right{{},{}},left{{0,0,.4f},{}};Intent supportIntent;Swing supported;unsigned supportedStarts{};
 for(uint64_t t=10;t<=330;t+=10){left.position.x=t>210?float(t-210)*.002f:0;motioncal::Pose tracking{};
  assert(gripmath::TrackingWrist(right,left,{},handle,handle.supportBase,{1,1,1},tracking));supportIntent.Update(t,left.position,left.rotation);
  supportedStarts+=supported.Update(t,tracking.position,tracking.rotation,.84f,1.1f,supportIntent.translation);
 }assert(supportedStarts==1);
 // A grip rebase inside the250ms settling window cannot leave qualifying
 // angular history behind. Small post-release movements stay free; a later
 // deliberate stroke is allowed without disabling physical melee.
 Intent resetIntent;Swing resetSwing;unsigned afterGrab{};
 for(uint64_t t=10;t<=800;t+=10){bool quiet=t<470;auto q=yaw(t>=390?.3f:0);Vec3 p{t>=650?float(t-650)*.002f:.001f*std::sin(float(t)),0,0};
  if(quiet)resetIntent.Reset();resetIntent.Update(t,p,q);
  bool began=resetSwing.Update(t,p,q,.84f,1.1f,resetIntent.Allows()&&!quiet);
  if(t<650)assert(!began);afterGrab+=began;
 }assert(afterGrab==1);
 Intent gaps;gaps.Update(1000,{},{});gaps.Update(1040,{.1f,0,0},{});assert(gaps.translation);
 gaps.Update(1200,{.3f,0,0},{});assert(!gaps.Allows());gaps.Update(1190,{},{});assert(!gaps.Allows());
 gaps.Update(1210,{NAN,0,0},{});assert(gaps.count==0&&!gaps.Allows());
 Swing clock;Idle(clock);assert(!clock.Update(211,{.04f,0,0},{},.6f)&&clock.tick==210);assert(clock.Update(220,{.04f,0,0},{},.6f));
}
int main(){
 PhysicalIntentRegression();
 Swing s;Idle(s);assert(s.armed);assert(s.Update(220,{.04f,0,0},{},.3f));s.Contact(220);assert(s.spent&&!s.active);
 // Contact remains spent through movement/reversals while the volume still
 // intersects anything. There is no automatic timed or directional damage.
 for(uint64_t t=230;t<=800;t+=10){assert(!s.Update(t,{.04f+float(t%100)*.002f,0,0},{},.3f));s.ObserveOverlap(true,t,.3f);assert(s.spent);}
 // A target moving away is not enough: the controller must withdraw too.
 for(uint64_t t=810;t<=1200;t+=10){assert(!s.Update(t,{.043f,0,0},{},.3f));s.ObserveOverlap(false,t,.3f);assert(s.spent);}
 // Withdrawal alone is also insufficient while the weapon remains inside.
 for(uint64_t t=1210;t<=1400;t+=10){assert(!s.Update(t,{.20f,0,0},{},.3f));s.ObserveOverlap(true,t,.3f);assert(s.spent);}
 for(uint64_t t=1410;t<=1550;t+=10){s.Update(t,{.20f,0,0},{},.3f);s.ObserveOverlap(false,t,.3f);}assert(!s.spent&&s.armed);
 assert(s.Update(1560,{.25f,0,0},{},.3f));s.Contact(1560);assert(s.spent);
 // Continuous motion can become ready after a real exit, without a full
 // stationary pause. First clear contact cannot repeat before its cadence.
 Swing cycle;Idle(cycle);assert(cycle.Update(220,{.04f,0,0},{},.3f));cycle.Contact(220);unsigned begins{};
 for(uint64_t t=230;t<=620;t+=10){begins+=cycle.Update(t,{.04f+float(t-220)*.0015f,0,0},{},.3f);cycle.ObserveOverlap(false,t,.3f);if(t<570)assert(cycle.spent);}assert(begins==1&&cycle.active);
 // Fresh tracking may start a deliberate stroke already in motion. It does
 // not become stuck waiting for an arbitrary quiet interval.
 Swing moving;unsigned starts{};for(uint64_t t=10;t<=450;t+=10)starts+=moving.Update(t,{float(t-10)*.002f,0,0},{},.3f);assert(starts==1&&moving.active);
 // Air movement stays active beyond the old 550ms window, with no recharges.
 for(uint64_t t=460;t<=1800;t+=10)assert(!moving.Update(t,{float(t-10)*.002f,0,0},{},.3f));assert(moving.active);
 Vec3 stop{float(1800-10)*.002f,0,0};for(uint64_t t=1810;t<=1900;t+=10)moving.Update(t,stop,{},.3f);assert(!moving.active);
 assert(moving.Update(1910,stop+Vec3{.04f,0,0},{},.3f));
 // Small high-frequency jitter cannot start even when its instantaneous
 // velocity is large, nor can it renew a held contact.
 Swing shake;Idle(shake);for(uint64_t t=212;t<=3000;t+=2)assert(!shake.Update(t,{t%4?.003f:-.003f,0,0},{},.3f));assert(!shake.active);
 // Duplicate times preserve state; backwards time, gaps, invalid samples
 // and implausible pose changes discard history and require stabilization.
 Swing time;Idle(time);assert(time.Update(220,{.04f,0,0},{},.3f));assert(!time.Update(220,{.04f,0,0},{},.3f));assert(time.active);
 assert(!time.Update(200,{},{},.3f));assert(!time.active&&!time.armed);assert(!time.Update(500,{},{},.3f));
 time.Update(510,{2,0,0},{},.3f);assert(!time.seeded);time.Update(520,{std::numeric_limits<float>::infinity(),0,0},{},.3f);assert(!time.seeded);
 // Wrist-only blade motion can qualify; twisting an unarmed fist in place
 // does not have a blade lever arm and cannot start a punch.
 auto yaw=[](float a){return Quat{0,std::sin(a*.5f),0,std::cos(a*.5f)};};Swing blade,fist;Idle(blade);Idle(fist);
 assert(blade.Update(220,{},yaw(.08f),.6f));assert(!fist.Update(220,{},yaw(.08f),0));blade.Contact(220);
 for(uint64_t t=230;t<=620;t+=10){blade.Update(t,{},yaw(.08f+float(t-220)*.003f),.6f);blade.ObserveOverlap(false,t,.6f);}assert(!blade.spent);
 assert(Length(RotationStep({},Quat{0,0,0,-1}))<1e-6f);
 auto box=AuthoredBox({0,.388f,0},{},{.1f,.1f,.3f},{1.1f,1.1f,1.1f});assert(box.valid);
 assert(Length(box.center-Vec3{0,.388f,0})<1e-6f);assert(std::abs(box.half.z-.165f)<1e-6f);assert(std::abs(box.half.x-.055f)<1e-6f);assert(box.center.z+box.half.z<1.3156f);
 auto mirror=AuthoredBox({2,3,4},Quat{0,1,0,0},{.1f,.1f,.3f},{-1,2,3});assert(mirror.valid&&std::abs(mirror.half.z-.45f)<1e-6f);
 assert(!AuthoredBox({},{},{.1f,.1f,.3f},{0,1,1}).valid);assert(!AuthoredBox({},{},{.1f,.1f,.3f},{1,1,std::numeric_limits<float>::infinity()}).valid);
}
