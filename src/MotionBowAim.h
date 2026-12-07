#pragma once
#include "MotionCalibration.h"
namespace motionbow {
struct Ray {Vec3 origin{},direction{},up{};};
enum class Phase {Other,Aiming,Release};
struct ReleaseGrip {
    motioncal::Pose held{};bool valid{};
    bool Select(Phase phase,motioncal::Pose animated,motioncal::Pose& selected){
        using namespace motionmath;
        if(phase==Phase::Other)valid=false;
        if(!Finite(animated.position)||Length(animated.position)>1.f||!Valid(animated.rotation))return false;
        if(phase==Phase::Aiming){held=animated;held.rotation=Normalize(held.rotation);valid=true;}
        selected=phase==Phase::Release&&valid?held:animated;
        return phase==Phase::Release&&valid;
    }
};
// The bow's authored fire point is expressed relative to the animated wrist.
// Rebase it onto the wrist pose used by IK instead of using controller +Z.
inline bool Rebase(motioncal::Pose wrist,motioncal::Pose muzzle,motioncal::Pose trackedWrist,Ray& result){
    using namespace motionmath;
    if(!Finite(wrist.position)||!Finite(muzzle.position)||!Finite(trackedWrist.position)||
       !Valid(wrist.rotation)||!Valid(muzzle.rotation)||!Valid(trackedWrist.rotation))return false;
    auto localPosition=Rotate(Inv(wrist.rotation),muzzle.position-wrist.position);
    if(!Finite(localPosition)||Length(localPosition)>2.f)return false;
    auto localRotation=Normalize(Mul(Inv(wrist.rotation),muzzle.rotation));
    auto rotation=Normalize(Mul(trackedWrist.rotation,localRotation));
    Ray next{trackedWrist.position+Rotate(trackedWrist.rotation,localPosition),Rotate(rotation,{0,0,1}),Rotate(rotation,{0,1,0})};
    if(!Finite(next.origin)||!Finite(next.direction)||!Finite(next.up))return false;
    result=next;return true;
}
}
