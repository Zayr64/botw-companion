#include "LocalizedMap.h"

#include <cstddef>

#include "Localization.h"
#include "ShrineTexts.h"

const std::string& LocalizedMap::Shrine(uint32_t hash, const std::string& fallback)
{
    if (Localization::ActiveLanguage() == LanguageCatalog::English)
        return fallback;
    const ShrineTexts::Entry* entry = ShrineTexts::Find(hash);
    return entry != nullptr && !entry->name.empty() ? entry->name : fallback;
}

const char* LocalizedMap::MaterialSource(const char* label)
{
    static constexpr const char* keys[] = {
#include "MaterialSourceKeys.inc"
    };
    return LanguageCatalog::TranslateEnglish(Localization::ActiveLanguage(), label, keys, sizeof(keys) / sizeof(*keys));
}

std::string LocalizedMap::ArmorSource(const std::string& text)
{
    const auto locale = Localization::ActiveLanguage();
    if (locale == LanguageCatalog::English)
        return text;
    static constexpr const char* keys[] = {
#include "ArmorSourceKeys.inc"
    };
    const auto translate = [&](const std::string& part) -> std::string {
        return LanguageCatalog::TranslateEnglish(locale, part.c_str(), keys, sizeof(keys) / sizeof(*keys));
    };
    const std::string separator = " \xC2\xB7 ";
    const auto dot = text.find(separator);
    return dot == std::string::npos ? translate(text) :
        translate(text.substr(0, dot)) + separator + translate(text.substr(dot + separator.size()));
}
