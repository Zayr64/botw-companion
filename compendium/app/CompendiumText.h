#pragma once

#include <cstddef>
#include <cstdint>
#include "Localization.h"

namespace Compendium
{
    class CookData;
    struct CookResult;
}

namespace CompendiumText
{
    enum class Msg
    {
#define COMPENDIUM_KEY(id, key) id,
#include "CompendiumMessageKeys.inc"
#undef COMPENDIUM_KEY
        Count
    };

    inline bool IsRussian()
    {
        return Localization::IsRussian();
    }

    const char* T(Msg message);

    std::string Number(int32_t value);
    std::string Decimal(std::string value);
    std::string Hearts(int32_t quarters);
    std::string HeartCount(int32_t quarters, bool yellow = false);
    std::string Wheels(int32_t units, int perWheel);
    std::string NewDishCount(int count);
    std::string SalePortions(int count, const std::string& value);
    std::string SaleTotalWithWallet(const std::string& total, const std::string& wallet);
    std::string CookedPortions(int count);
    std::string CookingCapacity(int count);
    void Capitalize(std::string& text);
    void DisplayDishName(const Compendium::CookData& data, const Compendium::CookResult& result,
                         char* out, std::size_t size);
    std::string ArmorEffectLabel(const std::string& value);
}
