#pragma once
#include "OpenXRBridge.h"
namespace motioninput {
struct Hand {XrPosef grip{{0,0,0,1},{0,0,0}},aim{{0,0,0,1},{0,0,0}};bool tracked{};float trigger{},squeeze{};XrVector2f stick{};bool primary{},secondary{},menu{},stickClick{};};
struct State {Hand hands[2];XrPosef head{{0,0,0,1},{0,0,0}};uint64_t serial{},sampleTick{};XrTime time{};bool focused{},headTracked{};};
bool Initialize(XrInstance,XrSession,XrSpace,XrSpace head);
void Sample(XrTime,bool focused);
State Read();
}
