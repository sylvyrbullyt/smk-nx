#pragma once
#include <switch.h>

// Reads one player's controller and returns buttons in the standard (Pro Controller)
// layout, so a single Joy-Con held sideways behaves like a small full controller.
struct PlayerInput {
    PadState pad;
    u64 held = 0, down = 0, prev = 0;
    void init(HidNpadIdType id, bool withHandheld);
    void update();
    bool connected() const;
    const char* typeName() const;   // "PRO CONTROLLER", "JOY-CON (L)", ...
};

void inputInit();   // call once at startup: hold type, style set
