#include "cheats.h"
#include <stdio.h>
#include <ctype.h>

static std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

static void writeTemplate(const std::string& path) {
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return;
    fprintf(f,
        "; Super Mario Kart NX - cheat list\n"
        ";\n"
        "; Add one cheat per line in the form:   Name = CODE\n"
        "; CODE can be a Game Genie code (XXXX-XXXX) or a Pro Action Replay code\n"
        "; (AAAAAAVV, e.g. 7E00AB05). Join several codes for one cheat with '+'.\n"
        "; Use codes made for the USA version of the game.\n"
        "; Lines starting with ';' are ignored. Each cheat appears as an On/Off\n"
        "; toggle in Settings > Gameplay and takes effect the next time you launch.\n"
        ";\n"
        "; Example layout (not a real code):\n"
        "; My Cheat = 7E000000+7E000100\n");
    fclose(f);
}

std::vector<Cheat> loadCheats(const std::string& path) {
    std::vector<Cheat> out;
    FILE* f = fopen(path.c_str(), "r");
    if (!f) { writeTemplate(path); return out; }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        std::string l = trim(line);
        if (l.empty() || l[0] == ';' || l[0] == '#') continue;
        size_t eq = l.rfind('=');
        if (eq == std::string::npos) continue;
        Cheat c{ trim(l.substr(0, eq)), trim(l.substr(eq + 1)) };
        if (!c.name.empty() && !c.code.empty() && c.code.size() < 240) out.push_back(c);
    }
    fclose(f);
    return out;
}
