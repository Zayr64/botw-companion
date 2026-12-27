#pragma once

#include <string>

#include "ObjectTypes.h"
#include "LanguageCatalog.h"

// User interface strings and language selection.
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
    constexpr Language System = LanguageCatalog::Unknown;
    constexpr const char* LanguageFile = "sdmc:/switch/botw-companion/language.txt";
    void Initialize(Language systemLanguage, const std::string& path = LanguageFile);
    Language ActiveLanguage();
    inline std::string Format(const char* key, std::initializer_list<LanguageCatalog::Argument> arguments)
    {
        return LanguageCatalog::Format(ActiveLanguage(), key, arguments);
    }
    bool IsRussian();
    Language Preference();
    bool SavePreference(Language language, const std::string& path = LanguageFile);
    std::string ExpectedResourcePath(const std::string& legacy);
    std::string ResourcePath(const std::string& legacy);
    std::string LiveError(const std::string& diagnostic);
    const std::string& Get(Text text);
    const std::string& GetObjectTypeName(Data::ObjectType objectType);
}
