#pragma once

#include <string>

#include "ObjectTypes.h"
#include "LanguageCatalog.h"

// The texts of the interface, in the language of the console or in the one chosen in the language menu.
namespace Localization
{
    enum class Text
    {
#define MAP_MESSAGE(id) id,
#define MAP_SHARED_MESSAGE(id, shared) id,
#define MAP_ALIAS_MESSAGE(id, base) id,
#include "MapMessageKeys.inc"
#undef MAP_ALIAS_MESSAGE
#undef MAP_SHARED_MESSAGE
#undef MAP_MESSAGE
        Count
    };

    using Language = LanguageCatalog::Locale;
    constexpr Language System = LanguageCatalog::Unknown; // no choice: the console's
    // The language chosen, kept in the file at `path` (none: no choice), else the console's; English when there is no
    // catalog for it
    void Initialize(Language consoleLanguage, const std::string& path = std::string());
    // The choice, or System, and its change: for the next time the app opens. False when the file was not written.
    Language Preference();
    bool SavePreference(Language language, const std::string& path);
    Language ActiveLanguage();
    inline std::string Format(const char* key, std::initializer_list<LanguageCatalog::Argument> arguments)
    {
        return LanguageCatalog::Format(ActiveLanguage(), key, arguments);
    }
    bool IsRussian();
    // The file of the game's names in this language ("quests.ru.txt" for "quests.txt") when there is a whole one, else
    // the one asked for, in English
    std::string ResourcePath(const std::string& path);
    std::string LiveError(const std::string& diagnostic);
    const std::string& Get(Text text);
    const std::string& GetObjectTypeName(Data::ObjectType objectType);
}
