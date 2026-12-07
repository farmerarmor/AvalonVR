#pragma once
#include "MotionMath.h"
#include <array>
#include <cstring>
#include <cstdint>
namespace motionshot {
using Data=std::array<uint8_t,136>;
inline bool RedirectVelocity(Vec3 native,Vec3 aim,Vec3& result){float speed=motionmath::Length(native);if(!motionmath::Finite(native)||!motionmath::Finite(aim)||speed<=.001f||speed>=10000||motionmath::Length(aim)<.5f)return false;result=motionmath::Scale(motionmath::Unit(aim),speed);return true;}
inline bool Redirect(const Data& source,uintptr_t hero,Vec3 origin,Vec3 direction,Vec3 up,Data& output){uintptr_t owner{};memcpy(&owner,source.data(),sizeof(owner));if(!hero||owner!=hero||!motionmath::Finite(origin)||!motionmath::Finite(direction)||!motionmath::Finite(up)||motionmath::Length(direction)<.5f||motionmath::Length(up)<.5f)return false;output=source;memcpy(output.data()+64,&origin,sizeof(origin));memcpy(output.data()+76,&up,sizeof(up));return true;}
}
