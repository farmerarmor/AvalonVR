#pragma once
#include <cstdint>
#include <cmath>
namespace motionbuttons {
struct Button {bool held{},down{},up{},longHeld{},longDown{},longUp{};uint64_t since{};
 void Update(bool next,uint64_t now){bool oldLong=longHeld;down=next&&!held;up=!next&&held;if(down)since=now;longUp=up&&oldLong;held=next;longHeld=held&&now>=since&&now-since>=500;longDown=longHeld&&!oldLong;}
};
inline float Axis(float value,float dead=.18f){if(!std::isfinite(value)||std::abs(value)<=dead)return 0;auto n=(std::abs(value)-dead)/(1-dead);return std::copysign(n>1?1:n,value);}

struct VerticalOutput {bool jump{},crouch{};};
class VerticalActions {
    bool armed{};int direction{};
public:
    VerticalOutput Update(bool valid,bool clicked,float x,float y){
        if(!valid||clicked||!std::isfinite(x)||!std::isfinite(y)){armed=false;direction=0;return {};}
        if(std::abs(y)<=.30f){armed=true;direction=0;return {};}
        if(direction&&((direction>0&&y<0)||(direction<0&&y>0))){direction=0;armed=false;}
        if(armed&&!direction&&std::abs(y)>=.65f&&std::abs(y)>std::abs(x)){direction=y>0?1:-1;armed=false;}
        return {direction>0,direction<0};
    }
};

enum class MenuAction { None, Inventory, Pause };

class MenuPress {
    bool waitingForRelease{true}, held{}, sentPause{};
    uint64_t pressedAt{};
public:
    MenuAction Update(bool valid, bool pressed, uint64_t now) {
        if (!valid) {
            waitingForRelease = true;
            held = sentPause = false;
            return MenuAction::None;
        }
        if (waitingForRelease) {
            waitingForRelease = pressed;
            return MenuAction::None;
        }
        if (pressed && !held) {
            pressedAt = now;
            sentPause = false;
        }
        const bool wasHeld = held;
        held = pressed;
        if ((held || wasHeld) && !sentPause && now - pressedAt > 1000) {
            sentPause = true;
            return MenuAction::Pause;
        }
        return wasHeld && !held && !sentPause ? MenuAction::Inventory : MenuAction::None;
    }
};

enum class Dpad { Center, Left, Right, Up, Down };
inline constexpr float DpadEngage = .55f;
inline constexpr float DpadRelease = .40f;
struct ChordOutput {
    Dpad dpad{};
    bool suppressLeftStick{}, suppressX{}, recenter{}, rightClick{}, modifierUsed{};
};

class RightStickChord {
    Dpad dpad{};
    bool rightHeld{}, xHeld{}, used{}, consumeX{}, waitForCenter{};
    bool waitForRightRelease{true}, waitForXRelease{true};
public:
    ChordOutput Update(bool rightValid, bool rightClick, bool leftValid, bool x, float stickX, float stickY) {
        if (!rightValid) {
            waitForRightRelease = true;
            waitForCenter |= rightHeld;
            rightHeld = used = false;
        } else if (!rightClick) {
            waitForRightRelease = false;
        }
        if (!leftValid) {
            waitForXRelease = true;
            dpad = Dpad::Center;
        } else if (!x) {
            waitForXRelease = false;
        }
        const bool modifier = rightValid && rightClick && !waitForRightRelease;
        const bool xPressed = leftValid && x && !waitForXRelease;
        const float absX = std::abs(stickX), absY = std::abs(stickY);
        ChordOutput out;
        if (modifier) {
            if (leftValid) {
                const float threshold = dpad == Dpad::Center ? DpadEngage : DpadRelease;
                if (absX >= threshold || absY >= threshold) {
                    dpad = absX >= absY ? (stickX < 0 ? Dpad::Left : Dpad::Right)
                                      : (stickY < 0 ? Dpad::Down : Dpad::Up);
                } else {
                    dpad = Dpad::Center;
                }
                consumeX |= xPressed;
                out.recenter = xPressed && !xHeld;
                used |= dpad != Dpad::Center || consumeX;
            }
        } else {
            out.rightClick = rightHeld && rightValid && !used;
            waitForCenter |= rightHeld;
            dpad = Dpad::Center;
            used = false;
        }
        if (leftValid && absX < .18f && absY < .18f) waitForCenter = false;
        if (leftValid && !x) consumeX = false;
        out.dpad = dpad;
        out.suppressLeftStick = modifier || waitForCenter;
        out.suppressX = consumeX || waitForXRelease;
        out.modifierUsed = modifier && used;
        rightHeld = modifier;
        xHeld = xPressed;
        return out;
    }
};
}
