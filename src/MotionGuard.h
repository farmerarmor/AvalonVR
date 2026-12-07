#pragma once
namespace motionguard {
struct BashTarget {int hand{-1};bool shield{};};
bool Install();bool Update(bool gameplay);bool SuppressMelee(unsigned hand);BashTarget NativeBashTarget(void* hero);bool NativeBashReady(void* hero);void Reset();void Report();
}
