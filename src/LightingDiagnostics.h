#pragma once
namespace lighting {
bool Tick();
const char* TestTitle();
void Apply(void* additionalCameraData);
void Report(void* hdCamera,int eye);
}
