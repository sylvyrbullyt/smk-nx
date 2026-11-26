#include "input.h"

void inputInit() {
    // Single Joy-Cons are held sideways for 2-player games.
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);
    padConfigureInput(2, HidNpadStyleSet_NpadStandard);
}

void PlayerInput::init(HidNpadIdType id, bool withHandheld) {
    if (withHandheld) padInitialize(&pad, id, HidNpadIdType_Handheld);
    else padInitialize(&pad, id);
}

bool PlayerInput::connected() const { return padIsConnected(&pad); }

const char* PlayerInput::typeName() const {
    u32 s = padGetStyleSet(&pad);
    if (s & HidNpadStyleTag_NpadHandheld)  return "HANDHELD";
    if (s & HidNpadStyleTag_NpadFullKey)   return "PRO CONTROLLER";
    if (s & HidNpadStyleTag_NpadJoyDual)   return "JOY-CON PAIR";
    if (s & HidNpadStyleTag_NpadJoyLeft)   return "JOY-CON (L)";
    if (s & HidNpadStyleTag_NpadJoyRight)  return "JOY-CON (R)";
    return s ? "CONTROLLER" : "";
}

// Turns a stick position into d-pad bits (threshold ~half way).
static u64 stickToDpad(float x, float y) {
    const float t = 0.5f * JOYSTICK_MAX;
    u64 b = 0;
    if (y >  t) b |= HidNpadButton_Up;
    if (y < -t) b |= HidNpadButton_Down;
    if (x < -t) b |= HidNpadButton_Left;
    if (x >  t) b |= HidNpadButton_Right;
    return b;
}

void PlayerInput::update() {
    padUpdate(&pad);
    u64 raw = padGetButtons(&pad);
    u32 style = padGetStyleSet(&pad);
    u64 b = raw;

    if (style & HidNpadStyleTag_NpadJoyLeft) {
        // Sideways left Joy-Con: its arrow buttons become the face buttons.
        HidAnalogStickState st = padGetStickPos(&pad, 0);
        b = 0;
        if (raw & HidNpadButton_Left)   b |= HidNpadButton_B;
        if (raw & HidNpadButton_Up)     b |= HidNpadButton_Y;
        if (raw & HidNpadButton_Right)  b |= HidNpadButton_X;
        if (raw & HidNpadButton_Down)   b |= HidNpadButton_A;
        if (raw & HidNpadButton_LeftSL) b |= HidNpadButton_L;
        if (raw & HidNpadButton_LeftSR) b |= HidNpadButton_R;
        if (raw & HidNpadButton_Minus)  b |= HidNpadButton_Plus;
        if (raw & HidNpadButton_StickL) b |= HidNpadButton_StickL;
        b |= stickToDpad(-(float)st.y, (float)st.x);
    } else if (style & HidNpadStyleTag_NpadJoyRight) {
        HidAnalogStickState st = padGetStickPos(&pad, 1);
        b = 0;
        if (raw & HidNpadButton_A)       b |= HidNpadButton_B;
        if (raw & HidNpadButton_B)       b |= HidNpadButton_Y;
        if (raw & HidNpadButton_X)       b |= HidNpadButton_A;
        if (raw & HidNpadButton_Y)       b |= HidNpadButton_X;
        if (raw & HidNpadButton_RightSL) b |= HidNpadButton_L;
        if (raw & HidNpadButton_RightSR) b |= HidNpadButton_R;
        if (raw & HidNpadButton_Plus)    b |= HidNpadButton_Plus;
        if (raw & HidNpadButton_StickR)  b |= HidNpadButton_StickL;
        b |= stickToDpad((float)st.y, -(float)st.x);
    } else {
        // Full controllers: treat the left stick like the d-pad.
        if (raw & HidNpadButton_StickLUp)    b |= HidNpadButton_Up;
        if (raw & HidNpadButton_StickLDown)  b |= HidNpadButton_Down;
        if (raw & HidNpadButton_StickLLeft)  b |= HidNpadButton_Left;
        if (raw & HidNpadButton_StickLRight) b |= HidNpadButton_Right;
    }
    prev = held;
    held = b;
    down = held & ~prev;
}
