#pragma once
bool InstallCameraHooks();
void RequestStereoRecenter();
bool StereoMenuSetting(const char* section,const char* key,float& value,bool write);
