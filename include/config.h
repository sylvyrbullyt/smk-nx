#pragma once
#include <string>
#include <set>
#include <vector>
#include <stdint.h>

// Every option is a small enum stored as an int index into its value list.
enum class Resolution  { Auto = 0, R720, R1080, Count };     // Auto: 720p handheld, 1080p docked
enum class Aspect      { R4x3 = 0, R8x7, Stretch, Count };   // 8:7 = square pixels
enum class Size        { Fit = 0, Integer, P90, P80, P70, Count };
enum class Filter      { Sharp = 0, Smooth, SharpSmooth, Count };
enum class Effect      { None = 0, Scanlines, HeavyScanlines, CRT, Count };
enum class FpsPos      { Off = 0, TopLeft, TopRight, BottomLeft, BottomRight, Count };
enum class FastForward { X2 = 0, X3, X4, Count };

// SNES buttons that can be remapped (directions always use the d-pad / left stick).
enum SnesButton { SB_B = 0, SB_Y, SB_A, SB_X, SB_L, SB_R, SB_Select, SB_Start, SB_Count };

enum class OptTab { Video = 0, Gameplay };

struct Config {
    Resolution  resolution = Resolution::Auto;
    Aspect      aspect     = Aspect::R4x3;
    Size        size       = Size::Fit;
    Filter      filter     = Filter::Sharp;
    Effect      effect     = Effect::None;
    FpsPos      fps        = FpsPos::Off;
    FastForward ffSpeed    = FastForward::X3;
    uint64_t    map[SB_Count];           // Switch HidNpadButton mask for each SNES button
    std::set<std::string> cheatsOn;      // names of enabled cheats (from cheats.txt)

    Config() { resetControls(); }
    void resetControls();
    bool load(const std::string& path);  // false if missing/unreadable (defaults kept)
    bool save(const std::string& path) const;
    int  ffMultiplier() const { return (int)ffSpeed + 2; }
};

// Options, accessed generically by the Settings menu.
std::vector<int> optionsInTab(OptTab tab);
const char* optionLabel(int i);
const char* optionValueName(const Config& c, int i);
const char* optionDescription(const Config& c, int i);   // explains the current value
void optionStep(Config& c, int i, int dir);

// Controls helpers.
const char* snesButtonName(int b);       // "SNES B"
const char* snesButtonHint(int b);       // "ACCELERATE" (may be "")
unsigned    snesButtonRetroId(int b);    // RETRO_DEVICE_ID_JOYPAD_*
std::string switchButtonsName(uint64_t mask);
uint64_t    remappableButtons();         // mask of Switch buttons allowed in remapping
