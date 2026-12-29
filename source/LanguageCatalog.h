#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>

namespace LanguageCatalog
{
    using Locale = std::size_t;
    constexpr Locale English = 0;
    constexpr Locale Unknown = static_cast<Locale>(-1);

    enum class PluralRule { OneOther, Slavic };
    struct LanguageInfo
    {
        const char* tag;
        const char* name;
        const char* gameSuffix;
        const char* decimal;
        const char* group;
        PluralRule plural;
    };

    struct Argument
    {
        const char* name;
        std::string value;
    };

    std::size_t Count();
    const LanguageInfo& Info(Locale locale);
    Locale Find(const std::string& tag);
    const char* Get(Locale locale, const char* key);
    const char* TranslateEnglish(Locale locale, const char* value, const char* const* keys, std::size_t count);
    std::string Format(Locale locale, const char* key, std::initializer_list<Argument> arguments);
    std::string Plural(Locale locale, const char* key, std::int64_t count,
                       std::initializer_list<Argument> arguments = {});
    std::string Integer(Locale locale, std::int64_t value);
    std::string Decimal(Locale locale, std::string value);
}
