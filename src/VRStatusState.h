#pragma once
#include <cstdint>
#include <string>
namespace vrstatus {
enum class GuardStatus {None,Block,Parry};
// Transient settings/calibration notices keep their own lifetime. Physical
// guard status is driven directly by the gesture, with no expiry tail.
struct StatusState {
 std::string timed;uint64_t expires{};GuardStatus guard{GuardStatus::None};bool showMessages{true};unsigned guardHand=1;
 bool Timed(uint64_t now)const{return !timed.empty()&&now<expires;}
 bool SetTimed(const char* message,uint64_t now,bool restart=true){
  if(!message||(!restart&&!Timed(now)))return false;
  timed=message;if(restart)expires=now+6000;return true;
 }
 const char* Selected(uint64_t now)const{
  if(!showMessages)return nullptr;
  if(guard==GuardStatus::Block)return guardHand?"Physical BLOCK | Right controller near headset":"Physical BLOCK | Left controller near headset";
  if(guard==GuardStatus::Parry)return guardHand?"Physical PARRY | Right hand left block area":"Physical PARRY | Left hand left block area";
  return Timed(now)?timed.c_str():nullptr;
 }
};
}
