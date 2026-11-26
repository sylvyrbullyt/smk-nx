// Validates the user-supplied ROM by locating its internal SNES header.
// Tries both LoROM (0x7FC0) and HiROM (0xFFC0) locations, with and without a
// 512-byte copier header, and picks the one whose checksum fields agree.
#include "rom.h"
#include <stdio.h>
#include <string.h>
#include <vector>
#include <zlib.h>

namespace {
int scoreHeader(const uint8_t* h) {
    int score = 0;
    uint16_t complement = h[0x1C] | (h[0x1D] << 8);
    uint16_t checksum   = h[0x1E] | (h[0x1F] << 8);
    if ((uint16_t)(checksum + complement) == 0xFFFF) score += 4;
    int printable = 0;
    for (int i = 0; i < 21; i++) if (h[i] >= 0x20 && h[i] < 0x7F) printable++;
    if (printable == 21) score += 2;
    uint8_t map = h[0x15] & 0xEF;
    if (map == 0x20 || map == 0x21 || map == 0x22 || map == 0x23 || map == 0x25) score += 1;
    return score;
}
}  // namespace

RomInfo checkRom(const std::string& path) {
    RomInfo r;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { r.message = "ROM not found: " + path; return r; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 8 * 1024 * 1024) {
        fclose(f);
        r.message = "ROM has an unexpected size (" + std::to_string(sz) + " bytes)";
        return r;
    }
    std::vector<uint8_t> data(sz);
    size_t got = fread(data.data(), 1, sz, f);
    fclose(f);
    if (got != (size_t)sz) { r.message = "Could not read the ROM file"; return r; }
    r.found = true;
    r.fileSize = sz;

    if (sz >= 4 && (!memcmp(data.data(), "PK\x03\x04", 4) || !memcmp(data.data(), "7z\xBC\xAF", 4))) {
        r.message = "smk.sfc is a zip/7z archive - unzip it on your Mac first";
        return r;
    }

    // Find the most plausible header location.
    int best = -1; size_t bestBase = 0, bestOff = 0;
    for (size_t base : { (size_t)0, (size_t)512 })
        for (size_t off : { (size_t)0x7FC0, (size_t)0xFFC0 }) {
            if (base + off + 0x20 > (size_t)sz) continue;
            int s = scoreHeader(data.data() + base + off);
            if (s > best) { best = s; bestBase = base; bestOff = off; }
        }
    if (best < 4) {
        char buf[160];
        snprintf(buf, sizeof buf, "Warning: no valid SNES header found (%ld bytes, starts %02X %02X %02X %02X)",
                 sz, data[0], data[1], data[2], data[3]);
        r.message = buf;
        return r;
    }

    r.headerSize = bestBase;
    const uint8_t* rom = data.data() + bestBase;
    size_t romSize = sz - bestBase;
    const uint8_t* h = rom + bestOff;
    for (int i = 0; i < 21; i++) r.title += (h[i] >= 0x20 && h[i] < 0x7F) ? (char)h[i] : ' ';
    while (!r.title.empty() && r.title.back() == ' ') r.title.pop_back();
    r.region = h[0x19];
    uint16_t checksum = h[0x1E] | (h[0x1F] << 8);
    uint32_t sum = 0;
    for (size_t i = 0; i < romSize; i++) sum += rom[i];
    r.checksumOk = ((uint16_t)sum == checksum);
    r.crc32 = crc32(0L, rom, romSize);

    bool titleOk  = (r.title == "SUPER MARIO KART");
    bool regionOk = (r.region == 0x01);
    r.valid = titleOk && regionOk && r.checksumOk;

    char buf[200];
    if (r.valid)
        snprintf(buf, sizeof buf, "ROM OK: %s (USA), %zu KB%s, CRC32 %08X",
                 r.title.c_str(), romSize / 1024, r.headerSize ? " +header" : "", r.crc32);
    else if (!titleOk)
        snprintf(buf, sizeof buf, "Warning: ROM title is \"%s\", expected SUPER MARIO KART", r.title.c_str());
    else if (!regionOk)
        snprintf(buf, sizeof buf, "Warning: ROM region code is %02X, expected 01 (USA)", r.region);
    else
        snprintf(buf, sizeof buf, "Warning: checksum mismatch (bad or modified dump), CRC32 %08X", r.crc32);
    r.message = buf;
    return r;
}
