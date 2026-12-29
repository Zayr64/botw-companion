// The texts made of parts: in English as they were before the catalog, and in Russian.
#include "CompendiumText.h"
#include "Localization.h"
#include "LocalizedMap.h"
#include "ShrineTexts.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>

using CompendiumText::Msg;
using CompendiumText::T;
using Localization::Format;
using Localization::Text;

int main()
{
    const auto ru = LanguageCatalog::Find("ru");

    Localization::Initialize(LanguageCatalog::English);
    assert(Localization::Get(Text::RedHinox) == "Red Hinox" && Localization::Get(Text::GoldLynel) == "Golden Lynel");
    assert(std::string(T(Msg::MapTab)) == "Map" && std::string(T(Msg::ArmorTab)) == "Armor");
    assert(CompendiumText::Number(-1234567) == "-1,234,567");
    assert(CompendiumText::HeartCount(12) == "3 hearts" && CompendiumText::HeartCount(4) == "1 heart");
    assert(CompendiumText::HeartCount(5) == "1.25 hearts" && CompendiumText::HeartCount(8, true) == "2 yellow hearts");
    assert(CompendiumText::Wheels(1500, 1000) == "1.5");
    assert(CompendiumText::NewDishCount(1) == "1 to cook" && CompendiumText::NewDishCount(7) == "7 to cook");
    assert(CompendiumText::SalePortions(3, "1,500") == "3 pots, 1,500 in all");
    assert(CompendiumText::SaleTotalWithWallet("2,000", "500") == "2,000 with your 500");
    assert(CompendiumText::CookedPortions(12) == "Cooked, 12 pots" && CompendiumText::CookingCapacity(4) == "4 at a time");
    assert(Format("compendium.cheapestHeal", {{"target", "5"}, {"total", "13"}}) == "CHEAPEST TO HEAL 5 OF 13 HEARTS");
    assert(Format("compendium.maxHeal", {{"target", "5"}}) == "NOTHING HEALS 5 HEARTS: THE MOST");
    assert(Format("compendium.cheapestStamina", {{"target", "1.5"}}) == "CHEAPEST TO REFILL YOUR 1.5 WHEELS");
    assert(Format("compendium.maxStamina", {{"target", "1.5"}}) == "NOTHING REFILLS 1.5 WHEELS: THE MOST");
    assert(Format("compendium.dishProgress", {{"current", "9"}, {"total", "90"}}) == "Made: 9 of 90 dishes");
    assert(Format("compendium.dishPage", {{"current", "1"}, {"total", "2"}}) == "   page 1 of 2");
    assert(Format("compendium.dishVariant", {{"current", "1"}, {"total", "2"}}) == "   1 of 2");
    assert(Format("compendium.pointsEnemies", {{"current", "1"}, {"total", "2"}}) == "Points, 1 of 2 enemies");
    assert(Format("map.areaProgress", {{"current", "1"}, {"total", "2"}}) == "Area 1 of 2");
    assert(Format("map.materialAreaMissing", {{"current", "1"}, {"total", "2"}}) == "1 of 2 missing materials");
    assert(Format("map.nearestPlaceProgress", {{"current", "1"}, {"total", "2"}, {"distance", "50 m"}}) == "Nearest 1 of 2  50 m");
    assert(Format("map.bossLevelRequirement", {{"level", "5"}}) == "appears after enemy level 5");
    assert(LocalizedMap::ArmorSource("Chest \xC2\xB7 Somewhere") == "Chest \xC2\xB7 Somewhere");

    Localization::Initialize(ru);
    assert(std::string(T(Msg::ArmorTab)) == "Броня");
    assert(CompendiumText::Number(1234567) == "1 234 567" && CompendiumText::Hearts(5) == "1,25");
    assert(CompendiumText::HeartCount(12) == "3 сердца" && CompendiumText::HeartCount(20) == "5 сердец");
    std::string label = "выход";
    CompendiumText::Capitalize(label);
    assert(label == "Выход");
    assert(CompendiumText::ArmorEffectLabel("Cold resistance") != "Cold resistance");
    // What has no translation stays in English: a place, a name not in shrines.txt
    assert(std::string(LocalizedMap::MaterialSource("Shops")) != "Shops");
    assert(std::string(LocalizedMap::MaterialSource("Not a source")) == "Not a source");
    const std::string source = LocalizedMap::ArmorSource("Chest \xC2\xB7 Somewhere");
    assert(source.compare(0, 5, "Chest") != 0 && source.find("Somewhere") != std::string::npos);
    const std::string english = "English name";
    assert(LocalizedMap::Shrine(1, english) == english);
    const std::string path = "/tmp/botw-shrines.ru.txt";
    std::ofstream(path) << "# BOTW_COMPANION_SHRINES 1\n00000001\tИмя\t\nEND 2\n";
    assert(ShrineTexts::Load(path) && LocalizedMap::Shrine(1, english) == "Имя");
    std::remove(path.c_str());
}
