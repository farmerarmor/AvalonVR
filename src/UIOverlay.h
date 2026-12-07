#pragma once
#include <cstdint>
#include "NativeAimUI.h"
#include "ModalScreen.h"
namespace ui {
bool MenuActive();
modalscreen::Kind VirtualScreen();
void InstallModalScreens();
void InstallHealthVignetteHook();
void Render(void* renderContext,void* desktopCamera,uint64_t frameId,const NativeAimUIState& aim,Vec3 target,Quat orientation);
void ResetAfterLoad();
}
