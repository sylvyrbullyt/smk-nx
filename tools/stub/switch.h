// Minimal stand-in for libnx's <switch.h> so the desktop preview tool can compile
// config.cpp. Values match libnx's HidNpadButton bits.
#pragma once
#include <stdint.h>
typedef uint64_t u64;
enum {
    HidNpadButton_A = 1ULL << 0, HidNpadButton_B = 1ULL << 1, HidNpadButton_X = 1ULL << 2,
    HidNpadButton_Y = 1ULL << 3, HidNpadButton_L = 1ULL << 6, HidNpadButton_R = 1ULL << 7,
    HidNpadButton_ZL = 1ULL << 8, HidNpadButton_ZR = 1ULL << 9,
    HidNpadButton_Plus = 1ULL << 10, HidNpadButton_Minus = 1ULL << 11,
};
