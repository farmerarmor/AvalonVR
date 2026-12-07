#include "MotionButtons.h"
#include <cassert>

using namespace motionbuttons;

static void ButtonPhases() {
    Button b;
    b.Update(false, 0); assert(!b.down && !b.up);
    b.Update(true, 100); assert(b.held && b.down && !b.longHeld);
    b.Update(true, 599); assert(!b.down && !b.longHeld);
    b.Update(true, 600); assert(b.longHeld && b.longDown);
    b.Update(true, 601); assert(b.longHeld && !b.longDown);
    b.Update(false, 602); assert(b.up && b.longUp && !b.held);
    b.Update(false, 603); assert(!b.up && !b.longUp);
    b.Update(true, 604); assert(b.down && !b.longHeld);
    b.Update(false, 605); assert(b.up && !b.longUp);
    assert(Axis(.1f) == 0 && Axis(1) == 1 && Axis(-1) == -1 && Axis(NAN) == 0);
}

static void MenuTapAndHold() {
    MenuPress menu;
    assert(menu.Update(true, false, 0) == MenuAction::None);
    assert(menu.Update(true, true, 100) == MenuAction::None);
    assert(menu.Update(true, false, 1100) == MenuAction::Inventory);
    assert(menu.Update(true, true, 1200) == MenuAction::None);
    assert(menu.Update(true, true, 2200) == MenuAction::None);
    assert(menu.Update(true, true, 2201) == MenuAction::Pause);
    assert(menu.Update(true, true, 2900) == MenuAction::None);
    assert(menu.Update(true, false, 3100) == MenuAction::None);

    assert(menu.Update(true, true, 3200) == MenuAction::None);
    assert(menu.Update(true, false, 4201) == MenuAction::Pause);
    assert(menu.Update(true, true, 4300) == MenuAction::None);
    assert(menu.Update(false, false, 4400) == MenuAction::None);
    assert(menu.Update(true, true, 6000) == MenuAction::None);
    assert(menu.Update(true, false, 6100) == MenuAction::None);
    assert(menu.Update(true, true, 6200) == MenuAction::None);
    assert(menu.Update(true, false, 6250) == MenuAction::Inventory);
}

static void DpadAndRightClick() {
    RightStickChord chord;
    auto update = [&](bool right, float x, float y) { return chord.Update(true, right, true, false, x, y); };
    assert(!update(false, 0, 0).suppressLeftStick);
    assert(update(true, 0, 0).suppressLeftStick);
    assert(update(false, 0, 0).rightClick);
    auto direction = update(true, .58f, .8f);
    assert(direction.dpad == Dpad::Up && direction.modifierUsed && direction.suppressLeftStick);
    assert(update(true, 0, .43f).dpad == Dpad::Up);
    assert(update(true, 0, .38f).dpad == Dpad::Center);
    assert(update(true, -.9f, 0).dpad == Dpad::Left);
    assert(update(true, .9f, 0).dpad == Dpad::Right);
    assert(update(true, 0, -.9f).dpad == Dpad::Down);
    auto released = update(false, 0, -.9f);
    assert(released.dpad == Dpad::Center && released.suppressLeftStick && !released.rightClick);
    assert(!update(false, 0, 0).suppressLeftStick);

    update(true, -.8f, 0);
    auto lost = chord.Update(false, false, true, false, -.8f, 0);
    assert(lost.dpad == Dpad::Center && lost.suppressLeftStick && !lost.rightClick);
    assert(update(true, -.8f, 0).dpad == Dpad::Center);
    assert(!update(false, 0, 0).rightClick);
}

static void RecenterChord() {
    RightStickChord chord;
    auto update = [&](bool right, bool x) { return chord.Update(true, right, true, x, 0, 0); };
    update(false, false);
    update(true, false);
    auto press = update(true, true);
    assert(press.recenter && press.suppressX && press.modifierUsed);
    assert(!update(true, true).recenter);
    auto rightReleasedFirst = update(false, true);
    assert(rightReleasedFirst.suppressX && !rightReleasedFirst.rightClick);
    assert(!update(false, false).suppressX);
    assert(!update(false, true).suppressX);
    assert(!update(true, true).recenter);
    assert(!update(true, false).suppressX);
    assert(!update(false, false).rightClick);

    update(true, false);
    assert(update(true, true).recenter);
    auto xReleasedFirst = update(true, false);
    assert(!xReleasedFirst.suppressX && xReleasedFirst.modifierUsed);
    assert(!update(false, false).rightClick);
}

static void RightStickVerticalActions() {
    VerticalActions stick;
    assert(!stick.Update(true,false,0,.9f).jump); // Entering gameplay while held cannot jump.
    stick.Update(true,false,0,0);
    assert(!stick.Update(true,false,0,.64f).jump);
    assert(stick.Update(true,false,.2f,.7f).jump);
    assert(stick.Update(true,false,0,.4f).jump); // Hysteresis prevents jitter.
    assert(!stick.Update(true,false,0,.29f).jump);
    assert(stick.Update(true,false,0,-.8f).crouch);
    assert(!stick.Update(true,false,0,.8f).jump); // Opposite deflection needs center first.
    stick.Update(true,false,0,0);assert(!stick.Update(true,false,.9f,.7f).jump); // A turn is not an up gesture.
    assert(stick.Update(true,false,0,.8f).jump);
    assert(!stick.Update(false,false,0,.8f).jump);
    assert(!stick.Update(true,false,0,.8f).jump); // Closing a menu / tracking return requires neutral.
    stick.Update(true,false,0,0);assert(!stick.Update(true,true,0,-.9f).crouch);
    assert(!stick.Update(true,false,0,-.9f).crouch); // Stick-click modifier/calibration cannot leak a crouch.
    stick.Update(true,false,0,0);assert(stick.Update(true,false,0,-.9f).crouch);
    assert(!stick.Update(true,false,NAN,0).crouch);
}
int main() {
    ButtonPhases();
    MenuTapAndHold();
    DpadAndRightClick();
    RecenterChord();
    RightStickVerticalActions();
}
