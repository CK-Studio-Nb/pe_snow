#include "memory.h"
#include <fstream>
#include <sstream>
#include <cstdlib>

bool Memory::FindModuleBase(const char* name, uintptr_t& base) const {
    std::ifstream maps("/proc/" + std::to_string(pid_) + "/maps");
    std::string line;
    while (std::getline(maps, line)) {
        if (line.find(name) == std::string::npos) continue;
        auto dash = line.find('-');
        if (dash == std::string::npos) continue;
        base = std::strtoull(line.substr(0, dash).c_str(), nullptr, 16);
        return true;
    }
    return false;
}
