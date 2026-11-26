#include "menu.h"
using namespace theme;

void drawBackground(UI& ui) {
    ui.vgradient(0, 0, UI::W, UI::H / 2, Color{ 132, 132, 140 }, Color{ 40, 40, 46 });
    ui.vgradient(0, UI::H / 2, UI::W, UI::H / 2, Color{ 40, 40, 46 }, Color{ 0, 0, 0 });
}

void drawTitle(UI& ui, int y) {
    const std::string a = "SUPER MARIO KART", b = " NX";
    int wa = ui.textWidth(a, Font::Big), wb = ui.textWidth(b, Font::Big);
    int x = UI::W / 2 - (wa + wb) / 2;
    ui.textShadow(a, x, y, WHITE, Font::Big);
    ui.textShadow(b, x + wa, y, RED, Font::Big);
    // pixel rule under the title: red, then white, checker-like dashes
    int ry = y + 72, w = wa + wb;
    for (int i = 0; i * 16 < w; i++)
        ui.rect(x + i * 16, ry, 8, 6, (i & 1) ? WHITE : RED);
}

void drawWindow(UI& ui, int x, int y, int w, int h) {
    ui.rect(x + 8, y + 8, w, h, Color{ 0, 0, 0, 120 });   // hard drop shadow
    ui.rect(x, y, w, h, PANEL);
    ui.frame(x, y, w, h, 4, EDGE);
    ui.frame(x + 8, y + 8, w - 16, h - 16, 2, FAINT);
}

void drawArrow(UI& ui, int x, int y, int s, Color c) {
    // s = one font pixel. Right-pointing triangle built from columns.
    for (int col = 0; col < 4; col++) {
        int h = (7 - col * 2) * s;
        ui.rect(x + col * s, y + (col * s), s, h, c);
    }
}

void drawRow(UI& ui, int x, int y, int w, int h, const std::string& label,
             const std::string& value, bool sel, Color valueColor) {
    const int fs = ui.fontSize(Font::Normal), px = fs / 8;
    int ty = y + (h - fs) / 2;
    if (sel) {
        ui.rect(x, y, w, h, DARKRED);
        ui.rect(x, y, 6, h, RED);
        drawArrow(ui, x + 18, ty + px / 2, px, WHITE);
    }
    ui.text(label, x + 56, ty, sel ? WHITE : DIM, Font::Normal);
    if (!value.empty()) {
        std::string v = sel ? "< " + value + " >" : value;
        ui.text(v, x + w - 20, ty, sel ? WHITE : valueColor, Font::Normal, Align::Right);
    }
}

void drawFooter(UI& ui, const std::string& hints) {
    ui.rect(0, UI::H - 44, UI::W, 44, Color{ 0, 0, 0, 200 });
    ui.rect(0, UI::H - 46, UI::W, 2, FAINT);
    ui.text(hints, UI::W / 2, UI::H - 30, DIM, Font::Small, Align::Center);
}

void drawToast(UI& ui, const std::string& msg, int y) {
    int w = ui.textWidth(msg, Font::Small) + 48;
    int x = UI::W / 2 - w / 2;
    ui.rect(x, y, w, 40, Color{ 0, 0, 0, 230 });
    ui.frame(x, y, w, 40, 2, EDGE);
    ui.text(msg, UI::W / 2, y + 12, YELLOW, Font::Small, Align::Center);
}

std::string fitText(UI& ui, const std::string& s, Font f, int maxW) {
    if (ui.textWidth(s, f) <= maxW) return s;
    std::string t = s;
    while (!t.empty() && ui.textWidth(t + "..", f) > maxW) t.pop_back();
    return t + "..";
}
