#include "LocalizedMap.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>

#include "Chests.h"
#include "HinoxWeapons.h"
#include "Localization.h"
#include "ShrineTexts.h"

namespace
{
    struct LocationLabel
    {
        uint32_t hash;
        std::string name;
    };

    template<class T, std::size_t N> constexpr std::size_t Size(const T (&)[N]) { return N; }
    template<class T, std::size_t N> constexpr std::size_t Size(const std::array<T, N>&) { return N; }

#if __has_include("../local-data/include/RussianMapNames.inc")
#include "../local-data/include/RussianMapNames.inc"
#else
    const std::array<LocationLabel, 0> RussianLocations{};
    const std::array<const char*, 0> EnglishChests{};
    const std::array<const char*, 0> RussianChests{};
    const std::array<const char*, 0> RussianHinoxWeapons{};
#endif

#if __has_include("../local-data/include/RussianKorokHints.inc")
    constexpr const char* RussianKorokHints[] = {
#include "../local-data/include/RussianKorokHints.inc"
    };
    static_assert(Size(RussianKorokHints) == 900,
                  "The Russian guide has one hint for each Korok");
#else
    constexpr std::array<const char*, 0> RussianKorokHints{};
#endif
}

const std::string& LocalizedMap::Location(uint32_t hash, const std::string& fallback)
{
    if (!Localization::IsRussian() || Size(RussianLocations) == 0)
        return fallback;
    const auto end = std::end(RussianLocations);
    const auto found = std::lower_bound(std::begin(RussianLocations), end, hash,
        [](const LocationLabel& label, uint32_t key) { return label.hash < key; });
    return found != end && found->hash == hash ? found->name : fallback;
}

const char* LocalizedMap::Chest(std::size_t index)
{
    if (index >= static_cast<std::size_t>(Data::ChestItemNamesCount))
        return "";
    if (Localization::IsRussian() && index < Size(RussianChests))
        return RussianChests[index];
    if (index < Size(EnglishChests))
        return EnglishChests[index];
    return Data::ChestItemNames[index];
}

const std::string& LocalizedMap::Shrine(uint32_t hash, const std::string& fallback)
{
    if (!Localization::IsRussian())
        return fallback;
    static const std::string noName;
    const ShrineTexts::Entry* entry = ShrineTexts::Find(hash);
    return entry != nullptr ? entry->name : noName;
}

std::string LocalizedMap::KorokHint(int seed, const std::string& fallback)
{
    if (!Localization::IsRussian())
        return fallback;
    if (seed < 1 || seed > static_cast<int>(Size(RussianKorokHints)))
        return {};
    return RussianKorokHints[seed - 1];
}

const char* LocalizedMap::HinoxWeapon(int index)
{
    if (index < 0 || index >= Data::HinoxWeaponTableCount)
        return "";
    if (Localization::IsRussian() && static_cast<std::size_t>(index) < Size(RussianHinoxWeapons))
        return RussianHinoxWeapons[index];
    return Data::HinoxWeaponTable[index].name;
}

const char* LocalizedMap::MaterialSource(const char* label)
{
    if (!Localization::IsRussian())
        return label;
    static const struct { const char* en; const char* ru; } names[] = {
#include "MaterialSourceLabels.inc"
    };
    for (const auto& name : names)
        if (std::strcmp(label, name.en) == 0)
            return name.ru;
    return label;
}

std::string LocalizedMap::ArmorSource(const std::string& text)
{
    if (!Localization::IsRussian())
        return text;
    static const struct { const char* en; const char* ru; } names[] = {
#include "ArmorSourceLabels.inc"
    };
    const auto translate = [&](const std::string& part) -> std::string {
        for (const auto& name : names)
            if (part == name.en)
                return name.ru;
        return part;
    };
    const std::string separator = " · ";
    const auto dot = text.find(separator);
    return dot == std::string::npos ? translate(text) :
        translate(text.substr(0, dot)) + separator + translate(text.substr(dot + separator.size()));
}
