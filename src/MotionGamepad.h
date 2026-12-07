#pragma once
#include <windows.h>
#include <Xinput.h>

namespace motionpad {
bool Install();
void Publish(bool enabled, bool controllersTracked, const XINPUT_GAMEPAD& gamepad);
void Report();
}
