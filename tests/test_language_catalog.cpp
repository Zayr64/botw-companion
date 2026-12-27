#include "LanguageCatalog.h"

#include <cassert>
#include <limits>
#include <string>

int main()
{
    using namespace LanguageCatalog;

    const Locale ru = Find("ru-RU");
    assert(Count() >= 2 && ru != Unknown && ru != English);
    assert(Find("EN_us") == English && Find("unknown") == Unknown);
    assert(std::string(Info(ru).gameSuffix) == "ru");
    assert(Integer(English, -1234567) == "-1,234,567");
    assert(Integer(ru, 1234567) == "1 234 567");
    assert(Integer(ru, std::numeric_limits<std::int64_t>::min()) == "-9 223 372 036 854 775 808");
    assert(Decimal(ru, "12.5") == "12,5");
    assert(Decimal(English, "12.5") == "12.5");
    assert(Format(ru, "map.fairyOffering", {{"amount", Integer(ru, 1000)}}) ==
           "Подношение — 1 000 рупий.");
    assert(Format(English, "map.fairyOffering", {{"amount", Integer(English, 1000)}}) ==
           "Offering — 1,000 rupees.");
    assert(Plural(English, "compendium.cookedPortions", 1) == "Cooked, 1 pot");
    assert(Plural(English, "compendium.cookedPortions", 2) == "Cooked, 2 pots");
    assert(Plural(ru, "compendium.cookedPortions", 0) == "Готовка, 0 порций");
    assert(Plural(ru, "compendium.cookedPortions", 21) == "Готовка, 21 порция");
    assert(Plural(ru, "compendium.cookedPortions", 22) == "Готовка, 22 порции");
    assert(Plural(ru, "compendium.cookedPortions", 12) == "Готовка, 12 порций");
}
