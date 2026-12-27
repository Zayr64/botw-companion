#include "CompendiumText.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

#include "Cook.h"
#include <array>
#include <vector>

namespace CompendiumText
{
    using namespace Compendium;

    namespace
    {
        constexpr const char* keys[] = {
#define COMPENDIUM_KEY(id, key) key,
#include "CompendiumMessageKeys.inc"
#undef COMPENDIUM_KEY
        };
        constexpr std::size_t KeyCount = sizeof(keys) / sizeof(*keys);
        static_assert(KeyCount == static_cast<std::size_t>(Msg::Count), "Incomplete Compendium message keys");

        void UppercaseAt(std::string& text, std::size_t offset)
        {
            const auto first = static_cast<unsigned char>(text[offset]);
            const auto second = offset + 1 < text.size() ? static_cast<unsigned char>(text[offset + 1]) : 0;
            if (first < 0x80)
                text[offset] = static_cast<char>(std::toupper(first));
            else if (first == 0xD0 && second >= 0xB0 && second <= 0xBF)
                text[offset + 1] = static_cast<char>(second - 0x20);
            else if (first == 0xD1 && second >= 0x80 && second <= 0x8F)
            {
                text[offset] = static_cast<char>(0xD0);
                text[offset + 1] = static_cast<char>(second + 0x20);
            }
            else if (first == 0xD1 && second == 0x91)
            {
                text[offset] = static_cast<char>(0xD0);
                text[offset + 1] = static_cast<char>(0x81);
            }
        }

    }

    const char* T(Msg message)
    {
        static const auto translations = [] {
            std::vector<std::array<const char*, KeyCount>> values(LanguageCatalog::Count());
            for (LanguageCatalog::Locale locale = 0; locale < values.size(); ++locale)
                for (std::size_t i = 0; i < KeyCount; ++i)
                    values[locale][i] = LanguageCatalog::Get(locale, keys[i]);
            return values;
        }();
        return translations[Localization::ActiveLanguage()][static_cast<std::size_t>(message)];
    }

    std::string Decimal(std::string value)
    {
        return LanguageCatalog::Decimal(Localization::ActiveLanguage(), std::move(value));
    }

    std::string Number(int32_t n)
    {
        return LanguageCatalog::Integer(Localization::ActiveLanguage(), n);
    }

    static const char* RussianPlural(int n, const char* one, const char* few, const char* many)
    {
        const int last = n % 10, tens = n % 100;
        return tens >= 11 && tens <= 14 ? many : last == 1 ? one : last >= 2 && last <= 4 ? few : many;
    }

    std::string Hearts(int32_t quarters)
    {
        char buf[16];
        if (quarters % 4 == 0)
            snprintf(buf, sizeof(buf), "%d", quarters / 4);
        else
            snprintf(buf, sizeof(buf), "%.2f", quarters / 4.0);
        return Decimal(buf);
    }

    std::string HeartCount(int32_t quarters, bool yellow)
    {
        if (!CompendiumText::IsRussian())
            return Hearts(quarters) + T(yellow ? (quarters == 4 ? Msg::YellowHeartOne : Msg::YellowHeartsMany) : Msg::HeartsMany);
        const char* label = yellow
            ? RussianPlural(quarters / 4, T(Msg::YellowHeartOne), T(Msg::YellowHeartsFew), T(Msg::YellowHeartsMany))
            : RussianPlural(quarters / 4, T(Msg::HeartOne), T(Msg::HeartsFew), T(Msg::HeartsMany));
        if (quarters % 4 != 0)
            label = yellow ? T(Msg::PartialYellowHeart) : T(Msg::HeartsFew);
        return Hearts(quarters) + label;
    }

    std::string Wheels(int32_t units, int perWheel)
    {
        char buf[16];
        snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(units) / perWheel);
        return Decimal(buf);
    }

    // Keep the localized dish name separate from the cooking engine.
    void DisplayDishName(const CookData& data, const CookResult& result, char* out, size_t size)
    {
        if (!CompendiumText::IsRussian())
        {
            DishName(data, result, out, size);
            return;
        }
        const Actor* dish = data.FindActor(result.actor);
        const char* base = dish && dish->display[0] ? dish->display : T(Msg::DishUnknown);
        const char* effect = "";
        if (!result.failure) switch (result.effect) {
        case AttackUp: effect = T(Msg::DishEffectAttack); break;
        case DefenseUp: effect = T(Msg::DishEffectDefense); break;
        case MovingSpeed: effect = T(Msg::DishEffectSpeed); break;
        case Quietness: effect = T(Msg::DishEffectStealth); break;
        case ResistHot: effect = T(Msg::DishEffectHeat); break;
        case ResistCold: effect = T(Msg::DishEffectCold); break;
        case ResistElectric: effect = T(Msg::DishEffectShock); break;
        case Fireproof: effect = T(Msg::DishEffectFlame); break;
        case LifeMaxUp: effect = T(Msg::DishEffectHearty); break;
        case ExGutsMaxUp: effect = T(Msg::DishEffectEnduring); break;
        case GutsRecover: effect = T(Msg::DishEffectEnergizing); break;
        default: break;
        }
        if (*effect) snprintf(out, size, "%s (%s)", base, effect);
        else snprintf(out, size, "%s", base);
    }

    std::string ArmorEffectLabel(const std::string& value)
    {
        if (!CompendiumText::IsRussian())
            return value;
        static const struct { const char* en; const char* ru; } names[] = {
#include "ArmorEffectLabels.inc"
        };
        const auto separator = value.find(" / ");
        if (separator != std::string::npos)
            return ArmorEffectLabel(value.substr(0, separator)) + " / " + ArmorEffectLabel(value.substr(separator + 3));
        for (const auto& n : names)
            if (value == n.en)
                return n.ru;
        return value;
    }


    std::string NewDishCount(int count)
    {
        return std::to_string(count) +
               (IsRussian() ? RussianPlural(count, T(Msg::NewDishOne), T(Msg::NewDishesFew), T(Msg::NewDishesMany))
                            : T(Msg::NewDishCount));
    }

    std::string SalePortions(int count, const std::string& value)
    {
        return LanguageCatalog::Plural(Localization::ActiveLanguage(), "compendium.sellPortions", count, {{"value", value}});
    }

    std::string SaleTotalWithWallet(const std::string& total, const std::string& wallet)
    {
        return IsRussian() ? T(Msg::SaleTotalPrefix) + total : total + T(Msg::SaleTotalConnector) + wallet;
    }

    std::string CookedPortions(int count)
    {
        return LanguageCatalog::Plural(Localization::ActiveLanguage(), "compendium.cookedPortions", count);
    }

    std::string CookingCapacity(int count)
    {
        return LanguageCatalog::Format(Localization::ActiveLanguage(), "compendium.cookingCapacity", {{"count", Number(count)}});
    }

    void Capitalize(std::string& text)
    {
        if (!text.empty())
            UppercaseAt(text, 0);
    }
}
