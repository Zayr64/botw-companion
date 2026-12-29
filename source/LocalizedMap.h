#pragma once

#include <cstdint>
#include <string>

// Names that come with the app or from the SD card, in the language of the app. Without a translation, the English one.
namespace LocalizedMap
{
    const std::string& Shrine(uint32_t hash, const std::string& fallback); // from shrines.<language>.txt
    const char* MaterialSource(const char* label);
    std::string ArmorSource(const std::string& text); // "Chest \xC2\xB7 <place>": the first part is the app's, the second the file's
}
