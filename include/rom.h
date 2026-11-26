#pragma once
#include <string>
#include <stdint.h>

struct RomInfo {
    bool        found = false;      // file exists and is readable
    bool        valid = false;      // looks like the USA Super Mario Kart
    size_t      fileSize = 0;
    size_t      headerSize = 0;     // 512 if a copier header is present
    std::string title;              // internal SNES header title
    uint8_t     region = 0xFF;      // 0x01 = USA
    bool        checksumOk = false;
    uint32_t    crc32 = 0;          // of the headerless image
    std::string message;            // human-readable status
};

RomInfo checkRom(const std::string& path);
