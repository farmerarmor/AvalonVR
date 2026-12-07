#pragma once
#include "MotionShotData.h"
namespace motionthrow {
inline constexpr size_t StateSize=176,OwnerOffset=16,PositionOffset=24,VelocityOffset=36,OffsetFlag=48,RotationOffset=120;
struct NullableRotation {uint8_t has{};uint8_t pad[3]{};Quat value{};};static_assert(sizeof(NullableRotation)==20);
// Only touch POD launch fields. The async builder, owner, awaiter and offset
// payload (which contains a managed reference) remain byte-for-byte intact.
inline bool Redirect(void* state,uintptr_t owner,uintptr_t hero,Vec3 origin,Vec3 direction){
 if(!state||!hero||owner!=hero||!motionmath::Finite(origin))return false;
 auto bytes=static_cast<uint8_t*>(state);int phase{};memcpy(&phase,bytes,sizeof(phase));if(phase!=-1)return false;
 Vec3 velocity{},changed{};memcpy(&velocity,bytes+VelocityOffset,sizeof(velocity));
 if(!motionshot::RedirectVelocity(velocity,direction,changed))return false;
 NullableRotation rotation{};memcpy(&rotation,bytes+RotationOffset,sizeof(rotation));
 if(rotation.has>1||(rotation.has&&!motionmath::Valid(rotation.value)))return false;
 if(rotation.has)rotation.value=motionmath::Normalize(Mul(motionmath::FromTo(velocity,changed),rotation.value));
 memcpy(bytes+PositionOffset,&origin,sizeof(origin));memcpy(bytes+VelocityOffset,&changed,sizeof(changed));
 bytes[OffsetFlag]=0;
 if(rotation.has)memcpy(bytes+RotationOffset+4,&rotation.value,sizeof(rotation.value));
 return true;
}
}
