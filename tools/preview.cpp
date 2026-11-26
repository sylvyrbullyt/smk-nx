// Desktop preview of the menu artwork (developer tool, not part of the Switch build).
// Build from the repo root:
//   g++ -std=c++17 -Iinclude -Itools/stub tools/preview.cpp source/ui.cpp source/menu.cpp \
//       source/config.cpp $(sdl2-config --cflags --libs) -lSDL2_ttf -lSDL2_image -o preview
// Run:  SDL_VIDEODRIVER=offscreen SDL_RENDER_DRIVER=software ./preview <main|settings|pause|icon> out.png
#include "ui.h"
#include "menu.h"
#include "config.h"
#include <SDL2/SDL_image.h>
#include <string.h>
using namespace theme;

static void save(UI& ui, const char* out, int w, int h) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Rect r{ 0, 0, w, h };
    SDL_RenderReadPixels(ui.renderer(), &r, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    if (strstr(out, ".jpg")) IMG_SaveJPG(s, out, 95); else IMG_SavePNG(s, out);
    printf("wrote %s\n", out);
}

int main(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "main";
    const char* out = argc > 2 ? argv[2] : "preview.png";
    UI ui;
    if (!ui.init()) { printf("init failed: %s\n", SDL_GetError()); return 1; }
    Config cfg;

    if (mode == "icon") {   // 256x256 app icon for the Homebrew Menu
        SDL_RenderSetLogicalSize(ui.renderer(), 0, 0);
        ui.vgradient(0, 0, 256, 128, Color{ 132, 132, 140 }, Color{ 40, 40, 46 });
        ui.vgradient(0, 128, 256, 128, Color{ 40, 40, 46 }, Color{ 0, 0, 0 });
        ui.frame(0, 0, 256, 256, 8, EDGE);
        ui.textShadow("SMK", 128, 64, WHITE, Font::Big, Align::Center);
        ui.textShadow("NX", 128, 132, RED, Font::Big, Align::Center);
        for (int i = 0; i < 9; i++) ui.rect(56 + i * 16, 196, 8, 6, (i & 1) ? WHITE : RED);
        save(ui, out, 256, 256);
        return 0;
    }

    drawBackground(ui);
    if (mode == "main") {
        drawTitle(ui, 96);
        const char* items[] = { "START GAME", "CONTROLLERS", "SETTINGS", "QUIT" };
        for (int i = 0; i < 4; i++) {
            int y = 250 + i * 70, w = ui.textWidth(items[i]);
            if (i == 0) drawArrow(ui, UI::W / 2 - w / 2 - 52, y + 2, 4, RED);
            ui.textShadow(items[i], UI::W / 2, y, i == 0 ? WHITE : DIM, Font::Normal, Align::Center);
        }
        std::string rom = "ROM OK  SUPER MARIO KART (USA)";
        int lw = ui.textWidth(rom, Font::Small);
        ui.rect(UI::W / 2 - lw / 2 - 28, 556, 16, 16, GREEN);
        ui.text(rom, UI::W / 2 + 12, 556, TEXT, Font::Small, Align::Center);
        ui.text("P1 HANDHELD", UI::W / 2 - 24, 596, TEXT, Font::Small, Align::Right);
        ui.text("P2 ---", UI::W / 2 + 24, 596, FAINT, Font::Small);
        ui.text("V1.0", UI::W - 24, 24, FAINT, Font::Small, Align::Right);
        drawFooter(ui, "A SELECT   + QUIT   IN GAME: CLICK A STICK TO PAUSE");
    } else if (mode == "settings") {
        const int wx = 80, wy = 36, ww = 1120, wh = 616;
        drawWindow(ui, wx, wy, ww, wh);
        ui.textShadow("SETTINGS", wx + 40, wy + 36, WHITE, Font::Big);
        const char* tabNames[] = { "VIDEO", "CONTROLS", "GAMEPLAY" };
        int tx = wx + ww - 40;
        for (int i = 2; i >= 0; i--) {
            int w = ui.textWidth(tabNames[i], Font::Small);
            tx -= w;
            ui.text(tabNames[i], tx, wy + 52, i == 0 ? WHITE : DIM, Font::Small);
            if (i == 0) ui.rect(tx, wy + 76, w, 4, RED);
            tx -= 40;
        }
        ui.text("L/R", wx + ww - 40, wy + 92, FAINT, Font::Small, Align::Right);
        ui.rect(wx + 24, wy + 120, ww - 48, 2, FAINT);
        cfg.fps = FpsPos::BottomRight;
        auto rows = optionsInTab(OptTab::Video);
        for (size_t i = 0; i < rows.size(); i++)
            drawRow(ui, wx + 24, wy + 140 + (int)i * 52, ww - 48, 48, optionLabel(rows[i]), optionValueName(cfg, rows[i]), i == 5);
        ui.rect(wx + 24, wy + wh - 80, ww - 48, 2, FAINT);
        std::string d = optionDescription(cfg, rows[5]);
        for (auto& ch : d) ch = (char)toupper((unsigned char)ch);
        ui.text(d, wx + 48, wy + wh - 54, TEXT, Font::Small);
        drawFooter(ui, "LEFT/RIGHT CHANGE   B SAVE & BACK   L/R TAB");
    } else {
        // Pause menu over a stand-in game picture
        ui.rect(160, 0, 960, 720, Color{ 60, 110, 70 });
        ui.rect(0, 0, UI::W, UI::H, Color{ 0, 0, 0, 150 });
        const int wx = 300, wy = 70, ww = 680, wh = 580;
        drawWindow(ui, wx, wy, ww, wh);
        ui.textShadow("PAUSED", UI::W / 2, wy + 36, WHITE, Font::Big, Align::Center);
        const char* items[] = { "RESUME", "SAVE STATE", "LOAD STATE", "SLOT", "CONTROLLERS", "RESET GAME", "QUIT TO MENU" };
        for (int i = 0; i < 7; i++)
            drawRow(ui, wx + 24, wy + 118 + i * 56, ww - 48, 52, items[i], i == 3 ? "1 SAVED" : "", i == 3, GREEN);
        ui.text("A SELECT   B RESUME", UI::W / 2, wy + wh - 44, DIM, Font::Small, Align::Center);
        drawToast(ui, "SAVED TO SLOT 1");
    }
    save(ui, out, UI::W, UI::H);
    return 0;
}
