#pragma once
#include "MotionCalibration.h"
#include "MotionInput.h"
namespace motiongrip {
bool Install();
void InputContext(bool gameplay,const motioninput::State& input);
void Prepare(void* hero,void* body,void* const wrists[2],bool nativePose);
bool Solve(void* const wrists[2],const motioninput::State& input,motioncal::Pose output[2],bool& support);
bool Apply(void* rightWrist);
bool PinForRender();
void Restore();
void Reset();
void ResetRig();
void DropSupport();
bool ReservesLeftSqueeze();
bool SupportsWeapon(void* weapon);
bool SupportHeld();
bool TrackingPose(const motioncal::Pose hands[2],Quat wristOffset,motioncal::Pose& output);
void Report();
}
