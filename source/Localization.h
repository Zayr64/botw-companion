#pragma once

#include <string>

#include "ObjectTypes.h"
#include "LanguageCatalog.h"

// The texts of the interface, in the language of the console.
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
    // The console's language, or English when there is no catalog for it
    void Initialize(Language consoleLanguage);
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
