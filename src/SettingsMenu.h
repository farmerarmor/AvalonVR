#pragma once
#include <cstdint>
#include <vector>
namespace settingsmenu {
constexpr unsigned Width=1440,Height=1040;
void Tick();
bool Active();
bool BlocksInput();
uint64_t Generation();
// Render thread obtains an immutable CPU image only when its revision changes.
bool Image(std::vector<uint32_t>& pixels,uint64_t& revision);
}
