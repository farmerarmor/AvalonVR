#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace settingsmenu {
struct Repeat {
 int held{};uint64_t next{};
 int Update(int direction,uint64_t now){if(!direction){held=0;next=0;return 0;}if(direction!=held){held=direction;next=now+400;return direction;}if(now>=next){next=now+180;return direction;}return 0;}
};
struct InputGate {
 bool open{},release{};
 void Toggle(){open=!open;release=true;}
 void Close(){open=false;release=true;}
 void Observe(bool neutral){if(neutral)release=false;}
 bool Blocked()const{return open||release;}
};
inline float Adjust(float value,float step,float low,float high,int direction){if(!std::isfinite(value))value=low;return std::clamp(std::round((value+step*direction)/step)*step,low,high);}
inline int Axis(float value){return std::isfinite(value)&&std::abs(value)>=.6f?(value>0?1:-1):0;}
inline int Scroll(int selected,int first,int count,int visible=11){return std::clamp(selected<first?selected:selected>=first+visible?selected-visible+1:first,0,std::max(0,count-visible));}
}
