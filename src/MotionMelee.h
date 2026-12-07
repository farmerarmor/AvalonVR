#pragma once
#include "MotionCalibration.h"
#include "MotionInput.h"
namespace motionmelee {
bool Install();
void Reset();
void GripChanged();
void RequestPowerCalibration();
bool PowerCalibrating();
float PowerThreshold(unsigned hand);
bool TickPowerCalibration(const motioninput::State& state,bool gameplay);
void CancelPowerCalibration(const char* reason);
void Tick(void* hero,void* const wrists[2],const motioncal::Pose local[2],const motioninput::State& state);
void Report();
}
