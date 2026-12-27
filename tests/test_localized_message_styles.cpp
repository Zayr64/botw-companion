#include "CompendiumText.h"
#include "Localization.h"

#include <cassert>
#include <string>

int main()
{
    using Localization::Language;
    using Localization::Text;
    using CompendiumText::Msg;

    constexpr struct { Text alias; Text base; } aliases[] = {
        {Text::HintExit, Text::Exit},
        {Text::HintLegend, Text::Legend},
        {Text::HintNearestMissing, Text::NextMissing},
        {Text::RedHinox, Text::Hinox},
        {Text::StalnoxAllDay, Text::Stalnox},
        {Text::RedLynel, Text::Lynel},
    };
    constexpr struct { Msg label; const char* english; const char* russian; } styles[] = {
        {Msg::NavigationArmor, "Armor", "Броня"},
        {Msg::BEST, "BEST", "ЛУЧШЕЕ"},
        {Msg::HEARTS, " HEARTS", " СЕРДЕЦ"},
        {Msg::NotCounted, "  not counted", "  не учтено"},
        {Msg::OF, " OF ", " ИЗ "},
        {Msg::Of3, "of ", "из "},
        {Msg::TabHint, "Tab", "Вкладка"},
        {Msg::WHEELS, " WHEELS", " КРУГ. ВЫНОСЛИВОСТИ"},
        {Msg::Quests, "Quests  ", "Задания  "},
    };
    constexpr struct { Text map; Msg compendium; const char* mapEn; const char* mapRu;
                       const char* compendiumEn; const char* compendiumRu; } sharedStyles[] = {
        {Text::Exit, Msg::Exit, "Exit", "Выход", "exit", "выход"},
        {Text::Materials, Msg::Materials, "Materials", "Материалы", "materials", "материалы"},
        {Text::HintMove, Msg::Move, "Move", "Перемещение", "move", "перемещение"},
        {Text::Of, Msg::Of, "of", "из", " of ", " из "},
        {Text::Quests, Msg::QuestsLabel, "Quests", "Задания", "quests", "задания"},
        {Text::HintType, Msg::Type, "Type", "Тип", "type", "тип"},
    };
    const auto russian = LanguageCatalog::Find("ru");
    for (const Language language : {LanguageCatalog::English, russian})
    {
        Localization::Initialize(language, "absent-language.txt");
        for (const auto& test : aliases)
            assert(&Localization::Get(test.alias) == &Localization::Get(test.base));
        for (const auto& test : styles)
            assert(std::string(CompendiumText::T(test.label)) ==
                   (language == russian ? test.russian : test.english));
        for (const auto& test : sharedStyles)
        {
            assert(Localization::Get(test.map) ==
                   (language == russian ? test.mapRu : test.mapEn));
            assert(std::string(CompendiumText::T(test.compendium)) ==
                   (language == russian ? test.compendiumRu : test.compendiumEn));
        }
    }
}
