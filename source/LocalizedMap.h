#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace LocalizedMap
{
    const std::string& Location(uint32_t hash, const std::string& fallback);
    const std::string& Shrine(uint32_t hash, const std::string& fallback);
    std::string KorokHint(int seed, const std::string& fallback);
    const char* Chest(std::size_t index);
    const char* HinoxWeapon(int index);
    const char* MaterialSource(const char* label);
    std::string ArmorSource(const std::string& text);
}
