#pragma once
namespace motionpolicy {
inline bool InputEnabled(bool master,bool buttons){return master&&buttons;}
inline bool RestartRequired(bool enabling,bool hooksInstalled){return enabling&&!hooksInstalled;}
}
