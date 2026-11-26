#pragma once
#include <string>
#include <vector>

struct Cheat { std::string name, code; };

// Reads "Name = CODE" lines from cheats.txt. Creates a commented template if missing.
std::vector<Cheat> loadCheats(const std::string& path);
