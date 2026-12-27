#include "LanguageCatalog.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iterator>

namespace LanguageCatalog
{
    namespace
    {
        enum Form { One, Few, Many, Other };
        struct Message { const char* forms[4]; };
#include "LanguageCatalogData.inc"
        static_assert(sizeof(languages) / sizeof(*languages) == sizeof(messages) / sizeof(*messages),
                      "Each language must have a message table");

        Locale ValidLocale(Locale locale)
        {
            return locale < Count() ? locale : English;
        }

        const Message* FindMessage(Locale locale, const char* key)
        {
            const auto end = std::end(messageKeys);
            const auto found = std::lower_bound(std::begin(messageKeys), end, key,
                [](const char* entry, const char* value) { return std::strcmp(entry, value) < 0; });
            return found == end || std::strcmp(*found, key) != 0
                ? nullptr : &messages[ValidLocale(locale)][found - std::begin(messageKeys)];
        }

        Form SelectForm(PluralRule rule, std::int64_t count)
        {
            const auto value = count < 0 ? std::uint64_t{0} - static_cast<std::uint64_t>(count)
                                         : static_cast<std::uint64_t>(count);
            if (rule == PluralRule::OneOther)
                return value == 1 ? One : Other;
            const auto ones = value % 10, tens = value % 100;
            if (ones == 1 && tens != 11)
                return One;
            if (ones >= 2 && ones <= 4 && (tens < 12 || tens > 14))
                return Few;
            return Many;
        }

        std::string Substitute(const char* templateText, std::initializer_list<Argument> arguments,
                               const std::string* count)
        {
            std::string result;
            for (const char* next = templateText; *next; ++next)
            {
                if ((*next == '{' || *next == '}') && next[1] == *next)
                {
                    result += *next++;
                    continue;
                }
                if (*next != '{')
                {
                    result += *next;
                    continue;
                }
                const char* end = std::strchr(next + 1, '}');
                if (!end)
                {
                    result += next;
                    break;
                }
                const std::string name(next + 1, end);
                const auto argument = std::find_if(arguments.begin(), arguments.end(),
                    [&](const Argument& candidate) { return name == candidate.name; });
                if (count && name == "count")
                    result += *count;
                else if (argument != arguments.end())
                    result += argument->value;
                else
                    result.append(next, end + 1);
                next = end;
            }
            return result;
        }

        std::string NormalizeTag(std::string tag)
        {
            for (char& ch : tag)
                ch = ch == '_' ? '-' : static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return tag;
        }
    }

    std::size_t Count()
    {
        return sizeof(languages) / sizeof(*languages);
    }

    const LanguageInfo& Info(Locale locale)
    {
        return languages[ValidLocale(locale)];
    }

    Locale Find(const std::string& tag)
    {
        std::string normalized = NormalizeTag(tag);
        while (!normalized.empty())
        {
            for (Locale locale = 0; locale < Count(); ++locale)
                if (normalized == NormalizeTag(languages[locale].tag))
                    return locale;
            const auto region = normalized.rfind('-');
            if (region == std::string::npos)
                break;
            normalized.resize(region);
        }
        return Unknown;
    }

    const char* Get(Locale locale, const char* key)
    {
        const auto message = FindMessage(locale, key);
        return message ? message->forms[Other] : key;
    }

    const char* TranslateEnglish(Locale locale, const char* value, const char* const* keys, std::size_t count)
    {
        if (locale != English)
            for (std::size_t i = 0; i < count; ++i)
                if (std::strcmp(value, Get(English, keys[i])) == 0)
                    return Get(locale, keys[i]);
        return value;
    }

    std::string Format(Locale locale, const char* key, std::initializer_list<Argument> arguments)
    {
        return Substitute(Get(locale, key), arguments, nullptr);
    }

    std::string Plural(Locale locale, const char* key, std::int64_t count, std::initializer_list<Argument> arguments)
    {
        const auto message = FindMessage(locale, key);
        const auto form = SelectForm(Info(locale).plural, count);
        const auto text = message ? (message->forms[form] ? message->forms[form] : message->forms[Other]) : key;
        const auto formattedCount = Integer(locale, count);
        return Substitute(text, arguments, &formattedCount);
    }

    std::string Integer(Locale locale, std::int64_t value)
    {
        std::string text = std::to_string(value);
        const char* separator = Info(locale).group;
        const std::size_t digits = text.size() - (value < 0 ? 1 : 0);
        for (std::size_t count = 3; *separator && count < digits; count += 3)
            text.insert((value < 0 ? 1 : 0) + digits - count, separator);
        return text;
    }

    std::string Decimal(Locale locale, std::string value)
    {
        const auto decimalPoint = value.find('.');
        if (decimalPoint != std::string::npos)
            value.replace(decimalPoint, 1, Info(locale).decimal);
        return value;
    }
}
