#include "MotionShotData.h"
#include "MotionBowAim.h"
#include "MotionThrowData.h"
#include <cassert>
int main(){motionshot::Data a{},b{};a.fill(0x5a);uintptr_t hero=0x12345678;memcpy(a.data(),&hero,sizeof(hero));auto original=a;assert(motionshot::Redirect(a,hero,{1,2,3},{0,0,1},{0,1,0},b));assert(a==original);for(unsigned i=0;i<a.size();++i)if(i<64||i>=88)assert(a[i]==b[i]);Vec3 p{};memcpy(&p,b.data()+64,sizeof(p));assert(p.x==1&&p.y==2&&p.z==3);assert(!motionshot::Redirect(a,hero+1,{1,2,3},{0,0,1},{0,1,0},b));assert(!motionshot::Redirect(a,0,{1,2,3},{0,0,1},{0,1,0},b));assert(!motionshot::Redirect(a,hero,{NAN,2,3},{0,0,1},{0,1,0},b));assert(!motionshot::Redirect(a,hero,{1,2,3},{0,0,0},{0,1,0},b));
 for(auto source:{Vec3{3,4,0},Vec3{0,-30,0},Vec3{-2,0,0}}){Vec3 redirected{};assert(motionshot::RedirectVelocity(source,{0,0,1},redirected));assert(std::abs(motionmath::Length(redirected)-motionmath::Length(source))<1e-5f);assert(redirected.x==0&&redirected.y==0&&redirected.z>0);}
 Vec3 untouched{1,2,3};assert(!motionshot::RedirectVelocity({0,0,0},{0,0,1},untouched));assert(!motionshot::RedirectVelocity({NAN,0,0},{0,0,1},untouched));assert(!motionshot::RedirectVelocity({0,0,5},{NAN,0,0},untouched));assert(!motionshot::RedirectVelocity({0,0,5},{0,0,0},untouched));assert(untouched.x==1&&untouched.y==2&&untouched.z==3);
 // A native bow muzzle can face a different direction than controller +Z.
 // Its direction and origin must survive arbitrary animation and IK bases.
 using namespace motionmath;using motioncal::Pose;
 Pose localMuzzle{{-.02079f,.16432f,.08532f},Normalize({-.006958f,.710493f,.703568f,-.012043f})};
 for(float yaw:{0.f,.7f,2.8f}){
  Pose nativeWrist{{12,3,-6},Normalize({.3f,-.1f,.4f,.86f})};
  Pose controller{{2,1,5},{0,std::sin(yaw*.5f),0,std::cos(yaw*.5f)}};
  auto wristOffset=Normalize(Quat{-.0802123f,-.696472f,-.692935f,.168327f});
  Pose desiredWrist{controller.position,Normalize(Mul(controller.rotation,wristOffset))};
  auto muzzle=motioncal::Apply(nativeWrist,localMuzzle);auto expected=motioncal::Apply(desiredWrist,localMuzzle);
  motionbow::Ray ray{};assert(motionbow::Rebase(nativeWrist,muzzle,desiredWrist,ray));
  assert(Length(ray.origin-expected.position)<1e-5f);
  assert(Length(ray.direction-Rotate(expected.rotation,{0,0,1}))<1e-5f);
  assert(Length(ray.up-Rotate(expected.rotation,{0,1,0}))<1e-5f);
  assert(std::abs(Dot(ray.direction,ray.up))<1e-5f);
  assert(Length(ray.direction-Rotate(controller.rotation,{0,0,1}))>.1f);
  motionbow::Ray unchanged{};assert(motionbow::Rebase(desiredWrist,expected,desiredWrist,unchanged));
  assert(Length(unchanged.direction-ray.direction)<1e-5f&&Length(unchanged.origin-ray.origin)<1e-5f);
 }
 motionbow::Ray kept{{7,8,9},{1,0,0},{0,1,0}};
 assert(!motionbow::Rebase({},{{NAN,0,0},{}},{},kept));
 assert(!motionbow::Rebase({},{{3,0,0},{}},{},kept));
 assert(!motionbow::Rebase({},{{0,0,0},{0,0,0,0}},{},kept));
 assert(kept.origin.x==7&&kept.direction.x==1);
 // Captured BowHold -> BowRelease slot poses: native recoil must neither
 // steer the arrow nor move the visible bow, but controller movement must.
 motionbow::ReleaseGrip grip;Pose chosen{};
 Pose heldSlot{{-.027166f,.095225f,-.053517f},Normalize({-.085506f,.722162f,.676514f,-.116186f})};
 assert(!grip.Select(motionbow::Phase::Release,heldSlot,chosen)&&!grip.valid);
 assert(!grip.Select(motionbow::Phase::Aiming,heldSlot,chosen)&&grip.valid);
 Pose nativeWrist{{3,4,5},Normalize({.2f,.3f,-.1f,.92f})};Pose muzzleChild{{0,.02f,.15f},{}};
 for(auto recoil:{Quat{-.039833f,.728969f,.680126f,-.066685f},Quat{.005498f,.732473f,.680581f,-.016201f},Quat{.072774f,.729577f,.677307f,.060626f}}){
  Pose animatedSlot{{-.025703f,.096363f,-.053344f},Normalize(recoil)};
  assert(grip.Select(motionbow::Phase::Release,animatedSlot,chosen));
  assert(Length(chosen.position-heldSlot.position)<1e-6f);
  for(float yaw:{-.6f,.2f,1.1f}){
   Pose trackedWrist{{2,1,-3},{0,std::sin(yaw*.5f),0,std::cos(yaw*.5f)}};
   auto nativeSlot=motioncal::Apply(nativeWrist,animatedSlot);auto rawMuzzle=motioncal::Apply(nativeSlot,muzzleChild);
   auto pinnedSlot=motioncal::Apply(trackedWrist,chosen);auto visibleMuzzle=motioncal::Apply(pinnedSlot,muzzleChild);
   motionbow::Ray ray{};assert(motionbow::Rebase(nativeSlot,rawMuzzle,pinnedSlot,ray));
   assert(Length(ray.origin-visibleMuzzle.position)<1e-5f);
   assert(Length(ray.direction-Rotate(visibleMuzzle.rotation,{0,0,1}))<1e-5f);
   assert(Length(ray.up-Rotate(visibleMuzzle.rotation,{0,1,0}))<1e-5f);
  }
 }
 assert(!grip.Select(motionbow::Phase::Other,heldSlot,chosen)&&!grip.valid);
 assert(!grip.Select(motionbow::Phase::Release,heldSlot,chosen));
 assert(!grip.Select(motionbow::Phase::Aiming,{{NAN,0,0},{}},chosen)&&!grip.valid);
 assert(!grip.Select(motionbow::Phase::Aiming,heldSlot,chosen)&&grip.valid);
 assert(!grip.Select(motionbow::Phase::Other,{{NAN,0,0},{}},chosen)&&!grip.valid);
 // The native throwable awaits its asset after taking the launch snapshot.
 std::array<uint8_t,motionthrow::StateSize> throwing{};throwing.fill(0x5a);
 int initial=-1;memcpy(throwing.data(),&initial,sizeof(initial));
 Vec3 nativeVelocity{16.36114f,.43861f,25.14201f},handOrigin{1,2,3},handAim{-.8f,.6f,0};
 memcpy(throwing.data()+motionthrow::VelocityOffset,&nativeVelocity,sizeof(nativeVelocity));
 motionthrow::NullableRotation blade{1,{},Normalize({.2f,.3f,-.1f,.92f})};
 memcpy(throwing.data()+motionthrow::RotationOffset,&blade,sizeof(blade));throwing[motionthrow::OffsetFlag]=1;
 auto nativeThrow=throwing;
 assert(!motionthrow::Redirect(throwing.data(),hero+1,hero,handOrigin,handAim)&&throwing==nativeThrow);
 assert(!motionthrow::Redirect(throwing.data(),hero,0,handOrigin,handAim)&&throwing==nativeThrow);
 assert(!motionthrow::Redirect(throwing.data(),hero,hero,{NAN,0,0},handAim)&&throwing==nativeThrow);
 assert(!motionthrow::Redirect(throwing.data(),hero,hero,handOrigin,{0,0,0})&&throwing==nativeThrow);
 assert(motionthrow::Redirect(throwing.data(),hero,hero,handOrigin,handAim));
 for(size_t i=0;i<throwing.size();++i)if(!(i>=24&&i<48)&&i!=48&&!(i>=124&&i<140))assert(throwing[i]==nativeThrow[i]);
 Vec3 shot{},speed{};memcpy(&shot,throwing.data()+24,sizeof(shot));memcpy(&speed,throwing.data()+36,sizeof(speed));
 assert(Length(shot-handOrigin)<1e-6f&&Length(Unit(speed)-handAim)<1e-6f);
 assert(std::abs(Length(speed)-Length(nativeVelocity))<1e-5f&&throwing[48]==0);
 motionthrow::NullableRotation changedBlade{};memcpy(&changedBlade,throwing.data()+120,sizeof(changedBlade));
 assert(std::abs(Dot(Rotate(blade.value,{0,0,1}),Unit(nativeVelocity))-Dot(Rotate(changedBlade.value,{0,0,1}),Unit(speed)))<1e-5f);
 int resume=0;memcpy(throwing.data(),&resume,sizeof(resume));auto capturedThrow=throwing;
 assert(!motionthrow::Redirect(throwing.data(),hero,hero,{8,9,10},{1,0,0})&&throwing==capturedThrow);
 throwing=nativeThrow;Quat invalid{0,0,0,0};memcpy(throwing.data()+124,&invalid,sizeof(invalid));auto invalidThrow=throwing;
 assert(!motionthrow::Redirect(throwing.data(),hero,hero,handOrigin,handAim)&&throwing==invalidThrow);
 throwing[120]=0;assert(motionthrow::Redirect(throwing.data(),hero,hero,handOrigin,handAim));
}
