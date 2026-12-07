#pragma once
#include "VRMath.h"
#include <algorithm>
namespace motionmath {
inline bool Finite(Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline float Dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec3 Scale(Vec3 v,float s){return {v.x*s,v.y*s,v.z*s};}
inline float Length(Vec3 v){return std::sqrt(Dot(v,v));}
inline Vec3 Cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec3 Unit(Vec3 v,Vec3 fallback={0,0,1}){auto n=Length(v);return std::isfinite(n)&&n>1e-6f?Scale(v,1/n):fallback;}
inline bool Valid(Quat q){float n=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;return std::isfinite(n)&&n>.5f&&n<1.5f;}
inline Quat Normalize(Quat q){float n=std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);return std::isfinite(n)&&n>1e-6f?Quat{q.x/n,q.y/n,q.z/n,q.w/n}:Quat{};}
inline Quat FromTo(Vec3 from,Vec3 to){from=Unit(from);to=Unit(to);float dot=std::clamp(Dot(from,to),-1.f,1.f);if(dot>.999999f)return {};if(dot<-.999999f){auto axis=Unit(Cross(from,std::abs(from.x)<.8f?Vec3{1,0,0}:Vec3{0,1,0}));return {axis.x,axis.y,axis.z,0};}auto axis=Cross(from,to);return Normalize({axis.x,axis.y,axis.z,1+dot});}
struct Arm {Vec3 elbow{},hand{};bool valid{},clamped{};};
inline Arm Solve(Vec3 shoulder,Vec3 elbow,Vec3 wrist,Vec3 target,Vec3 pole){
 Arm result{};if(!Finite(shoulder)||!Finite(elbow)||!Finite(wrist)||!Finite(target)||!Finite(pole))return result;
 float a=Length(elbow-shoulder),b=Length(wrist-elbow),raw=Length(target-shoulder);
 if(a<.03f||b<.03f||a>1.2f||b>1.2f||!std::isfinite(raw))return result;
 auto direction=Unit(target-shoulder,Unit(wrist-shoulder));float d=std::clamp(raw,std::abs(a-b)+.001f,a+b-.001f);
 auto bend=pole-shoulder;bend=bend-Scale(direction,Dot(bend,direction));
 if(Length(bend)<1e-5f){bend=elbow-shoulder;bend=bend-Scale(direction,Dot(bend,direction));}
 if(Length(bend)<1e-5f)bend=Cross(direction,std::abs(direction.y)<.9f?Vec3{0,1,0}:Vec3{1,0,0});
 bend=Unit(bend);float x=(a*a-b*b+d*d)/(2*d),height=std::sqrt(std::max(0.f,a*a-x*x));
 result.elbow=shoulder+Scale(direction,x)+Scale(bend,height);result.hand=shoulder+Scale(direction,d);result.valid=Finite(result.elbow)&&Finite(result.hand);result.clamped=std::abs(raw-d)>.0001f;return result;
}
inline Vec3 XRPosition(Vec3 p){return {p.x,p.y,-p.z};}
inline Quat XRRotation(Quat q){return {-q.x,-q.y,q.z,q.w};}
inline Vec3 WorldPosition(Vec3 local,Vec3 camera,Quat heading,Vec3 recenter){return camera+Rotate(heading,XRPosition(local)-recenter);}
inline Quat WorldRotation(Quat local,Quat heading){return Normalize(Mul(heading,XRRotation(local)));}
inline Vec3 Shoulder(Vec3 head,Quat bodyYaw,unsigned hand,float halfWidth=.18f,float drop=.20f,float back=.08f){return head+Rotate(Yaw(bodyYaw),{hand?halfWidth:-halfWidth,-drop,-back});}
}
