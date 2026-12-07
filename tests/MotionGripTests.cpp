#include "MotionGripMath.h"
#include <cassert>
int main(){using namespace gripmath;
 // Native pickaxe palm and attachment rotation from the attack capture.
 Pose native{{.019627f,.037208f,-.094932f},Inv(Normalize({.006515f,.697795f,.716163f,.012292f}))};
 // Real converted pickaxe boxes. The long native damage axis is crosswise
 // through the head; selecting it as a shaft produced a negative interval.
 std::array<BodyBox,2> pickaxe{{
  {{.001710f,-.1214915f,-.000855f},{{{.035094f,0,0},{0,1.039563f,0},{0,0,.057327f}}}},
  {{-.001710f,.347474f,-.017103f},{{{.052197f,0,0},{0,.105738f,0},{0,0,.572131f}}}}
 }};
 auto towardHead=Vec3{0,.302f,-.009f}-native.position;
 for(auto scale:{Vec3{1,1,1},Vec3{1.1f,1.1f,1.1f},Vec3{.8f,1.3f,1.1f}}){
  auto shaft=FindShaft(pickaxe,scale,towardHead);assert(shaft.valid);
  assert(Length(shaft.axis-Vec3{0,1,0})<1e-5f&&std::abs(shaft.bottom+.641273f)<1e-5f);
  // The damage box's local Z width lies along shaft Y: .302 - .09/2.
  auto actual=MakeHandle(native,scale,shaft.axis,shaft.bottom,.257f);
  assert(actual.valid&&std::abs(actual.shift-.28f)<1e-5f&&actual.supportEnd>actual.supportBegin);
 }
 auto headFirst=std::array<BodyBox,2>{pickaxe[1],pickaxe[0]};
 assert(Length(FindShaft(headFirst,{1.1f,1.1f,1.1f},towardHead).axis-Vec3{0,1,0})<1e-5f);
 auto rotated=pickaxe;Quat quarterTurn{0,0,std::sin(.785398163f),std::cos(.785398163f)};
 for(auto& box:rotated){box.center=Rotate(quarterTurn,box.center);for(auto& span:box.spans)span=Rotate(quarterTurn,span);}
 auto turned=FindShaft(rotated,{1,1,1},Rotate(quarterTurn,towardHead));
 assert(turned.valid&&Length(turned.axis-Rotate(quarterTurn,{0,1,0}))<1e-5f);
 assert(!FindShaft({}, {1,1,1},towardHead).valid);
 auto cube=std::array<BodyBox,1>{{{{},{{{.3f,0,0},{0,.3f,0},{0,0,.3f}}}}}};
 assert(!FindShaft(cube,{1,1,1},towardHead).valid);
 assert(!FindShaft(pickaxe,{NAN,1,1},towardHead).valid);
 // Pickaxe visual's authored handle collider ends at -0.641273 in root Y.
 auto handle=MakeHandle(native,{1,1,1},{0,1,0},-.641273f,.072f);
 assert(handle.valid&&std::abs(handle.shift-.28f)<1e-6f);
 assert(std::abs(handle.right.position.y-(-.242792f))<1e-6f);
 assert(handle.supportBegin<handle.supportEnd&&handle.supportEnd<=-.12f);
 auto shortHandle=MakeHandle(native,{1,1,1},{0,1,0},-.12f,.25f);
 assert(!shortHandle.valid); // Not enough butt-side room for two palms.
 auto compact=MakeHandle(native,{1,1,1},{0,1,0},-.30f,.25f);
 assert(compact.valid&&compact.shift<.10f&&compact.supportBegin<=-.12f);
 assert(!MakeHandle(native,{1,1,1},{0,0,0},-.5f,.072f).valid);
 assert(!MakeHandle(native,{0,1,1},{0,1,0},-.5f,.072f).valid);
 // Captured default Broadsword hands: its 16.7cm hilt is too short for the
 // old synthetic shaft interval. Native offhand pose works without geometry.
 NativeGrips sword{
  {{.0196288f,.0372097f,-.0949308f},Normalize({-.0065150f,-.6977949f,-.7161626f,.0122921f})},
  {{-.0758510f,-.0747277f,-.0575103f},Normalize({.1744123f,.7078953f,.6463846f,-.2250589f})},
  {1.1f,1.1f,1.1f}};
 auto nativeSword=FromNative(sword);assert(nativeSword.valid&&nativeSword.shift==0);
 assert(nativeSword.supportBegin==0&&nativeSword.supportEnd==0);
 assert(Length(nativeSword.right.position-sword.right.position)<1e-6f);
 assert(Length(nativeSword.supportBase-sword.left.position)<1e-6f);
 assert(std::abs(Length(Multiply(sword.left.position-sword.right.position,sword.scale))-.166992f)<1e-5f);
 auto crowded=handle;crowded.right=sword.right;crowded.right.position=sword.left.position;crowded.shift=.28f;
 assert(Length(FromNative(sword,&crowded).right.position-sword.right.position)<1e-6f);
 for(float yaw:{-2.f,-.3f,.6f,2.4f}){
  Pose tracked{{3,1,-2},{0,std::sin(yaw*.5f),0,std::cos(yaw*.5f)}},weapon{};
  assert(MainPose(tracked,nativeSword.right,sword.scale,weapon));
  auto visible=Point(weapon,sword.scale,sword.left.position);Vec3 selected{};float miss{};
  assert(Nearest(nativeSword,weapon,sword.scale,visible,selected,miss)&&miss<1e-5f);
  assert(Length(selected-sword.left.position)<1e-6f);
  auto approachable=visible+Vec3{.19f,0,0};
  assert(Nearest(nativeSword,weapon,sword.scale,approachable,selected,miss)&&miss<GrabRadius);
  auto away=visible+Vec3{.21f,0,0};
  assert(Nearest(nativeSword,weapon,sword.scale,away,selected,miss)&&miss>GrabRadius);
  // Two-handed aiming rotates rigidly about the main grip. Both authored
  // hand orientations follow the same root, without stretching the hilt.
  Pose steered{};auto destination=tracked.position+Scale(Unit({-.2f,.3f,.7f}),.167f);
  assert(Steer(tracked,nativeSword.right,sword.left.position,destination,sword.scale,steered));
  assert(Length(Point(steered,sword.scale,sword.right.position)-tracked.position)<1e-5f);
  assert(Length(Unit(Point(steered,sword.scale,sword.left.position)-tracked.position)-Unit(destination-tracked.position))<1e-5f);
  auto leftWorld=Mul(steered.rotation,sword.left.rotation);
  assert(RotationAgreement(Normalize(Mul(Inv(steered.rotation),leftWorld)),sword.left.rotation)>.99999f);
 }
 NativeGrips pickDefaults{native,{{-.027206f,-.446086f,-.091794f},{}},{1.1f,1.1f,1.1f}};
 auto lowered=MakeHandle(native,pickDefaults.scale,{0,1,0},-.641273f,.257f);
 auto nativePick=FromNative(pickDefaults,&lowered);
 assert(nativePick.valid&&std::abs(nativePick.shift-.28f)<1e-6f);
 assert(Length(nativePick.right.position-lowered.right.position)<1e-6f);
 assert(Length(nativePick.supportBase-pickDefaults.left.position)<1e-6f); // Exact native offhand, not synthetic.
 assert(FromNative(pickDefaults).valid); // Missing colliders cannot disable support.
 auto small=sword;small.left.position=small.right.position+Vec3{0,-.065f,0};
 auto compactNative=FromNative(small);Pose shortRoot{};
 assert(compactNative.valid&&Steer({{1,1,1},{}},small.right,small.left.position,{1,1,1.0715f},small.scale,shortRoot));
 small.left.position=small.right.position;assert(!FromNative(small).valid);
 small=sword;small.scale.x=NAN;assert(!FromNative(small).valid);
 small=sword;small.left.rotation={0,0,0,0};assert(!FromNative(small).valid);
 // Equip poses must settle before caching. Native samples come from
 // distinct frames over750ms; duplicate views, pose/scale changes and
 // interrupted captures cannot accidentally finish a previous weapon.
 NativeCapture capture;
 assert(!capture.Observe(10,1000,sword));
 assert(!capture.Observe(10,1900,sword)&&capture.count==1);
 assert(!capture.Observe(11,1910,sword));
 assert(capture.Observe(12,1920,sword)&&capture.count==3);
 auto noise=sword;noise.left.position.x+=.0005f;
 assert(capture.Observe(13,1930,noise));
 auto sign=noise;sign.left.rotation={-sign.left.rotation.x,-sign.left.rotation.y,-sign.left.rotation.z,-sign.left.rotation.w};
 assert(capture.Observe(14,1940,sign)); // Quaternion double cover is the same pose.
 auto transition=sword;transition.left.position.y+=.05f;
 assert(!capture.Observe(15,1950,transition)&&capture.count==1);
 assert(!capture.Observe(16,2700,transition));
 assert(capture.Observe(17,2701,transition));
 auto twist=transition;twist.left.rotation=Normalize(Mul({0,std::sin(.15f),0,std::cos(.15f)},twist.left.rotation));
 assert(!capture.Observe(18,2710,twist)&&capture.count==1);
 auto resized=twist;resized.scale={1.2f,1.2f,1.2f};
 assert(!capture.Observe(19,2720,resized)&&capture.count==1);
 assert(!capture.Observe(1,2730,resized)&&capture.count==1); // New native frame sequence.
 assert(!capture.Observe(2,100,resized)&&capture.count==1); // Clock rewind.
 capture.Clear();assert(!capture.Observe(3,3000,sword)&&capture.count==1);
 auto broken=sword;broken.left.position.x=NAN;
 assert(!capture.Observe(4,3300,broken)&&capture.count==0);
 assert(!capture.Observe(5,3400,sword));
 assert(!capture.Observe(6,3450,sword));
 assert(!capture.Observe(7,3500,sword));
 assert(!capture.Observe(7,4300,sword)); // Same-frame time alone is insufficient.
 assert(capture.Observe(8,4310,sword));
 // Stage88 cached an equip-blend pickaxe point at Y=-.3811. The clean
 // settled native hand is Y=-.4455, confirmed in eight live samples.
 // A150ms plateau must not freeze the earlier high grip permanently.
 NativeGrips settledPick=pickDefaults;
 settledPick.left={{-.0267693f,-.4455061f,-.0912157f},Normalize({.0363625f,-.7439726f,-.6609199f,-.0914741f})};
 auto equipPick=settledPick;equipPick.left.position={-.0448f,-.3811f,-.0638f};
 assert(!SameNative(equipPick,settledPick));
 auto idleNoise=settledPick;idleNoise.left.position.x+=.001f;assert(SameNative(idleNoise,settledPick));
 NativeCapture equipping;
 assert(!equipping.Observe(1,0,equipPick));assert(!equipping.Observe(2,75,equipPick));
 assert(!equipping.Observe(3,150,equipPick));
 assert(!equipping.Observe(4,200,settledPick)&&equipping.count==1);
 for(int i=5;i<=18;++i)assert(!equipping.Observe(i,200+(i-4)*50,settledPick));
 assert(equipping.Observe(19,950,settledPick));
 assert(SameNative(equipping.latest,settledPick));
 auto settledHandle=FromNative(equipping.latest,&lowered);
 assert(settledHandle.valid&&Length(settledHandle.supportBase-settledPick.left.position)<1e-6f&&std::abs(settledHandle.shift-.28f)<1e-6f);
 for(float yaw:{-2.f,-.3f,.6f,2.4f})for(auto scale:{Vec3{1,1,1},Vec3{.8f,1.3f,1.1f}}){
  Pose wrist{{3,4,-2},{0,std::sin(yaw*.5f),0,std::cos(yaw*.5f)}};Pose root{};
  assert(MainPose(wrist,handle.right,scale,root));
  assert(Length(Point(root,scale,handle.right.position)-wrist.position)<1e-5f);
  assert(Length(Rotate(Mul(root.rotation,handle.right.rotation),{0,0,1})-Rotate(wrist.rotation,{0,0,1}))<1e-5f);
  auto support=handle.right.position-Scale(handle.axis,.20f);auto point=Point(root,scale,support);
  assert(Length(Local(root,scale,point)-support)<1e-5f);
  Vec3 grab{};float distance{};assert(Nearest(handle,root,scale,point,grab,distance));assert(distance<1e-5f&&Length(grab-support)<1e-5f);
  assert(Dot(grab-handle.right.position,handle.axis)<0);
  auto bladeSide=Point(root,scale,handle.right.position+Scale(handle.axis,.20f));
  assert(Nearest(handle,root,scale,bladeSide,grab,distance)&&distance>GrabRadius);
  for(auto direction:{Vec3{0,1,0},Vec3{.4f,.3f,.7f},Vec3{0,-1,0}}){
   auto left=wrist.position+Scale(Unit(direction),.55f);Pose two{};
   assert(Steer(wrist,handle.right,support,left,scale,two));
   assert(Length(Point(two,scale,handle.right.position)-wrist.position)<1e-5f);
   auto solved=Point(two,scale,support)-wrist.position;
   assert(Length(Unit(solved)-Unit(left-wrist.position))<1e-5f);
   assert(std::abs(Length(solved)-Length(Multiply(support-handle.right.position,scale)))<1e-5f);
  }
  assert(!Steer(wrist,handle.right,support,wrist.position,scale,root));
 }
 Pose root{};assert(!MainPose({{NAN,0,0},{}},handle.right,{1,1,1},root));
 // Offhand palm can sit on the other side of the shaft; preserve that
 // transverse offset when finding and steering the captured grab point.
 auto mirrored=handle;mirrored.supportBase.x=-.027206f;mirrored.supportBase.z=-.091794f;
 Pose wrist{{2,1,-3},{}};assert(MainPose(wrist,handle.right,{1,1,1},root));
 auto leftPoint=mirrored.supportBase-Scale(mirrored.axis,.18f);Vec3 point{};float distance{};
 assert(Nearest(mirrored,root,{1,1,1},Point(root,{1,1,1},leftPoint),point,distance));
 assert(distance<1e-5f&&Length(point-leftPoint)<1e-5f);
 auto tilted=handle;tilted.axis=Unit({1,1,0});tilted.supportBase={0,0,0};
 Vec3 anisotropic{.7f,1.4f,1};Pose tiltedRoot{{3,1,2},{}};
 auto shaftDirection=Multiply(tilted.axis,anisotropic);auto perpendicular=Scale(Unit(Cross(shaftDirection,{0,0,1})),.1f);
 auto nearPoint=Point(tiltedRoot,anisotropic,Scale(tilted.axis,-.2f))+perpendicular;
 assert(Nearest(tilted,tiltedRoot,anisotropic,nearPoint,point,distance));
 assert(Length(point-Scale(tilted.axis,-.2f))<1e-5f&&std::abs(distance-.1f)<1e-5f);
 // Held squeeze at equip cannot acquire. A miss consumes that press, so
 // sweeping a held controller through the shaft cannot cause a surprise grab.
 Grab grab;assert(!grab.Update(1,true,true,{0,.2f,0})&&!grab.held);
 assert(!grab.Update(0,true,false,{})&&grab.armed);
 assert(!grab.Update(.8f,true,false,{})&&!grab.armed);
 assert(!grab.Update(.8f,true,true,{0,.2f,0})&&!grab.held);
 grab.Update(0,true,false,{});assert(grab.Update(.8f,true,true,leftPoint)&&grab.held);
 assert(!grab.Update(.4f,true,false,{})&&grab.held&&Length(grab.point-leftPoint)<1e-6f);
 assert(grab.Update(.1f,true,false,{})&&!grab.held&&grab.armed);
 assert(grab.Update(.9f,true,true,leftPoint)&&grab.held);
 assert(grab.Update(.9f,false,true,leftPoint)&&!grab.held&&!grab.armed);
 assert(!grab.Update(.9f,true,true,leftPoint)&&!grab.held);
 grab.Update(0,true,false,{});grab.Update(.9f,true,true,leftPoint);grab.Cancel();
 assert(!grab.held&&!grab.armed);
 assert(!grab.Update(NAN,true,true,leftPoint));
 // Exercise real proximity, squeeze ownership and attachment transitions
 // together: native quick select must remain available away from the butt.
 SqueezeRoute route;Grab contact;
 Pose inputRoot{};assert(MainPose(wrist,handle.right,{1,1,1},inputRoot));
 auto validPoint=Point(inputRoot,{1,1,1},handle.supportBase-Scale(handle.axis,.20f));
 auto wrongPoint=Point(inputRoot,{1,1,1},handle.supportBase+Scale(handle.axis,.20f));
 auto frame=[&](float squeeze,Vec3 left,bool gameplay=true,bool tracked=true){
  Vec3 candidate{};float distance{};bool candidateValid=Nearest(handle,inputRoot,{1,1,1},left,candidate,distance);
  bool close=candidateValid&&distance<=GrabRadius;
  route.Update(squeeze,tracked,gameplay&&candidateValid,close);
  contact.Update(squeeze,gameplay&&tracked,route.Consumed()&&close,candidate);
  return squeeze>.55f&&!route.Consumed();
 };
 assert(frame(.9f,wrongPoint)&&!contact.held); // Initial held input stays native.
 frame(0,wrongPoint);assert(frame(.9f,wrongPoint)&&!contact.held);
 assert(frame(.9f,validPoint)&&!contact.held); // Cannot steal an existing native press.
 frame(0,validPoint);assert(!frame(.9f,validPoint)&&contact.held);
 assert(!frame(.9f,wrongPoint)&&contact.held); // Owned grab doesn't become LB mid-hold.
 assert(!frame(.9f,validPoint,false)&&!contact.held); // Menu drops attachment only.
 assert(!frame(0,validPoint,false,false)); // Tracking loss is not genuine release.
 assert(!frame(.9f,validPoint,false,true));
 frame(0,wrongPoint);assert(frame(.9f,wrongPoint)&&!contact.held);
 frame(0,validPoint,false);assert(frame(.9f,validPoint,false)); // Normal menu LB.
 assert(frame(.9f,validPoint,true)&&!contact.held); // Entering gameplay can't steal it.
 frame(0,validPoint);frame(0,validPoint,true,false);
 assert(frame(.9f,validPoint,true,true)&&!contact.held); // Reconnect while held stays native.
 frame(0,validPoint);assert(!frame(.9f,validPoint)&&contact.held);
 // Wider reach still decides native LB ownership only on a fresh squeeze.
 // Approach from across the shaft so projection cannot shorten the miss.
 auto across=Rotate(inputRoot.rotation,Scale(Unit(Cross(Multiply(handle.axis,{1,1,1}),{0,0,1})),1));
 auto reachable=validPoint+Scale(across,.19f),unreachable=validPoint+Scale(across,.21f);
 frame(0,unreachable);assert(frame(.9f,unreachable)&&!contact.held);
 assert(frame(.9f,reachable)&&!contact.held);
 frame(0,reachable);assert(!frame(.9f,reachable)&&contact.held);
 frame(0,reachable);
 // Captured Stage86 order: pre-skin applies a root; native LateUpdate
 // restores it by exactly28cm before both camera callbacks. The current
 // frame snapshot must put the rigid tool back at the skinned hand pose.
 RenderPose rendering;Pose wanted{};assert(MainPose(wrist,handle.right,{1,1,1},wanted));
 assert(rendering.Save(42,wanted));auto nativeRestored=wanted;
 nativeRestored.position=nativeRestored.position-Rotate(wanted.rotation,Scale(handle.axis,.28f));
 assert(std::abs(Length(nativeRestored.position-wanted.position)-.28f)<1e-5f);
 auto butt=handle.supportBase+Scale(handle.axis,handle.supportBegin);
 Vec3 nearest{};float miss{};
 assert(Nearest(handle,wanted,{1,1,1},Point(nativeRestored,{1,1,1},butt),nearest,miss)&&miss>GrabRadius);
 for(unsigned view=0;view<4;++view){Pose rendered{};assert(rendering.Select(42,rendered));
  assert(Length(rendered.position-wanted.position)<1e-6f);
  auto visibleGrab=Point(rendered,{1,1,1},butt);
  assert(Nearest(handle,wanted,{1,1,1},visibleGrab,nearest,miss)&&miss<1e-5f);
 }
 Pose previous{};assert(!rendering.Select(43,previous)); // No stale pose in a skipped frame.
 // The melee steering pose is computed from tracked controllers alone.
 // Applying any common game translation/yaw gives the same local result.
 Pose trackedRight{{.3f,1.2f,.4f},Normalize({.1f,.2f,.3f,.9f})},trackedLeft{{-.1f,1.1f,.65f},{}};
 Quat wristOffset=Normalize({-.1f,.4f,.1f,.9f});Pose tracking{};
 assert(TrackingWrist(trackedRight,trackedLeft,wristOffset,handle,leftPoint,{1,1,1},tracking));
 for(float yaw:{-2.f,-.3f,.6f,2.4f}){Quat heading{0,std::sin(yaw*.5f),0,std::cos(yaw*.5f)};Vec3 body{30,-5,40};
  auto transform=[&](Pose p){return Pose{body+Rotate(heading,p.position),Normalize(Mul(heading,p.rotation))};};Pose world{};
  assert(TrackingWrist(transform(trackedRight),transform(trackedLeft),wristOffset,handle,leftPoint,{1,1,1},world));
  assert(Length(Rotate(Inv(heading),world.position-body)-tracking.position)<1e-5f);
  assert(RotationAgreement(Normalize(Mul(Inv(heading),world.rotation)),tracking.rotation)>.99999f);
 }
 rendering.Clear();assert(!rendering.Select(42,previous)); // Menu/load/tracking cancellation.
 assert(!rendering.Save(-1,wanted));assert(!rendering.Save(44,{{NAN,0,0},{}}));
}
