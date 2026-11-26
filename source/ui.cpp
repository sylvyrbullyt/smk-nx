#include "ui.h"
#ifdef __SWITCH__
#include <switch.h>
#define FONT_PATH "romfs:/fonts/PressStart2P-Regular.ttf"
#else
#define FONT_PATH "romfs/fonts/PressStart2P-Regular.ttf"   // desktop preview build
#endif

constexpr int UI::kSizes[];

bool UI::init() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) return false;
    if (TTF_Init() < 0) return false;
#ifdef __SWITCH__
    // SDL itself switches 720p<->1080p when docking; start at the right size.
    bool docked = appletGetOperationMode() == AppletOperationMode_Console;
#else
    bool docked = false;
#endif
    win_ = SDL_CreateWindow("smk", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                            docked ? 1920 : 1280, docked ? 1080 : 720, 0);
    if (!win_) return false;
    ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren_) return false;
    SDL_RenderSetLogicalSize(ren_, W, H);
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < (int)Font::Count; i++) {
        fonts_[i] = TTF_OpenFont(FONT_PATH, kSizes[i]);
        if (!fonts_[i]) return false;
    }
    return true;
}

void UI::shutdown() {
    for (auto& kv : cache_) SDL_DestroyTexture(kv.second.tex);
    cache_.clear();
    for (auto& f : fonts_) if (f) { TTF_CloseFont(f); f = nullptr; }
    if (ren_) SDL_DestroyRenderer(ren_);
    if (win_) SDL_DestroyWindow(win_);
    TTF_Quit();
    SDL_Quit();
}

void UI::clear(Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_RenderClear(ren_);
}

void UI::rect(int x, int y, int w, int h, Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_Rect r{ x, y, w, h };
    SDL_RenderFillRect(ren_, &r);
}

void UI::frame(int x, int y, int w, int h, int t, Color c) {
    rect(x, y, w, t, c);
    rect(x, y + h - t, w, t, c);
    rect(x, y + t, t, h - 2 * t, c);
    rect(x + w - t, y + t, t, h - 2 * t, c);
}

static SDL_Vertex vtx(float x, float y, Color c) {
    return SDL_Vertex{ { x, y }, { c.r, c.g, c.b, c.a }, { 0, 0 } };
}

void UI::quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
              Color c0, Color c1, Color c2, Color c3) {
    SDL_Vertex v[4] = { vtx(x0, y0, c0), vtx(x1, y1, c1), vtx(x2, y2, c2), vtx(x3, y3, c3) };
    const int idx[6] = { 0, 1, 2, 0, 2, 3 };
    SDL_RenderGeometry(ren_, nullptr, v, 4, idx, 6);
}

void UI::vgradient(float x, float y, float w, float h, Color top, Color bottom) {
    quad(x, y, x + w, y, x + w, y + h, x, y + h, top, top, bottom, bottom);
}

// Text is rendered without anti-aliasing (pixel font) and cached as white textures.
UI::Cached& UI::glyphs(const std::string& s, Font f) {
    std::string key = std::to_string((int)f) + '\x01' + s;
    auto it = cache_.find(key);
    if (it != cache_.end()) return it->second;
    if (cache_.size() > 400) {   // simple bound: drop everything and rebuild as needed
        for (auto& kv : cache_) SDL_DestroyTexture(kv.second.tex);
        cache_.clear();
    }
    Cached c{ nullptr, 0, 0 };
    SDL_Surface* surf = TTF_RenderUTF8_Solid(fonts_[(int)f], s.c_str(), SDL_Color{ 255, 255, 255, 255 });
    if (surf) {
        c.tex = SDL_CreateTextureFromSurface(ren_, surf);
        c.w = surf->w; c.h = surf->h;
        SDL_FreeSurface(surf);
        if (c.tex) SDL_SetTextureScaleMode(c.tex, SDL_ScaleModeNearest);
    }
    return cache_[key] = c;
}

void UI::text(const std::string& s, int x, int y, Color c, Font f, Align a) {
    if (s.empty()) return;
    Cached& g = glyphs(s, f);
    if (!g.tex) return;
    SDL_SetTextureColorMod(g.tex, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(g.tex, c.a);
    int dx = a == Align::Center ? x - g.w / 2 : a == Align::Right ? x - g.w : x;
    dx &= ~1;   // keep on even units so pixels stay square when scaled 1.5x
    SDL_Rect dst{ dx, y & ~1, g.w, g.h };
    SDL_RenderCopy(ren_, g.tex, nullptr, &dst);
}

void UI::textShadow(const std::string& s, int x, int y, Color c, Font f, Align a) {
    int off = kSizes[(int)f] / 8;   // one font pixel
    text(s, x + off, y + off, Color{ 0, 0, 0, (uint8_t)(c.a * 4 / 5) }, f, a);
    text(s, x, y, c, f, a);
}

int UI::textWidth(const std::string& s, Font f) {
    int w = 0, h = 0;
    TTF_SizeUTF8(fonts_[(int)f], s.c_str(), &w, &h);
    return w;
}

void UI::present() { SDL_RenderPresent(ren_); }
void UI::useMenuCoords()  { SDL_RenderSetLogicalSize(ren_, W, H); }
void UI::usePixelCoords() { SDL_RenderSetLogicalSize(ren_, 0, 0); SDL_RenderSetScale(ren_, 1.f, 1.f); SDL_RenderSetViewport(ren_, nullptr); }
void UI::outputSize(int& w, int& h) { SDL_GetRendererOutputSize(ren_, &w, &h); }
