#include "Localization.h"

#include <array>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <vector>
#include "DataFileEnd.h"

namespace
{
    constexpr const char* messageKeys[] = {
#define MAP_MESSAGE(id) "map." #id,
#define MAP_SHARED_MESSAGE(id, shared) "shared." #shared,
#define MAP_ALIAS_MESSAGE(id, base) nullptr,
#include "MapMessageKeys.inc"
#undef MAP_ALIAS_MESSAGE
#undef MAP_SHARED_MESSAGE
#undef MAP_MESSAGE
    };
    constexpr std::size_t MessageCount = sizeof(messageKeys) / sizeof(*messageKeys);
    static_assert(MessageCount == static_cast<std::size_t>(Localization::Text::Count), "Incomplete map message keys");

    Localization::Language preference = Localization::System;
    Localization::Language active = LanguageCatalog::English;

    bool ReadPreference(const std::string& path, Localization::Language& language)
    {
        std::ifstream in(path);
        std::string tag;
        if (!(in >> tag))
            return false;
        const Localization::Language found = tag == "system" ? Localization::System : LanguageCatalog::Find(tag);
        if (found == LanguageCatalog::Unknown && tag != "system")
            return false;
        language = found;
        return true;
    }
}

const std::string& Localization::Get(Text text)
{
    switch (text)
    {
#define MAP_MESSAGE(id)
#define MAP_SHARED_MESSAGE(id, shared)
#define MAP_ALIAS_MESSAGE(id, base) case Text::id: text = Text::base; break;
#include "MapMessageKeys.inc"
#undef MAP_ALIAS_MESSAGE
#undef MAP_SHARED_MESSAGE
#undef MAP_MESSAGE
    default: break;
    }
    static const auto translations = [] {
        std::vector<std::array<std::string, MessageCount>> values(LanguageCatalog::Count());
        for (Language locale = 0; locale < values.size(); ++locale)
            for (std::size_t i = 0; i < MessageCount; ++i)
                if (messageKeys[i])
                    values[locale][i] = LanguageCatalog::Get(locale, messageKeys[i]);
        return values;
    }();
    return translations[active][static_cast<std::size_t>(text)];
}

const std::string& Localization::GetObjectTypeName(Data::ObjectType objectType)
{
    const std::array<Text, static_cast<size_t>(Data::ObjectType::Count)> names = {{
        Text::Korok, Text::Shrine, Text::DLCShrine, Text::Location,
        Text::Hinox, Text::StoneTalus, Text::Molduga, Text::TreasureChest, Text::SpecialChest,
        Text::BreakableWall, Text::Quest, Text::Tower, Text::GreatFairy, Text::EnemyCamp, Text::Lynel
    }};
    static_assert(names.size() == static_cast<size_t>(Data::ObjectType::Count), "Singular names must match ObjectType");
    const int index = static_cast<int>(objectType);
    if (index < 0 || index >= static_cast<int>(names.size()))
        return Get(Text::ObjectInfo);
    return Get(names[static_cast<size_t>(index)]);
}

void Localization::Initialize(Language consoleLanguage, const std::string& path)
{
    preference = System;
    // Without the file, its copy: the app may have been closed between the two renames of SavePreference
    struct stat info;
    if (!path.empty() && !ReadPreference(path, preference) && stat(path.c_str(), &info) != 0)
        ReadPreference(path + ".bak", preference);
    const Language chosen = preference == System ? consoleLanguage : preference;
    active = chosen < LanguageCatalog::Count() ? chosen : LanguageCatalog::English;
}

Localization::Language Localization::Preference() { return preference; }

bool Localization::SavePreference(Language language, const std::string& path)
{
    if (path.empty() || (language != System && language >= LanguageCatalog::Count()))
        return false;
    const auto slash = path.find_last_of('/');
    if (slash != std::string::npos)
        mkdir(path.substr(0, slash).c_str(), 0777);
    const std::string fresh = path + ".tmp", backup = path + ".bak";
    std::ofstream out(fresh, std::ios::trunc);
    out << (language == System ? "system" : LanguageCatalog::Info(language).tag) << '\n';
    out.close();
    if (!out)
    {
        std::remove(fresh.c_str());
        return false;
    }
    // The console does not rename over a file: the old one waits as a copy until the new one is in its place
    std::remove(backup.c_str());
    const bool had = std::rename(path.c_str(), backup.c_str()) == 0;
    if (std::rename(fresh.c_str(), path.c_str()) != 0)
    {
        if (had)
            std::rename(backup.c_str(), path.c_str());
        std::remove(fresh.c_str());
        return false;
    }
    std::remove(backup.c_str());
    preference = language;
    return true;
}

Localization::Language Localization::ActiveLanguage() { return active; }
bool Localization::IsRussian() { return active == LanguageCatalog::Find("ru"); }

namespace {
    bool ValidLocalizedFile(const std::string& path, const std::string& legacy)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) return false;
        // Bound memory use for the three small text resources.
        in.seekg(0, std::ios::end);
        const auto size = in.tellg();
        if (size <= 0 || size > 16 * 1024 * 1024) return false;
        in.seekg(0);
        std::string text(static_cast<size_t>(size), '\0');
        if (!in.read(&text[0], size)) return false;
        if (DataFileEnd::Check(text.data(), text.size()).status != DataFileEnd::Status::Complete) return false;
        std::string header = text.substr(0, text.find('\n'));
        if (!header.empty() && header.back() == '\r') header.pop_back();
        if (legacy.find("quests.txt") != std::string::npos) return header == "# BOTW_UNEXPLORED_QUESTS 1" || header == "# BOTW_UNEXPLORED_QUESTS 2" || header == "# BOTW_UNEXPLORED_QUESTS 3";
        if (legacy.find("shrines.txt") != std::string::npos) return header == "# BOTW_COMPANION_SHRINES 1";
        if (legacy.find("cook-data.txt") != std::string::npos) return header == "BOTW_COMPENDIUM_DATA 1";
        return true;
    }
}

std::string Localization::ResourcePath(const std::string& path)
{
    const auto dot = path.rfind('.');
    if (active == LanguageCatalog::English || dot == std::string::npos)
        return path;
    const std::string translated = path.substr(0, dot) + "." + LanguageCatalog::Info(active).gameSuffix + path.substr(dot);
    return ValidLocalizedFile(translated, path) ? translated : path;
}

std::string Localization::LiveError(const std::string& diagnostic)
{
    if (active == LanguageCatalog::English || diagnostic.empty())
        return diagnostic;
    static constexpr const char* keys[] = {
#define LIVE_MESSAGE(id) "diagnostic." #id,
#include "LiveMessageKeys.inc"
#undef LIVE_MESSAGE
    };
    for (const char* key : keys)
        if (diagnostic == LanguageCatalog::Get(LanguageCatalog::English, key))
            return LanguageCatalog::Get(active, key);
    const std::string unsupported = LanguageCatalog::Get(LanguageCatalog::English, "map.UnsupportedVersion");
    if (diagnostic.compare(0, unsupported.size(), unsupported) == 0)
        return Get(Text::UnsupportedVersion) + diagnostic.substr(unsupported.size());
    return Get(Text::LiveDataUnreadable);
}
