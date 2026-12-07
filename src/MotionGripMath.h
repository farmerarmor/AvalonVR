#pragma once
#include "MotionCalibration.h"
#include <array>
#include <span>
namespace gripmath {
using namespace motionmath;using motioncal::Pose;
inline constexpr float GrabRadius=.20f;
inline constexpr uint64_t NativeSettleMs=750;
inline Vec3 Multiply(Vec3 a,Vec3 b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline Vec3 Divide(Vec3 a,Vec3 b){return {a.x/b.x,a.y/b.y,a.z/b.z};}
inline bool ScaleValid(Vec3 s){return Finite(s)&&s.x>.05f&&s.y>.05f&&s.z>.05f&&s.x<4&&s.y<4&&s.z<4;}
inline Vec3 Point(Pose root,Vec3 scale,Vec3 local){return root.position+Rotate(root.rotation,Multiply(local,scale));}
inline Vec3 Local(Pose root,Vec3 scale,Vec3 world){return Divide(Rotate(Inv(root.rotation),world-root.position),scale);}
// Authored visual boxes, expressed in weapon-root space. Each span is one
// full box edge, including its local rotation and scale. The damage box can
// run crosswise through an axe head and must not define the handle axis.
struct BodyBox {Vec3 center{};std::array<Vec3,3> spans{};};
struct Shaft {Vec3 axis{};float bottom{};bool valid{};};
inline Shaft FindShaft(std::span<const BodyBox> boxes,Vec3 scale,Vec3 towardHead){
 Shaft result{};if(boxes.empty()||!ScaleValid(scale)||!Finite(towardHead)||Length(towardHead)<.01f)return result;
 auto direction=Unit(Multiply(towardHead,scale));float best{};
 for(const auto& box:boxes){
  if(!Finite(box.center))return {};
  std::array<float,3> lengths{};for(unsigned i=0;i<3;++i){if(!Finite(box.spans[i]))return {};lengths[i]=Length(Multiply(box.spans[i],scale));}
  for(unsigned i=0;i<3;++i){float transverse=std::max(lengths[(i+1)%3],lengths[(i+2)%3]);
   if(lengths[i]<.25f||lengths[i]>3.f||transverse<=0||lengths[i]<transverse*3.f)continue;
   auto edge=Unit(Multiply(box.spans[i],scale));float alignment=std::abs(Dot(edge,direction));if(alignment<.5f)continue;
   float score=lengths[i]*alignment;if(score>best){best=score;result.axis=Unit(box.spans[i]);}
  }
 }
 if(!best)return result;if(Dot(result.axis,towardHead)<0)result.axis=Scale(result.axis,-1);
 result.bottom=INFINITY;for(const auto& box:boxes){float edge=Dot(box.center,result.axis);for(auto span:box.spans)edge-=.5f*std::abs(Dot(span,result.axis));result.bottom=std::min(result.bottom,edge);}
 result.valid=std::isfinite(result.bottom);return result;
}
struct Handle {Pose right{};Vec3 axis{0,1,0},supportBase{};float supportBegin{},supportEnd{},shift{};bool valid{};};
struct NativeGrips {Pose right{},left{};Vec3 scale{1,1,1};};
inline bool ValidNative(const NativeGrips& grips){
 if(!ScaleValid(grips.scale)||!Finite(grips.right.position)||!Finite(grips.left.position)||!Valid(grips.right.rotation)||!Valid(grips.left.rotation))return false;
 float separation=Length(Multiply(grips.left.position-grips.right.position,grips.scale));
 return Length(grips.right.position)<1.5f&&Length(grips.left.position)<3.f&&separation>=.035f&&separation<=1.3f;
}
inline Handle FromNative(const NativeGrips& grips,const Handle* lower=nullptr){
 Handle out{};if(!ValidNative(grips))return out;
 out.right=grips.right;out.supportBase=grips.left.position;out.axis=Unit(grips.right.position-grips.left.position);out.valid=true;
 // Keep the native offhand point. Optional long-shaft lowering may not cross
 // that point or crowd the two palms together; short hilts keep native main.
 if(lower&&lower->valid&&lower->shift>0){float alongScale=Length(Multiply(lower->axis,grips.scale));float room=Dot(grips.right.position-grips.left.position,lower->axis)*alongScale;
  if(room>=lower->shift+.08f){out.right=lower->right;out.axis=lower->axis;out.shift=lower->shift;}
 }
 return out;
}
inline float RotationAgreement(Quat a,Quat b){return std::abs(a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w);}
inline bool SameNative(const NativeGrips& a,const NativeGrips& b){
 return Length(a.scale-b.scale)<.001f&&Length(Multiply(a.right.position-b.right.position,b.scale))<.005f&&Length(Multiply(a.left.position-b.left.position,b.scale))<.005f&&
  RotationAgreement(a.right.rotation,b.right.rotation)>.999f&&RotationAgreement(a.left.rotation,b.left.rotation)>.999f;
}
struct NativeCapture {
 NativeGrips anchor{},latest{};int lastFrame{-1};uint64_t since{};unsigned count{};
 void Clear(){*this={};}
 bool Observe(int frame,uint64_t now,const NativeGrips& sample){
  if(frame<0||!ValidNative(sample)){Clear();return false;}
  if(frame==lastFrame)return false; // Extra skin/eye callbacks are not new native samples.
  bool stable=count&&frame>lastFrame&&now>=since&&Length(sample.scale-anchor.scale)<.001f&&
   Length(Multiply(sample.right.position-anchor.right.position,sample.scale))<=.004f&&Length(Multiply(sample.left.position-anchor.left.position,sample.scale))<=.004f&&
   RotationAgreement(sample.right.rotation,anchor.right.rotation)>=.9995f&&RotationAgreement(sample.left.rotation,anchor.left.rotation)>=.9995f;
  if(!stable){anchor=sample;since=now;count=1;}else ++count;
  latest=sample;lastFrame=frame;return count>=3&&now-since>=NativeSettleMs;
 }
};
inline Handle MakeHandle(Pose nativeGrip,Vec3 scale,Vec3 axis,float meshBottom,float bladeBottom){
 Handle out{};if(!Finite(nativeGrip.position)||!Valid(nativeGrip.rotation)||!ScaleValid(scale)||!Finite(axis)||Length(axis)<.9f||!std::isfinite(meshBottom)||!std::isfinite(bladeBottom))return out;
 axis=Unit(axis);float alongScale=Length(Multiply(axis,scale));float current=Dot(nativeGrip.position,axis);
 // Leave the butt side for the left hand. The right hand may move down the
 // shaft, but must leave room for a second palm and separation below it.
 float lower=std::max(meshBottom+.24f/alongScale,current-.28f/alongScale);lower=std::min(lower,current);
 out.right=nativeGrip;out.right.position=out.right.position+Scale(axis,lower-current);out.axis=axis;out.shift=(current-lower)*alongScale;out.supportBase=out.right.position;
 out.supportBegin=std::max(-.65f/alongScale,meshBottom+.08f/alongScale-lower);out.supportEnd=-.12f/alongScale;
 out.valid=lower<bladeBottom-.05f/alongScale&&out.supportBegin<=out.supportEnd&&out.supportBegin>=-2.f;return out;
}
inline bool Nearest(const Handle& handle,Pose root,Vec3 scale,Vec3 world,Vec3& point,float& distance){
 if(!handle.valid||!ScaleValid(scale)||!Finite(world)||!Finite(root.position)||!Valid(root.rotation))return false;
 auto direction=Rotate(root.rotation,Multiply(handle.axis,scale));float norm=Dot(direction,direction);if(norm<1e-6f)return false;
 float along=std::clamp(Dot(world-Point(root,scale,handle.supportBase),direction)/norm,handle.supportBegin,handle.supportEnd);
 point=handle.supportBase+Scale(handle.axis,along);distance=Length(Point(root,scale,point)-world);return std::isfinite(distance);
}
inline bool MainPose(Pose rightWrist,Pose rightGrip,Vec3 scale,Pose& root){
 if(!Finite(rightWrist.position)||!Valid(rightWrist.rotation)||!Finite(rightGrip.position)||!Valid(rightGrip.rotation)||!ScaleValid(scale))return false;
 auto q=Normalize(Mul(rightWrist.rotation,Inv(rightGrip.rotation)));root={rightWrist.position-Rotate(q,Multiply(rightGrip.position,scale)),q};return Finite(root.position);
}
inline bool Steer(Pose rightWrist,Pose rightGrip,Vec3 support,Vec3 left,Vec3 scale,Pose& root){
 if(!MainPose(rightWrist,rightGrip,scale,root)||!Finite(support)||!Finite(left))return false;
 auto from=Rotate(root.rotation,Multiply(support-rightGrip.position,scale));auto to=left-rightWrist.position;
 float separation=Length(to);if(Length(from)<.035f||separation<.035f||separation>1.3f)return false;
 root.rotation=Normalize(Mul(FromTo(from,to),root.rotation));root.position=rightWrist.position-Rotate(root.rotation,Multiply(rightGrip.position,scale));return Finite(root.position)&&Valid(root.rotation);
}
inline bool TrackingWrist(Pose right,Pose left,Quat wristOffset,const Handle& handle,Vec3 support,Vec3 scale,Pose& output){
 if(!handle.valid||!Valid(wristOffset))return false;
 right.rotation=Normalize(Mul(right.rotation,wristOffset));Pose root{};
 if(!Steer(right,handle.right,support,left.position,scale,root))return false;
 output={right.position,Normalize(Mul(Mul(root.rotation,handle.right.rotation),Inv(wristOffset)))};return true;
}
// Equip/tracking/menu changes require a released grip before another grab.
// Holding squeeze away from the handle must not snap onto it later.
struct Grab {
 bool armed{},held{};Vec3 point{};
 bool Update(float squeeze,bool valid,bool close,Vec3 candidate){
  bool before=held;
  if(!valid||!std::isfinite(squeeze)){held=false;armed=false;}
  else if(squeeze<.25f){held=false;armed=true;}
  else if(squeeze>.60f&&!held&&armed){armed=false;if(close&&Finite(candidate)){held=true;point=candidate;}}
  return before!=held;
 }
 void Cancel(){armed=held=false;}
};
// Pick ownership once per physical squeeze. Pressing away from the handle
// keeps native quick select even if the hand moves onto the shaft afterward.
// A grab-owned press stays consumed until genuine release, including a menu
// or tracking interruption, so it cannot turn into a delayed native LB press.
struct SqueezeRoute {
 enum class Owner {None,Native,Grab};Owner owner{Owner::Native};
 void Update(float squeeze,bool tracked,bool canGrab,bool close){
  if(!tracked||!std::isfinite(squeeze)){if(owner==Owner::None)owner=Owner::Native;return;}
  if(squeeze<.25f){owner=Owner::None;return;}
  if(owner==Owner::None&&squeeze>.55f)owner=canGrab&&close?Owner::Grab:Owner::Native;
 }
 bool Consumed()const{return owner==Owner::Grab;}
};
// Skinning and rigid-entity rendering consume transforms at different stages.
// Keep the root selected for this frame across native LateUpdate restoration;
// every eye uses that same snapshot. A skipped/new frame cannot reuse it.
struct RenderPose {
 Pose root{};int frame{-1};bool valid{};
 bool Save(int current,Pose pose){valid=current>=0&&Finite(pose.position)&&Valid(pose.rotation);if(valid){frame=current;root=pose;}return valid;}
 bool Select(int current,Pose& output)const{if(!valid||current!=frame)return false;output=root;return true;}
 void Clear(){valid=false;frame=-1;}
};
}
