// Super Mario Kart NX: boot menu, settings and launcher for the Snes9x core.
#include <switch.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "config.h"
#include "cheats.h"
#include "rom.h"
#include "ui.h"
#include "menu.h"
#include "input.h"
#include "emu.h"

using namespace theme;

static std::string g_dir = "sdmc:/switch/smk/";
static const char* kVersion = "V1.0";

// Folder the .nro was launched from (argv[0]), so the app also works if renamed/moved.
static void detectBaseDir(int argc, char* argv[]) {
    if (argc > 0 && argv[0]) {
        std::string p = argv[0];
        size_t slash = p.find_last_of('/');
        if (slash != std::string::npos && p.rfind("sdmc:", 0) == 0) g_dir = p.substr(0, slash + 1);
    }
}

static bool isFullApplication() {
    AppletType t = appletGetAppletType();
    return t == AppletType_Application || t == AppletType_SystemApplication;
}

// Shown with the plain text console so it works even with little memory available.
static void showRelaunchMessage() {
    consoleInit(NULL);
    padConfigureInput(8, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeAny(&pad);
    printf("\x1b[10;10HSuper Mario Kart NX needs full memory access.");
    printf("\x1b[13;10HIt was started in applet mode (e.g. from the Album).");
    printf("\x1b[15;10HPlease relaunch it by holding R while starting a game,");
    printf("\x1b[16;10Hthen open it from the Homebrew Menu.");
    printf("\x1b[20;10HPress any button to exit.");
    consoleUpdate(NULL);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad)) break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

enum class Screen { Main, Settings };
enum class Tab { Video = 0, Controls, Gameplay, Count };

int main(int argc, char* argv[]) {
    detectBaseDir(argc, argv);
    if (!isFullApplication()) { showRelaunchMessage(); return 0; }

    romfsInit();
    const std::string cfgPath = g_dir + "config.ini";
    const std::string romPath = g_dir + "smk.sfc";
    const std::string cheatPath = g_dir + "cheats.txt";
    Config cfg;
    if (!cfg.load(cfgPath)) cfg.save(cfgPath);   // create a default file on first run
    RomInfo rom = checkRom(romPath);
    std::vector<Cheat> cheats = loadCheats(cheatPath);

    UI ui;
    if (!ui.init()) { ui.shutdown(); romfsExit(); return 1; }

    inputInit();
    PlayerInput players[2];
    players[0].init(HidNpadIdType_No1, true);
    players[1].init(HidNpadIdType_No2, false);
    PlayerInput& p1 = players[0];

    Screen screen = Screen::Main;
    Tab tab = Tab::Video;
    int mainSel = 0, setSel = 0, scroll = 0;
    int listening = -1;          // SNES button waiting for a new Switch button
    u64 listenStart = 0;
    std::string toast;
    int toastFrames = 0;
    bool running = true;
    uint64_t frame = 0;

    const char* mainItems[] = { "START GAME", "CONTROLLERS", "SETTINGS", "QUIT" };
    const int mainCount = 4;

    // Rows of the current settings tab. Video/Gameplay rows >= 0 are option ids;
    // gameplay rows < 0 are cheats (-1 - index). Controls rows are SNES buttons + reset.
    auto tabRows = [&]() {
        std::vector<int> rows;
        if (tab == Tab::Video) rows = optionsInTab(OptTab::Video);
        else if (tab == Tab::Gameplay) {
            rows = optionsInTab(OptTab::Gameplay);
            for (size_t i = 0; i < cheats.size(); i++) rows.push_back(-1 - (int)i);
        } else for (int i = 0; i <= SB_Count; i++) rows.push_back(i);
        return rows;
    };

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev))
            if (ev.type == SDL_QUIT) running = false;
        if (!running) break;
        applyResolution(ui, cfg);
        ui.useMenuCoords();
        p1.update();
        players[1].update();
        u64 down = p1.down | players[1].down;   // either player can drive the menus
        frame++;

        // --- Input --------------------------------------------------------------
        if (listening >= 0) {
            u64 pressed = p1.down & remappableButtons();
            if (pressed) {
                cfg.map[listening] = pressed & (~pressed + 1);   // lowest set bit
                listening = -1;
            } else if (armTicksToNs(armGetSystemTick() - listenStart) > 5000000000ULL) {
                listening = -1;   // timed out, keep the old mapping
            }
            down = 0;
        }

        if (screen == Screen::Main) {
            if (down & HidNpadButton_Up)   mainSel = (mainSel + mainCount - 1) % mainCount;
            if (down & HidNpadButton_Down) mainSel = (mainSel + 1) % mainCount;
            if (down & HidNpadButton_Plus) running = false;
            if (down & HidNpadButton_A) {
                if (mainSel == 0) {
                    if (!rom.found) {
                        toast = "PUT SMK.SFC IN " + g_dir.substr(5);
                        toastFrames = 240;
                    } else {
                        cheats = loadCheats(cheatPath);
                        EmuContext ctx{ &ui, &cfg, g_dir, romPath, g_dir + "smk.srm", players, "", {} };
                        for (auto& c : cheats)
                            if (cfg.cheatsOn.count(c.name)) ctx.cheats.push_back(c);
                        EmuExit r = runGame(ctx);
                        if (r == EmuExit::QuitApp) running = false;
                        if (r == EmuExit::LoadFailed) { toast = ctx.error; toastFrames = 300; }
                        p1.update(); players[1].update();   // swallow the button that closed the game
                        continue;
                    }
                } else if (mainSel == 1) {
                    showControllerApplet();
                } else if (mainSel == 2) {
                    screen = Screen::Settings; tab = Tab::Video; setSel = 0; scroll = 0;
                    cheats = loadCheats(cheatPath);   // pick up edits made on the Mac
                } else {
                    running = false;
                }
            }
        } else {
            if (down & (HidNpadButton_L | HidNpadButton_ZL))
                { tab = (Tab)(((int)tab + (int)Tab::Count - 1) % (int)Tab::Count); setSel = scroll = 0; }
            if (down & (HidNpadButton_R | HidNpadButton_ZR))
                { tab = (Tab)(((int)tab + 1) % (int)Tab::Count); setSel = scroll = 0; }
            std::vector<int> rows = tabRows();
            int n = (int)rows.size();
            if (down & HidNpadButton_Up)   setSel = (setSel + n - 1) % n;
            if (down & HidNpadButton_Down) setSel = (setSel + 1) % n;
            int dir = 0;
            if (down & HidNpadButton_Right) dir = 1;
            if (down & HidNpadButton_Left)  dir = -1;
            int row = rows[setSel];

            if (tab == Tab::Controls) {
                if (down & HidNpadButton_A) {
                    if (row == SB_Count) { cfg.resetControls(); toast = "CONTROLS RESET TO DEFAULTS"; toastFrames = 120; }
                    else { listening = row; listenStart = armGetSystemTick(); }
                }
            } else if (row >= 0) {
                if (down & HidNpadButton_A) dir = 1;
                if (dir) optionStep(cfg, row, dir);
            } else if ((down & HidNpadButton_A) || dir) {
                const std::string& name = cheats[-1 - row].name;
                if (cfg.cheatsOn.count(name)) cfg.cheatsOn.erase(name); else cfg.cheatsOn.insert(name);
            }

            if (down & HidNpadButton_B) {
                toast = cfg.save(cfgPath) ? "SETTINGS SAVED" : "COULD NOT WRITE CONFIG.INI";
                toastFrames = 120;
                screen = Screen::Main;
            }
        }

        // --- Draw ---------------------------------------------------------------
        drawBackground(ui);

        if (screen == Screen::Main) {
            drawTitle(ui, 96);
            for (int i = 0; i < mainCount; i++) {
                int y = 250 + i * 70;
                bool sel = i == mainSel;
                int w = ui.textWidth(mainItems[i]);
                int x = UI::W / 2 - w / 2;
                if (sel && (frame / 24) % 4 != 3) drawArrow(ui, x - 52, y + 2, 4, RED);
                ui.textShadow(mainItems[i], UI::W / 2, y, sel ? WHITE : DIM, Font::Normal, Align::Center);
            }

            // Status lines: ROM and controllers
            Color rc = !rom.found ? RED : (rom.valid ? GREEN : YELLOW);
            std::string romLine = !rom.found ? "ROM NOT FOUND: PUT SMK.SFC IN " + g_dir.substr(5)
                                : rom.valid ? "ROM OK  SUPER MARIO KART (USA)"
                                            : "ROM WARNING: " + rom.message;
            for (auto& ch : romLine) ch = (char)toupper((unsigned char)ch);
            romLine = fitText(ui, romLine, Font::Small, 1060);
            int lw = ui.textWidth(romLine, Font::Small);
            ui.rect(UI::W / 2 - lw / 2 - 28, 556, 16, 16, rc);
            ui.text(romLine, UI::W / 2 + 12, 556, TEXT, Font::Small, Align::Center);

            for (int p = 0; p < 2; p++) {
                bool on = players[p].connected();
                std::string s = std::string(p == 0 ? "P1 " : "P2 ") + (on ? players[p].typeName() : "---");
                int x = p == 0 ? UI::W / 2 - 24 : UI::W / 2 + 24;
                ui.text(s, x, 596, on ? TEXT : FAINT, Font::Small, p == 0 ? Align::Right : Align::Left);
            }
            ui.text(kVersion, UI::W - 24, 24, FAINT, Font::Small, Align::Right);
            drawFooter(ui, "A SELECT   + QUIT   IN GAME: CLICK A STICK TO PAUSE");
        } else {
            const int wx = 80, wy = 36, ww = 1120, wh = 616;
            drawWindow(ui, wx, wy, ww, wh);
            ui.textShadow("SETTINGS", wx + 40, wy + 36, WHITE, Font::Big);

            // Tabs
            const char* tabNames[] = { "VIDEO", "CONTROLS", "GAMEPLAY" };
            int tx = wx + ww - 40;
            for (int i = (int)Tab::Count - 1; i >= 0; i--) {
                int w = ui.textWidth(tabNames[i], Font::Small);
                tx -= w;
                bool on = i == (int)tab;
                ui.text(tabNames[i], tx, wy + 52, on ? WHITE : DIM, Font::Small);
                if (on) ui.rect(tx, wy + 76, w, 4, RED);
                tx -= 40;
            }
            ui.text("L/R", wx + ww - 40, wy + 92, FAINT, Font::Small, Align::Right);
            ui.rect(wx + 24, wy + 120, ww - 48, 2, FAINT);

            std::vector<int> rows = tabRows();
            const int top = wy + 140, rowH = 52, visible = 7;
            int n = (int)rows.size();
            if (setSel >= n) setSel = n - 1;
            if (setSel < scroll) scroll = setSel;
            if (setSel >= scroll + visible) scroll = setSel - visible + 1;
            for (int vi = 0; vi < visible && scroll + vi < n; vi++) {
                int i = scroll + vi, row = rows[i], y = top + vi * rowH;
                bool sel = i == setSel;
                if (tab == Tab::Controls) {
                    if (row == SB_Count) { drawRow(ui, wx + 24, y, ww - 48, rowH - 4, "RESET TO DEFAULTS", "", sel); continue; }
                    bool wait = listening == row;
                    std::string val = wait ? ((frame / 15) % 2 ? "PRESS..." : "") : switchButtonsName(cfg.map[row]);
                    drawRow(ui, wx + 24, y, ww - 48, rowH - 4, snesButtonName(row), wait ? "" : val, sel && !wait);
                    if (wait) {
                        drawRow(ui, wx + 24, y, ww - 48, rowH - 4, snesButtonName(row), "", true);
                        ui.text(val, wx + ww - 44, y + 8, YELLOW, Font::Normal, Align::Right);
                    }
                } else if (row >= 0) {
                    drawRow(ui, wx + 24, y, ww - 48, rowH - 4, optionLabel(row), optionValueName(cfg, row), sel);
                } else {
                    const Cheat& c = cheats[-1 - row];
                    bool on = cfg.cheatsOn.count(c.name) > 0;
                    std::string label = fitText(ui, c.name, Font::Normal, 620);
                    for (auto& ch : label) ch = (char)toupper((unsigned char)ch);
                    drawRow(ui, wx + 24, y, ww - 48, rowH - 4, label, on ? "ON" : "OFF", sel, on ? GREEN : DIM);
                }
            }
            if (scroll > 0)             ui.text("^", wx + ww / 2, top - 18, DIM, Font::Small, Align::Center);
            if (scroll + visible < n)   ui.text("v", wx + ww / 2, top + visible * rowH, DIM, Font::Small, Align::Center);

            // Description of the selected row
            std::string desc;
            int row = rows[setSel];
            if (tab == Tab::Controls)
                desc = row == SB_Count ? "Restore the original button layout."
                     : *snesButtonHint(row) ? std::string("In the game: ") + snesButtonHint(row) + ". Press A, then the new button."
                                            : "Press A, then the new button.";
            else if (row >= 0) desc = optionDescription(cfg, row);
            else desc = "Cheat from cheats.txt. Applies the next time you start the game.";
            if (tab == Tab::Gameplay && cheats.empty() && setSel == n - 1)
                desc = "Add cheat codes to cheats.txt on your SD card to see them here.";
            for (auto& ch : desc) ch = (char)toupper((unsigned char)ch);
            ui.rect(wx + 24, wy + wh - 80, ww - 48, 2, FAINT);
            ui.text(fitText(ui, desc, Font::Small, ww - 96), wx + 48, wy + wh - 54, TEXT, Font::Small);

            const char* hint = tab == Tab::Controls ? "A REMAP   B SAVE & BACK   L/R TAB"
                             : tab == Tab::Video    ? "LEFT/RIGHT CHANGE   B SAVE & BACK   L/R TAB"
                                                    : "A TOGGLE   B SAVE & BACK   L/R TAB";
            drawFooter(ui, hint);
        }

        if (toastFrames > 0) { drawToast(ui, toast, screen == Screen::Main ? 470 + 160 - 2 : UI::H - 100); toastFrames--; }
        ui.present();
    }

    ui.shutdown();
    romfsExit();
    return 0;
}
