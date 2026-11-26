// Minimal INI reader/writer with [video], [gameplay], [controls] and [cheats] sections.
#include "config.h"
#include <switch.h>
#include <stdio.h>
#include <ctype.h>

namespace {
struct Opt {
    OptTab tab; const char* section; const char* label; const char* key;
    std::vector<const char*> keys, names, descs;
};
const Opt kOpts[] = {
    { OptTab::Video, "video", "RESOLUTION", "resolution",
      { "auto", "720p", "1080p" }, { "AUTO", "720P", "1080P" },
      { "720p in handheld, 1080p when docked.", "Always render at 1280x720.", "Always render at 1920x1080." } },
    { OptTab::Video, "video", "ASPECT RATIO", "aspect",
      { "4:3", "8:7", "stretch" }, { "4:3", "8:7", "16:9" },
      { "Shaped like the original TV picture.", "Square pixels, exactly as the console draws them.",
        "Stretched to fill the whole screen." } },
    { OptTab::Video, "video", "SCREEN SIZE", "size",
      { "fit", "integer", "90", "80", "70" }, { "FIT", "INTEGER", "90%", "80%", "70%" },
      { "As large as the screen allows.", "Largest whole-number scale: every pixel the same size.",
        "Slightly smaller, with a border.", "Smaller, with a border.", "Smallest, with a wide border." } },
    { OptTab::Video, "video", "PIXEL FILTER", "filter",
      { "sharp", "smooth", "sharp_smooth" }, { "SHARP", "SMOOTH", "SHARP+SMOOTH" },
      { "Crisp, blocky pixels.", "Soft, blended pixels.", "Crisp pixels with softened uneven edges." } },
    { OptTab::Video, "video", "SCREEN EFFECT", "effect",
      { "none", "scanlines", "heavy_scanlines", "crt" }, { "NONE", "SCANLINES", "HEAVY LINES", "CRT" },
      { "Clean picture.", "Subtle dark lines between rows, like an old TV.",
        "Strong dark lines between rows.", "Scanlines, phosphor mask and darker corners." } },
    { OptTab::Video, "video", "FPS COUNTER", "fps",
      { "off", "top_left", "top_right", "bottom_left", "bottom_right" },
      { "OFF", "TOP LEFT", "TOP RIGHT", "BOTTOM LEFT", "BOTTOM RIGHT" },
      { "Hidden.", "Shown in the top-left corner.", "Shown in the top-right corner.",
        "Shown in the bottom-left corner.", "Shown in the bottom-right corner." } },
    { OptTab::Gameplay, "gameplay", "FAST-FORWARD", "fast_forward",
      { "2x", "3x", "4x" }, { "2X", "3X", "4X" },
      { "Hold the right stick right: 2x speed.", "Hold the right stick right: 3x speed.",
        "Hold the right stick right: 4x speed." } },
};
const int kNumOpts = sizeof(kOpts) / sizeof(kOpts[0]);

int* field(Config& c, int i) {
    switch (i) {
        case 0: return (int*)&c.resolution;
        case 1: return (int*)&c.aspect;
        case 2: return (int*)&c.size;
        case 3: return (int*)&c.filter;
        case 4: return (int*)&c.effect;
        case 5: return (int*)&c.fps;
        default: return (int*)&c.ffSpeed;
    }
}
int value(const Config& c, int i) { return *field(const_cast<Config&>(c), i); }

// ---- Controls ----
struct SnesDef { const char* name; const char* key; const char* hint; unsigned retroId; uint64_t def; };
const SnesDef kSnes[SB_Count] = {
    { "SNES B",      "snes_b",      "ACCELERATE", 0,  HidNpadButton_B },
    { "SNES Y",      "snes_y",      "BRAKE",      1,  HidNpadButton_Y },
    { "SNES A",      "snes_a",      "USE ITEM",   8,  HidNpadButton_A },
    { "SNES X",      "snes_x",      "",           9,  HidNpadButton_X },
    { "SNES L",      "snes_l",      "",           10, HidNpadButton_L | HidNpadButton_ZL },
    { "SNES R",      "snes_r",      "HOP / DRIFT", 11, HidNpadButton_R | HidNpadButton_ZR },
    { "SNES SELECT", "snes_select", "",           2,  HidNpadButton_Minus },
    { "SNES START",  "snes_start",  "PAUSE GAME", 3,  HidNpadButton_Plus },
};
struct SwDef { const char* name; uint64_t bit; };
const SwDef kSwitch[] = {
    { "A", HidNpadButton_A }, { "B", HidNpadButton_B }, { "X", HidNpadButton_X }, { "Y", HidNpadButton_Y },
    { "L", HidNpadButton_L }, { "R", HidNpadButton_R }, { "ZL", HidNpadButton_ZL }, { "ZR", HidNpadButton_ZR },
    { "PLUS", HidNpadButton_Plus }, { "MINUS", HidNpadButton_Minus },
};

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

uint64_t parseButtons(const std::string& v) {
    uint64_t m = 0;
    size_t start = 0;
    while (start <= v.size()) {
        size_t end = v.find(',', start);
        if (end == std::string::npos) end = v.size();
        std::string tok = trim(v.substr(start, end - start));
        for (auto& ch : tok) ch = (char)toupper((unsigned char)ch);
        for (auto& s : kSwitch) if (tok == s.name) m |= s.bit;
        start = end + 1;
    }
    return m;
}
}  // namespace

std::vector<int> optionsInTab(OptTab tab) {
    std::vector<int> v;
    for (int i = 0; i < kNumOpts; i++) if (kOpts[i].tab == tab) v.push_back(i);
    return v;
}
const char* optionLabel(int i) { return kOpts[i].label; }
const char* optionValueName(const Config& c, int i) { return kOpts[i].names[value(c, i)]; }
const char* optionDescription(const Config& c, int i) { return kOpts[i].descs[value(c, i)]; }
void optionStep(Config& c, int i, int dir) {
    int n = (int)kOpts[i].keys.size();
    *field(c, i) = (value(c, i) + n + dir) % n;
}

const char* snesButtonName(int b)    { return kSnes[b].name; }
const char* snesButtonHint(int b)    { return kSnes[b].hint; }
unsigned    snesButtonRetroId(int b) { return kSnes[b].retroId; }
uint64_t remappableButtons() {
    uint64_t m = 0;
    for (auto& s : kSwitch) m |= s.bit;
    return m;
}
std::string switchButtonsName(uint64_t mask) {
    std::string out;
    for (auto& s : kSwitch)
        if (mask & s.bit) { if (!out.empty()) out += "+"; out += s.name; }
    return out.empty() ? "NONE" : out;
}

void Config::resetControls() {
    for (int i = 0; i < SB_Count; i++) map[i] = kSnes[i].def;
}

bool Config::load(const std::string& path) {
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return false;
    char line[512];
    std::string section;
    while (fgets(line, sizeof line, f)) {
        std::string l = trim(line);
        if (l.empty() || l[0] == ';' || l[0] == '#') continue;
        if (l[0] == '[') { section = l.substr(1, l.find(']') - 1); continue; }
        size_t eq = l.rfind('=');
        if (eq == std::string::npos) continue;
        std::string k = trim(l.substr(0, eq)), v = trim(l.substr(eq + 1));
        if (section == "cheats") {
            if (v == "on" || v == "1") cheatsOn.insert(k);
            continue;
        }
        if (section == "controls") {
            for (int i = 0; i < SB_Count; i++)
                if (k == kSnes[i].key) map[i] = parseButtons(v);
            continue;
        }
        for (int i = 0; i < kNumOpts; i++) {
            if (k != kOpts[i].key) continue;
            for (size_t j = 0; j < kOpts[i].keys.size(); j++)
                if (v == kOpts[i].keys[j]) *field(*this, i) = (int)j;
        }
    }
    fclose(f);
    return true;
}

bool Config::save(const std::string& path) const {
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return false;
    fprintf(f, "; Super Mario Kart NX settings (edit here or in the Settings menu)\n");
    const char* section = "";
    for (int i = 0; i < kNumOpts; i++) {
        if (std::string(section) != kOpts[i].section) {
            section = kOpts[i].section;
            fprintf(f, "\n[%s]\n", section);
        }
        fprintf(f, "; %s:", kOpts[i].label);
        for (auto k : kOpts[i].keys) fprintf(f, " %s", k);
        fprintf(f, "\n%s=%s\n", kOpts[i].key, kOpts[i].keys[value(*this, i)]);
    }
    fprintf(f, "\n[controls]\n; Switch buttons: A B X Y L R ZL ZR PLUS MINUS (comma-separated)\n");
    for (int i = 0; i < SB_Count; i++) {
        std::string names = switchButtonsName(map[i]);
        if (names == "NONE") names = "";
        for (auto& ch : names) if (ch == '+') ch = ',';
        fprintf(f, "%s=%s\n", kSnes[i].key, names.c_str());
    }
    fprintf(f, "\n[cheats]\n; Names must match cheats.txt. on = enabled\n");
    for (auto& name : cheatsOn) fprintf(f, "%s=on\n", name.c_str());
    fclose(f);
    return true;
}
