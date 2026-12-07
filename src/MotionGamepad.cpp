#include "MotionGamepad.h"
#include "Log.h"
#include <MinHook.h>
#include <atomic>
#include <cstring>
#include <mutex>

namespace motionpad {
namespace {
using StateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
using CapsFn = DWORD(WINAPI*)(DWORD, DWORD, XINPUT_CAPABILITIES*);
using RumbleFn = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);

struct Backend {
    StateFn state{}, extendedState{};
    CapsFn capabilities{};
    RumbleFn rumble{};
    std::atomic<int> slot{-1};
    std::atomic<uint64_t> stateCalls{}, capabilityCalls{}, stateReads{}, capabilityReads{};
};
Backend backends[3];
std::mutex mutex;
XINPUT_STATE latest{};
bool connected{};
uint64_t publishedAt{};

void SetGamepad(const XINPUT_GAMEPAD& gamepad) {
    if (std::memcmp(&latest.Gamepad, &gamepad, sizeof(gamepad)) != 0) {
        latest.Gamepad = gamepad;
        ++latest.dwPacketNumber;
    }
}

bool IsConnected() {
    std::lock_guard lock(mutex);
    return connected;
}

int Slot(Backend& backend) {
    if (!IsConnected() || !backend.state || !backend.capabilities) return -1;
    int slot = backend.slot.load();
    if (slot >= 0) return slot;
    for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
        XINPUT_STATE state{};
        if (backend.state(i, &state) == ERROR_DEVICE_NOT_CONNECTED) {
            int unknown = -1;
            backend.slot.compare_exchange_strong(unknown, static_cast<int>(i));
            return backend.slot.load();
        }
    }
    return -1;
}

template<unsigned Index, bool Extended = false>
DWORD WINAPI GetState(DWORD user, XINPUT_STATE* state) {
    auto& backend = backends[Index];
    ++backend.stateCalls;
    auto original = Extended ? backend.extendedState : backend.state;
    const DWORD result = original(user, state);
    if (result != ERROR_DEVICE_NOT_CONNECTED || !state || user >= XUSER_MAX_COUNT ||
        static_cast<int>(user) != Slot(backend)) return result;
    std::lock_guard lock(mutex);
    if (!connected) return result;
    if (GetTickCount64() - publishedAt > 100) SetGamepad({});
    *state = latest;
    ++backend.stateReads;
    return ERROR_SUCCESS;
}

template<unsigned Index>
DWORD WINAPI GetCapabilities(DWORD user, DWORD flags, XINPUT_CAPABILITIES* caps) {
    auto& backend = backends[Index];
    ++backend.capabilityCalls;
    const DWORD result = backend.capabilities(user, flags, caps);
    if (result != ERROR_DEVICE_NOT_CONNECTED || !caps || user >= XUSER_MAX_COUNT ||
        static_cast<int>(user) != Slot(backend)) return result;
    *caps = {};
    caps->Type = XINPUT_DEVTYPE_GAMEPAD;
    caps->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
    caps->Gamepad = {0xF3FF, 0xFF, 0xFF, 32767, 32767, 32767, 32767};
    ++backend.capabilityReads;
    return ERROR_SUCCESS;
}

template<unsigned Index>
DWORD WINAPI SetState(DWORD user, XINPUT_VIBRATION* vibration) {
    auto& backend = backends[Index];
    const DWORD result = backend.rumble(user, vibration);
    if (result == ERROR_DEVICE_NOT_CONNECTED && vibration && user < XUSER_MAX_COUNT &&
        static_cast<int>(user) == Slot(backend)) return ERROR_SUCCESS;
    return result;
}

template<class Fn>
bool Hook(FARPROC target, Fn replacement, Fn& original) {
    return target &&
        MH_CreateHook(reinterpret_cast<void*>(target), reinterpret_cast<void*>(replacement),
                      reinterpret_cast<void**>(&original)) == MH_OK &&
        MH_EnableHook(reinterpret_cast<void*>(target)) == MH_OK;
}

template<unsigned Index>
bool InstallBackend(const wchar_t* name) {
    HMODULE library = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!library) return false;
    auto& backend = backends[Index];
    const auto state = GetProcAddress(library, "XInputGetState");
    const auto extended = GetProcAddress(library, MAKEINTRESOURCEA(100));
    const bool capsReady = Hook(GetProcAddress(library, "XInputGetCapabilities"),
                                &GetCapabilities<Index>, backend.capabilities);
    const bool stateReady = capsReady && Hook(state, &GetState<Index>, backend.state);
    if (stateReady && extended != state) Hook(extended, &GetState<Index, true>, backend.extendedState);
    if (stateReady) Hook(GetProcAddress(library, "XInputSetState"), &SetState<Index>, backend.rumble);
    Log("Motion Xbox backend %ls ready=%d", name, stateReady);
    return stateReady;
}
}

bool Install() {
    const bool xinput13 = InstallBackend<0>(L"xinput1_3.dll");
    const bool xinput14 = InstallBackend<1>(L"xinput1_4.dll");
    const bool xinput910 = InstallBackend<2>(L"xinput9_1_0.dll");
    return xinput13 || xinput14 || xinput910;
}

void Publish(bool enabled, bool controllersTracked, const XINPUT_GAMEPAD& gamepad) {
    std::lock_guard lock(mutex);
    connected = enabled;
    publishedAt = GetTickCount64();
    SetGamepad(connected && controllersTracked ? gamepad : XINPUT_GAMEPAD{});
}

void Report() {
    Log("Motion Xbox gamepad connected=%d XInput1_3 slot=%d states=%llu caps=%llu XInput1_4 slot=%d states=%llu caps=%llu",
        IsConnected(), backends[0].slot.load(), backends[0].stateReads.exchange(0), backends[0].capabilityReads.exchange(0),
        backends[1].slot.load(), backends[1].stateReads.exchange(0), backends[1].capabilityReads.exchange(0));
    Log("Motion Xbox polling XInput1_3=%llu/%llu XInput1_4=%llu/%llu XInput9_1_0=%llu/%llu slot9=%d returned9=%llu/%llu (state/caps)",
        backends[0].stateCalls.exchange(0), backends[0].capabilityCalls.exchange(0),
        backends[1].stateCalls.exchange(0), backends[1].capabilityCalls.exchange(0),
        backends[2].stateCalls.exchange(0), backends[2].capabilityCalls.exchange(0), backends[2].slot.load(),
        backends[2].stateReads.exchange(0), backends[2].capabilityReads.exchange(0));
}
}
