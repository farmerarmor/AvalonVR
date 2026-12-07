#pragma once
#include "MotionMath.h"
namespace leftreticle {
struct Size {float width{},height{};};
struct Placement {Vec3 center{};Size size{};};
inline Size WorldSize(Vec3 target,Vec3 eyeCenter){if(!motionmath::Finite(target)||!motionmath::Finite(eyeCenter))return {};float distance=motionmath::Length(target-eyeCenter);if(distance<.15f||distance>1000)return {};
 // Match the native18x12 bow artwork on its1920px-reference UI canvas,
 // independent of the peripheral, focus or DLSS render dimensions.
 return {distance*1.2f*18/1920,distance*1.2f*12/1920};}
inline Placement Place(Vec3 target,Vec3 eyeCenter,Quat orientation){auto size=WorldSize(target,eyeCenter);if(!size.width||!motionmath::Valid(orientation))return {};
 // The native bow image sits4.7px below its aim anchor so the chevron's
 // tip indicates the ray, rather than centering the whole image on it.
 float pixel=size.width/18;return {target+Rotate(orientation,{-.12f*pixel,-4.7f*pixel,0}),size};}
}
