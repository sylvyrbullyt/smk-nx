#pragma once
#include <string>
#include <vector>
#include <switch.h>
#include "config.h"
#include "ui.h"
#include "cheats.h"
#include "input.h"

enum class EmuExit { ToMenu, QuitApp, LoadFailed };

struct EmuContext {
    UI*          ui;
    Config*      cfg;
    std::string  dir;       // folder holding the ROM, saves and config (with trailing '/')
    std::string  romPath;
    std::string  srmPath;
    PlayerInput* players;   // [0] player 1 (incl. handheld), [1] player 2
    std::string  error;     // filled when LoadFailed
    std::vector<Cheat> cheats;   // enabled cheats to apply at start
};

EmuExit runGame(EmuContext& ctx);

// Applies the Resolution setting (call once per frame after SDL events are pumped).
void applyResolution(UI& ui, const Config& cfg);

// Opens the system "Controllers" screen (1-2 players, single Joy-Cons allowed).
void showControllerApplet();
