#pragma once
namespace modalscreen {
enum class Kind {None,QuickSelect,Lockpicking};
inline const char* Name(Kind kind){return kind==Kind::QuickSelect?"Quick select":kind==Kind::Lockpicking?"Lockpicking":"Gameplay";}
}
