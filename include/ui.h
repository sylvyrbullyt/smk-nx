#pragma once
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <unordered_map>

struct Color { uint8_t r, g, b, a = 255; };
// Pixel font sizes are multiples of 16 so glyphs stay perfectly square at 720p and 1080p.
enum class Font  { Small = 0, Normal, Big, Count };   // 16, 32, 48 px
enum class Align { Left, Center, Right };

class UI {
public:
    bool init();      // window, renderer, pixel font from romfs
    void shutdown();
    void clear(Color c);
    void text(const std::string& s, int x, int y, Color c, Font f = Font::Normal, Align a = Align::Left);
    void textShadow(const std::string& s, int x, int y, Color c, Font f = Font::Normal, Align a = Align::Left);
    int  textWidth(const std::string& s, Font f = Font::Normal);
    int  fontSize(Font f) const { return kSizes[(int)f]; }

    void rect(int x, int y, int w, int h, Color c);
    void frame(int x, int y, int w, int h, int thickness, Color c);   // outline only
    void vgradient(float x, float y, float w, float h, Color top, Color bottom);
    void quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
              Color c0, Color c1, Color c2, Color c3);   // TL, TR, BR, BL

    void present();
    SDL_Renderer* renderer() { return ren_; }
    SDL_Window*   window() { return win_; }
    void useMenuCoords();                    // 1280x720 logical layout
    void usePixelCoords();                   // real output pixels
    void outputSize(int& w, int& h);
    static constexpr int W = 1280, H = 720;
private:
    static constexpr int kSizes[(int)Font::Count] = { 16, 32, 48 };
    struct Cached { SDL_Texture* tex; int w, h; };
    Cached& glyphs(const std::string& s, Font f);
    SDL_Window*   win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    TTF_Font*     fonts_[(int)Font::Count] = {};
    std::unordered_map<std::string, Cached> cache_;
};
