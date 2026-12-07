#pragma once
#include "VRMath.h"
#include <cstdint>
namespace motioninput {struct State;}
namespace motioncontrols {
bool Install();
bool Installed();
bool Enabled();
void Reference(void* hero,Vec3 camera,Quat heading,Vec3 recenter,Quat nativeCamera,bool gameplay);
void Calibrate();
void RequestHandCalibration(unsigned mask);
void TickCalibration();
void CancelCalibration(const char* reason);
bool CalibrationFrozen();
bool CalibrationBlocksInput();
bool CalibrationClickHeld(unsigned hand);
bool CalibrationTap(unsigned hand);
bool Aim(Vec3& origin,Vec3& direction);
bool AimHand(unsigned hand,Vec3& origin,Vec3& direction,Vec3& up);
bool GripPose(unsigned hand,const motioninput::State& input,Vec3& position,Quat& rotation);
bool BowAim(Vec3& origin,Vec3& direction,Vec3& up);
bool InputReady(bool allowMenus=false);
bool OnGameThread();
void Report();
}
