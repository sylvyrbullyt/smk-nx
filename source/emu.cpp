// Minimal libretro frontend around the statically linked Snes9x core:
// video (SDL texture), audio (SDL queue), input (libnx pads), SRAM, pause menu.
#include "emu.h"
#include "libretro.h"
#include "menu.h"
#include <SDL2/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <vector>

namespace {

// ---- Core <-> frontend shared state -------------------------------------------
std::string         g_sysDir;
retro_pixel_format  g_fmt = RETRO_PIXEL_FORMAT_0RGB1555;
SDL_Texture*        g_tex = nullptr;        // core frame (up to 512x512)
SDL_Texture*        g_scaled = nullptr;     // integer prescale for "sharp + smooth"
int                 g_scaledW = 0, g_scaledH = 0;
int                 g_fbW = 256, g_fbH = 224;
SDL_AudioDeviceID   g_audio = 0;
Uint32              g_audioStart = 0, g_audioMax = 0;   // queue thresholds (bytes)
bool                g_audioRunning = false;
bool                g_audioMuted = false;    // fast-forward
uint16_t            g_buttons[2] = { 0, 0 };

void logCb(enum retro_log_level level, const char* fmt, ...) {
    va_list ap; va_start(ap, fmt); vprintf(fmt, ap); va_end(ap);
}

bool envCb(unsigned cmd, void* data) {
    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
            ((retro_log_callback*)data)->log = logCb; return true;
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            *(const char**)data = g_sysDir.c_str(); return true;
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
            auto f = *(const retro_pixel_format*)data;
            if (f == RETRO_PIXEL_FORMAT_RGB565 || f == RETRO_PIXEL_FORMAT_XRGB8888 || f == RETRO_PIXEL_FORMAT_0RGB1555) {
                g_fmt = f; return true;
            }
            return false;
        }
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            *(bool*)data = true; return true;
        case RETRO_ENVIRONMENT_SET_GEOMETRY:
            return true;
        case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
            *(int*)data = 3; return true;
        default:
            return false;   // core falls back to its defaults (incl. all core options)
    }
}

void videoCb(const void* data, unsigned w, unsigned h, size_t pitch) {
    if (!data || !g_tex) return;   // NULL = duplicate of the previous frame
    g_fbW = (int)w; g_fbH = (int)h;
    SDL_Rect r{ 0, 0, (int)w, (int)h };
    SDL_UpdateTexture(g_tex, &r, data, (int)pitch);
}

size_t audioBatchCb(const int16_t* data, size_t frames) {
    if (!g_audio || g_audioMuted) return frames;
    if (SDL_GetQueuedAudioSize(g_audio) < g_audioMax)   // drop if we are far ahead
        SDL_QueueAudio(g_audio, data, (Uint32)(frames * 4));
    if (!g_audioRunning && SDL_GetQueuedAudioSize(g_audio) >= g_audioStart) {
        SDL_PauseAudioDevice(g_audio, 0);
        g_audioRunning = true;
    }
    return frames;
}
void audioSampleCb(int16_t l, int16_t r) { int16_t s[2] = { l, r }; audioBatchCb(s, 1); }

void inputPollCb() {}  // pads are read once per frame in the main loop
int16_t inputStateCb(unsigned port, unsigned device, unsigned index, unsigned id) {
    if (port > 1 || (device & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD) return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return (int16_t)g_buttons[port];
    return (g_buttons[port] >> id) & 1;
}

// Input arrives in the standard layout (see input.cpp); apply the user's remapping.
uint16_t mapPad(u64 b, const Config& cfg) {
    uint16_t m = 0;
    auto set = [&](u64 mask, unsigned id) { if (b & mask) m |= (uint16_t)(1u << id); };
    for (int i = 0; i < SB_Count; i++) set(cfg.map[i], snesButtonRetroId(i));
    set(HidNpadButton_Up,    RETRO_DEVICE_ID_JOYPAD_UP);
    set(HidNpadButton_Down,  RETRO_DEVICE_ID_JOYPAD_DOWN);
    set(HidNpadButton_Left,  RETRO_DEVICE_ID_JOYPAD_LEFT);
    set(HidNpadButton_Right, RETRO_DEVICE_ID_JOYPAD_RIGHT);
    // Can't press Up+Down / Left+Right on a real d-pad; some games glitch if you do.
    const uint16_t ud = (1u << RETRO_DEVICE_ID_JOYPAD_UP) | (1u << RETRO_DEVICE_ID_JOYPAD_DOWN);
    const uint16_t lr = (1u << RETRO_DEVICE_ID_JOYPAD_LEFT) | (1u << RETRO_DEVICE_ID_JOYPAD_RIGHT);
    if ((m & ud) == ud) m &= ~ud;
    if ((m & lr) == lr) m &= ~lr;
    return m;
}

// ---- Save states ----------------------------------------------------------------
std::string statePath(const std::string& dir, int slot) {
    return dir + "smk.state" + std::to_string(slot);
}
bool fileExists(const std::string& p) {
    FILE* f = fopen(p.c_str(), "rb");
    if (f) fclose(f);
    return f != nullptr;
}
bool saveState(const std::string& path) {
    size_t size = retro_serialize_size();
    if (!size) return false;
    std::vector<uint8_t> buf(size);
    if (!retro_serialize(buf.data(), size)) return false;
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(buf.data(), 1, size, f) == size;
    fclose(f);
    return ok;
}
bool loadState(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> buf(sz > 0 ? sz : 0);
    bool ok = sz > 0 && fread(buf.data(), 1, sz, f) == (size_t)sz;
    fclose(f);
    return ok && retro_unserialize(buf.data(), buf.size());
}

// ---- SRAM (battery save: time-trial records and ghosts) -----------------------
std::vector<uint8_t> g_lastSram;

void loadSram(const std::string& path) {
    void* mem = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t size = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || !size) return;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        size_t got = fread(mem, 1, size, f);
        fclose(f);
        printf("SRAM: loaded %zu of %zu bytes\n", got, size);
    }
    g_lastSram.assign((uint8_t*)mem, (uint8_t*)mem + size);
}

void saveSramIfChanged(const std::string& path) {
    uint8_t* mem = (uint8_t*)retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t size = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!mem || !size) return;
    if (g_lastSram.size() == size && !memcmp(g_lastSram.data(), mem, size)) return;
    if (FILE* f = fopen(path.c_str(), "wb")) {
        fwrite(mem, 1, size, f);
        fclose(f);
        g_lastSram.assign(mem, mem + size);
        printf("SRAM: saved %zu bytes\n", size);
    }
}

// ---- Display layout -----------------------------------------------------------
SDL_Rect computeDst(const Config& c, int outW, int outH) {
    // Hi-res (512 wide) and interlaced (448+ tall) frames cover the same screen area.
    int logicalH = g_fbH > 300 ? g_fbH / 2 : g_fbH;
    double aspect;
    switch (c.aspect) {
        case Aspect::R8x7:    aspect = 256.0 / logicalH; break;
        case Aspect::Stretch: aspect = (double)outW / outH; break;
        default:              aspect = 4.0 / 3.0; break;
    }
    int h;
    switch (c.size) {
        case Size::Integer: h = SDL_max(1, outH / logicalH) * logicalH; break;
        case Size::P90:     h = outH * 90 / 100; break;
        case Size::P80:     h = outH * 80 / 100; break;
        case Size::P70:     h = outH * 70 / 100; break;
        default:            h = outH; break;
    }
    int w = (int)lround(h * aspect);
    if (w > outW) { w = outW; h = (int)lround(w / aspect); }
    return SDL_Rect{ (outW - w) / 2, (outH - h) / 2, w, h };
}

void drawEffect(UI& ui, const Config& c, const SDL_Rect& dst) {
    if (c.effect == Effect::None) return;
    SDL_Renderer* ren = ui.renderer();
    int lines = g_fbH > 300 ? g_fbH / 2 : g_fbH;
    float lh = (float)dst.h / lines;
    uint8_t alpha = c.effect == Effect::Scanlines ? 70 : c.effect == Effect::HeavyScanlines ? 150 : 100;
    // Dark gap on the lower part of every console line, batched into one call.
    std::vector<SDL_Rect> r;
    r.reserve(lines);
    int gap = SDL_max(1, (int)lroundf(lh * 0.4f));
    for (int i = 0; i < lines; i++) {
        int y = dst.y + (int)lroundf((i + 1) * lh) - gap;
        r.push_back(SDL_Rect{ dst.x, y, dst.w, gap });
    }
    SDL_SetRenderDrawColor(ren, 0, 0, 0, alpha);
    SDL_RenderFillRects(ren, r.data(), (int)r.size());
    if (c.effect != Effect::CRT) return;
    // Phosphor mask: faint dark column every 3 output pixels.
    r.clear();
    for (int x = dst.x + 2; x < dst.x + dst.w; x += 3) r.push_back(SDL_Rect{ x, dst.y, 1, dst.h });
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 45);
    SDL_RenderFillRects(ren, r.data(), (int)r.size());
    // Darker edges (vignette).
    float ew = dst.w * 0.12f, eh = dst.h * 0.12f;
    Color k0{ 0, 0, 0, 0 }, k1{ 0, 0, 0, 130 };
    float x0 = dst.x, y0 = dst.y, x1 = dst.x + dst.w, y1 = dst.y + dst.h;
    ui.quad(x0, y0, x0 + ew, y0, x0 + ew, y1, x0, y1, k1, k0, k0, k1);
    ui.quad(x1 - ew, y0, x1, y0, x1, y1, x1 - ew, y1, k0, k1, k1, k0);
    ui.quad(x0, y0, x1, y0, x1, y0 + eh, x0, y0 + eh, k1, k1, k0, k0);
    ui.quad(x0, y1 - eh, x1, y1 - eh, x1, y1, x0, y1, k0, k0, k1, k1);
}

void drawGame(UI& ui, const Config& c) {
    SDL_Renderer* ren = ui.renderer();
    ui.usePixelCoords();
    int outW, outH;
    ui.outputSize(outW, outH);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_Rect src{ 0, 0, g_fbW, g_fbH };
    SDL_Rect dst = computeDst(c, outW, outH);

    if (c.filter == Filter::SharpSmooth) {
        // Upscale by a whole number with nearest-neighbour, then smooth the last bit.
        // Keeps pixels crisp but avoids uneven pixel widths at non-integer sizes.
        int k = SDL_max(1, (dst.h + g_fbH - 1) / g_fbH);
        int sw = g_fbW * k, sh = g_fbH * k;
        if (!g_scaled || sw != g_scaledW || sh != g_scaledH) {
            if (g_scaled) SDL_DestroyTexture(g_scaled);
            g_scaled = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sw, sh);
            g_scaledW = sw; g_scaledH = sh;
            if (g_scaled) SDL_SetTextureScaleMode(g_scaled, SDL_ScaleModeLinear);
        }
        if (g_scaled) {
            SDL_SetTextureScaleMode(g_tex, SDL_ScaleModeNearest);
            SDL_SetRenderTarget(ren, g_scaled);
            SDL_RenderCopy(ren, g_tex, &src, nullptr);
            SDL_SetRenderTarget(ren, nullptr);
            ui.usePixelCoords();
            SDL_RenderCopy(ren, g_scaled, nullptr, &dst);
            drawEffect(ui, c, dst);
            return;
        }
    }
    SDL_SetTextureScaleMode(g_tex, c.filter == Filter::Smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    SDL_RenderCopy(ren, g_tex, &src, &dst);
    drawEffect(ui, c, dst);
}

void drawFps(UI& ui, FpsPos pos, double fps) {
    if (pos == FpsPos::Off) return;
    ui.useMenuCoords();
    char buf[32];
    snprintf(buf, sizeof buf, "%.1f FPS", fps);
    int tw = ui.textWidth(buf, Font::Small), pad = 16, bw = tw + 20, bh = 32;
    int x = (pos == FpsPos::TopLeft || pos == FpsPos::BottomLeft) ? pad : UI::W - bw - pad;
    int y = (pos == FpsPos::TopLeft || pos == FpsPos::TopRight) ? pad : UI::H - bh - pad;
    ui.rect(x, y, bw, bh, Color{ 0, 0, 0, 150 });
    ui.text(buf, x + 10, y + 8, theme::WHITE, Font::Small);
}

void drawFastForward(UI& ui, int mult) {
    ui.useMenuCoords();
    std::string s = ">> " + std::to_string(mult) + "X";
    int w = ui.textWidth(s, Font::Small) + 24;
    ui.rect(UI::W / 2 - w / 2, 16, w, 32, Color{ 0, 0, 0, 150 });
    ui.text(s, UI::W / 2, 24, theme::WHITE, Font::Small, Align::Center);
}

bool openAudio(double coreRate, double coreFps) {
    // The Switch shows exactly 60 Hz but the SNES runs at ~60.1 fps. Play the audio
    // very slightly slower so one emulated frame of sound lasts exactly one screen refresh:
    // no drift, no crackle, and video stays perfectly smooth.
    int rate = (int)lround(coreRate * 60.0 / coreFps);
    SDL_AudioSpec want{}, have{};
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    g_audio = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (!g_audio) { printf("Audio: open failed: %s\n", SDL_GetError()); return false; }
    Uint32 bytesPerFrame = (Uint32)(rate * 4 / 60);
    g_audioStart = bytesPerFrame * 3;   // ~50 ms latency
    g_audioMax   = bytesPerFrame * 8;
    g_audioRunning = false;
    printf("Audio: %d Hz requested (core %.0f Hz @ %.4f fps)\n", rate, coreRate, coreFps);
    return true;
}

void closeAudio() {
    if (g_audio) SDL_CloseAudioDevice(g_audio);
    g_audio = 0;
}

void freeTextures() {
    if (g_tex) SDL_DestroyTexture(g_tex);
    if (g_scaled) SDL_DestroyTexture(g_scaled);
    g_tex = g_scaled = nullptr;
    g_scaledW = g_scaledH = 0;
}

bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return false; }
    out.resize(sz);
    bool ok = fread(out.data(), 1, sz, f) == (size_t)sz;
    fclose(f);
    return ok;
}


}  // namespace

void showControllerApplet() {
    HidLaControllerSupportArg arg;
    hidLaCreateControllerSupportArg(&arg);
    arg.hdr.player_count_min = 0;
    arg.hdr.player_count_max = 2;
    arg.hdr.enable_single_mode = true;          // lets two players share one pair of Joy-Cons
    arg.hdr.enable_permit_joy_dual = true;
    arg.hdr.enable_take_over_connection = true;
    arg.hdr.enable_identification_color = false;
    hidLaShowControllerSupport(nullptr, &arg);
}

void applyResolution(UI& ui, const Config& cfg) {
    if (cfg.resolution == Resolution::Auto) return;   // SDL handles dock changes itself
    int w = cfg.resolution == Resolution::R1080 ? 1920 : 1280;
    int h = cfg.resolution == Resolution::R1080 ? 1080 : 720;
    int cw, ch;
    SDL_GetWindowSize(ui.window(), &cw, &ch);
    if (cw != w || ch != h) SDL_SetWindowSize(ui.window(), w, h);
}

EmuExit runGame(EmuContext& ctx) {
    UI& ui = *ctx.ui;
    Config& cfg = *ctx.cfg;
    g_sysDir = ctx.dir.substr(0, ctx.dir.size() - 1);   // without trailing '/'

    std::vector<uint8_t> romData;
    if (!readFile(ctx.romPath, romData)) { ctx.error = "Could not read " + ctx.romPath; return EmuExit::LoadFailed; }

    retro_set_environment(envCb);
    retro_set_video_refresh(videoCb);
    retro_set_audio_sample(audioSampleCb);
    retro_set_audio_sample_batch(audioBatchCb);
    retro_set_input_poll(inputPollCb);
    retro_set_input_state(inputStateCb);
    retro_init();

    retro_game_info game{};
    game.path = ctx.romPath.c_str();
    game.data = romData.data();
    game.size = romData.size();
    if (!retro_load_game(&game)) {
        retro_deinit();
        ctx.error = "The emulator could not load smk.sfc (bad or unsupported ROM)";
        return EmuExit::LoadFailed;
    }
    for (size_t i = 0; i < ctx.cheats.size(); i++) {
        printf("Cheat on: %s = %s\n", ctx.cheats[i].name.c_str(), ctx.cheats[i].code.c_str());
        retro_cheat_set((unsigned)i, true, ctx.cheats[i].code.c_str());
    }
    retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
    retro_set_controller_port_device(1, RETRO_DEVICE_JOYPAD);

    retro_system_av_info av{};
    retro_get_system_av_info(&av);
    printf("Core: %ux%u, %.4f fps, %.0f Hz\n", av.geometry.base_width, av.geometry.base_height,
           av.timing.fps, av.timing.sample_rate);

    Uint32 texFmt = g_fmt == RETRO_PIXEL_FORMAT_XRGB8888 ? SDL_PIXELFORMAT_ARGB8888
                  : g_fmt == RETRO_PIXEL_FORMAT_RGB565   ? SDL_PIXELFORMAT_RGB565
                                                         : SDL_PIXELFORMAT_ARGB1555;
    g_tex = SDL_CreateTexture(ui.renderer(), texFmt, SDL_TEXTUREACCESS_STREAMING,
                              (int)SDL_max(av.geometry.max_width, 512u), (int)SDL_max(av.geometry.max_height, 512u));
    g_fbW = av.geometry.base_width; g_fbH = av.geometry.base_height;
    openAudio(av.timing.sample_rate, av.timing.fps);
    loadSram(ctx.srmPath);

    hidInitializeTouchScreen();

    EmuExit result = EmuExit::ToMenu;
    PlayerInput* pl = ctx.players;
    bool paused = false, running = true, ffWas = false;
    int pauseSel = 0, slot = 1;
    enum { P_Resume, P_Save, P_Load, P_Slot, P_Controllers, P_Reset, P_Quit, P_Count };
    u64 fpsStartTick = armGetSystemTick();
    uint64_t fpsFrames = 0, emuFrames = 0;
    double fps = 0.0;
    bool touchWasDown = false;
    std::string toast;
    int toastFrames = 0;
    auto notify = [&](const std::string& m) { toast = m; toastFrames = 120; };
    auto stopAudio = [&]() {
        SDL_PauseAudioDevice(g_audio, 1);
        SDL_ClearQueuedAudio(g_audio);
        g_audioRunning = false;   // restarts with a fresh buffer on the next frames
    };

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT) { running = false; result = EmuExit::QuitApp; }
        if (!running) break;
        applyResolution(ui, cfg);

        pl[0].update();
        pl[1].update();
        u64 down = pl[0].down | pl[1].down;
        u64 raw1 = padGetButtons(&pl[0].pad);

        HidTouchScreenState ts{};
        bool touchDown = hidGetTouchScreenStates(&ts, 1) && ts.count > 0;
        bool tapped = touchDown && !touchWasDown;
        touchWasDown = touchDown;

        // Pause: click either stick (any player), press - and + together, or tap the screen.
        bool combo = (pl[0].held & HidNpadButton_Minus) && (pl[0].held & HidNpadButton_Plus) &&
                     (pl[0].down & (HidNpadButton_Minus | HidNpadButton_Plus));
        if (!paused && ((down & (HidNpadButton_StickL | HidNpadButton_StickR)) || combo || tapped)) {
            paused = true; pauseSel = 0;
            stopAudio();
            g_audioMuted = false;
            saveSramIfChanged(ctx.srmPath);
            continue;
        }

        if (paused) {
            if (down & HidNpadButton_Up)   pauseSel = (pauseSel + P_Count - 1) % P_Count;
            if (down & HidNpadButton_Down) pauseSel = (pauseSel + 1) % P_Count;
            if (pauseSel == P_Slot) {
                if (down & (HidNpadButton_Right | HidNpadButton_A)) slot = slot % 9 + 1;
                if (down & HidNpadButton_Left) slot = (slot + 7) % 9 + 1;
            }
            bool resume = down & (HidNpadButton_B | HidNpadButton_StickL | HidNpadButton_StickR);
            if (down & HidNpadButton_A) {
                switch (pauseSel) {
                    case P_Resume: resume = true; break;
                    case P_Save:
                        notify(saveState(statePath(ctx.dir, slot)) ? "SAVED TO SLOT " + std::to_string(slot)
                                                                   : std::string("SAVE STATE FAILED"));
                        resume = true;
                        break;
                    case P_Load:
                        if (!fileExists(statePath(ctx.dir, slot))) { notify("SLOT " + std::to_string(slot) + " IS EMPTY"); break; }
                        notify(loadState(statePath(ctx.dir, slot)) ? "LOADED SLOT " + std::to_string(slot)
                                                                   : std::string("LOAD STATE FAILED"));
                        resume = true;
                        break;
                    case P_Controllers: showControllerApplet(); break;
                    case P_Reset: retro_reset(); resume = true; break;
                    case P_Quit:  running = false; result = EmuExit::ToMenu; break;
                    default: break;
                }
            }
            if (resume) paused = false;

            drawGame(ui, cfg);
            ui.useMenuCoords();
            ui.rect(0, 0, UI::W, UI::H, Color{ 0, 0, 0, 150 });
            const int wx = 300, wy = 70, ww = 680, wh = 580;
            drawWindow(ui, wx, wy, ww, wh);
            ui.textShadow("PAUSED", UI::W / 2, wy + 36, theme::WHITE, Font::Big, Align::Center);
            bool slotUsed = fileExists(statePath(ctx.dir, slot));
            std::string items[P_Count] = { "RESUME", "SAVE STATE", "LOAD STATE", "SLOT",
                                           "CONTROLLERS", "RESET GAME", "QUIT TO MENU" };
            for (int i = 0; i < P_Count; i++) {
                std::string val = i == P_Slot ? std::to_string(slot) + (slotUsed ? " SAVED" : " EMPTY") : "";
                drawRow(ui, wx + 24, wy + 118 + i * 56, ww - 48, 52, items[i], val, i == pauseSel,
                        slotUsed ? theme::GREEN : theme::DIM);
            }
            ui.text("A SELECT   B RESUME", UI::W / 2, wy + wh - 44, theme::DIM, Font::Small, Align::Center);
            ui.present();
            // Hold the inputs so the game doesn't see the button that closed the menu.
            g_buttons[0] = g_buttons[1] = 0;
            continue;
        }

        // Fast-forward while player 1 holds the right stick to the right.
        bool ff = (raw1 & HidNpadButton_StickRRight) != 0;
        if (ff != ffWas) { if (ff) stopAudio(); g_audioMuted = ff; ffWas = ff; }
        int runs = ff ? cfg.ffMultiplier() : 1;

        g_buttons[0] = mapPad(pl[0].held, cfg);
        g_buttons[1] = mapPad(pl[1].held, cfg);
        for (int i = 0; i < runs; i++) {
            retro_run();
            emuFrames++;
            if (emuFrames % 600 == 0) saveSramIfChanged(ctx.srmPath);   // every ~10 s
        }
        fpsFrames += runs;

        u64 now = armGetSystemTick();
        double secs = armTicksToNs(now - fpsStartTick) / 1e9;
        if (secs >= 0.5) { fps = fpsFrames / secs; fpsFrames = 0; fpsStartTick = now; }

        drawGame(ui, cfg);
        drawFps(ui, cfg.fps, fps);
        if (ff) drawFastForward(ui, runs);
        if (toastFrames > 0) { ui.useMenuCoords(); drawToast(ui, toast); toastFrames--; }
        ui.present();   // vsync paces emulation at the display's 60 Hz
    }

    g_audioMuted = false;
    saveSramIfChanged(ctx.srmPath);
    closeAudio();
    retro_unload_game();
    retro_deinit();
    freeTextures();
    g_buttons[0] = g_buttons[1] = 0;
    ui.useMenuCoords();
    return result;
}
