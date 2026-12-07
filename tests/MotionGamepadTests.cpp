#include "MotionGamepad.h"
#include "MotionInputPolicy.h"
#include <MinHook.h>
#include <cassert>

int main() {
    auto library = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(library);
    auto state = reinterpret_cast<decltype(&XInputGetState)>(GetProcAddress(library, "XInputGetState"));
    auto capabilities = reinterpret_cast<decltype(&XInputGetCapabilities)>(GetProcAddress(library, "XInputGetCapabilities"));
    assert(state && capabilities);
    DWORD freeSlot = XUSER_MAX_COUNT;
    for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
        XINPUT_STATE native{};
        if (state(i, &native) == ERROR_DEVICE_NOT_CONNECTED) {
            freeSlot = i;
            break;
        }
    }
    if (freeSlot == XUSER_MAX_COUNT) return 0;
    assert(MH_Initialize() == MH_OK);
    assert(motionpad::Install());

    motionpad::Publish(true, false, {});
    XINPUT_CAPABILITIES caps{};
    assert(capabilities(freeSlot, XINPUT_FLAG_GAMEPAD, &caps) == ERROR_SUCCESS);
    assert(caps.Type == XINPUT_DEVTYPE_GAMEPAD && caps.SubType == XINPUT_DEVSUBTYPE_GAMEPAD);
    XINPUT_STATE out{};
    assert(state(freeSlot, &out) == ERROR_SUCCESS && out.Gamepad.wButtons == 0);
    auto initialPacket = out.dwPacketNumber;

    XINPUT_GAMEPAD pad{};
    pad.wButtons = XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_A;
    pad.sThumbRX = -12000;
    pad.bRightTrigger = 185;
    motionpad::Publish(true, true, pad);
    assert(state(freeSlot, &out) == ERROR_SUCCESS);
    assert(out.Gamepad.wButtons == pad.wButtons && out.Gamepad.sThumbRX == -12000 && out.Gamepad.bRightTrigger == 185);
    assert(out.dwPacketNumber != initialPacket);
    auto activePacket = out.dwPacketNumber;
    assert(state(freeSlot, &out) == ERROR_SUCCESS && out.dwPacketNumber == activePacket);

    motionpad::Publish(true, false, pad);
    assert(state(freeSlot, &out) == ERROR_SUCCESS && out.dwPacketNumber != activePacket);
    assert(!out.Gamepad.wButtons && !out.Gamepad.sThumbRX && !out.Gamepad.bRightTrigger);
    motionpad::Publish(true, true, pad);
    Sleep(140);
    assert(state(freeSlot, &out) == ERROR_SUCCESS && !out.Gamepad.wButtons);
    // Master OFF must remove the virtual device even if GameInput stays ON
    // and a controller is still tracked/held. Native keyboard takes over.
    motionpad::Publish(motionpolicy::InputEnabled(false,true),true,pad);
    assert(state(freeSlot, &out) == ERROR_DEVICE_NOT_CONNECTED);
    assert(capabilities(freeSlot,XINPUT_FLAG_GAMEPAD,&caps)==ERROR_DEVICE_NOT_CONNECTED);
    motionpad::Publish(motionpolicy::InputEnabled(true,true),false,pad);
    assert(state(freeSlot,&out)==ERROR_SUCCESS&&!out.Gamepad.wButtons&&!out.Gamepad.bRightTrigger&&!out.Gamepad.sThumbRX);
    motionpad::Publish(motionpolicy::InputEnabled(true,false),true,pad);
    assert(state(freeSlot,&out)==ERROR_DEVICE_NOT_CONNECTED);
    assert(MH_Uninitialize() == MH_OK);
}
