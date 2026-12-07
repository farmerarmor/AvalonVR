#pragma once
#include "MotionInput.h"
namespace motioncombat {
struct Input {float rightTrigger{};bool block{},attack{};};
bool Install();
Input Update(bool gameplay,const motioninput::State& input);
bool Bashing();
void GripChanged();
void Report();
}
