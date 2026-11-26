#pragma once
#include "ui.h"
#include <string>

// Shared 8-bit look used by the boot menu, settings and in-game pause menu.
namespace theme {
const Color WHITE{ 255, 255, 255 }, TEXT{ 236, 236, 240 }, DIM{ 140, 140, 150 }, FAINT{ 90, 90, 100 },
            RED{ 228, 52, 52 }, DARKRED{ 120, 20, 28 }, GREEN{ 96, 220, 110 }, YELLOW{ 255, 212, 80 },
            PANEL{ 12, 12, 16, 235 }, EDGE{ 210, 210, 220 };
}

void drawBackground(UI& ui);                               // gray -> dark gray -> black
void drawTitle(UI& ui, int y);                             // "SUPER MARIO KART NX"
void drawWindow(UI& ui, int x, int y, int w, int h);       // square framed panel
void drawArrow(UI& ui, int x, int y, int size, Color c);   // pixel ">" cursor
// One menu row. If value is non-empty it is right-aligned (with < > when selected).
void drawRow(UI& ui, int x, int y, int w, int h, const std::string& label,
             const std::string& value, bool selected, Color valueColor = theme::DIM);
void drawFooter(UI& ui, const std::string& hints);
void drawToast(UI& ui, const std::string& msg, int y = UI::H - 100);
std::string fitText(UI& ui, const std::string& s, Font f, int maxW);   // truncates with ".."
