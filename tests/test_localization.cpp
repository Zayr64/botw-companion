#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <unistd.h>

#include "Localization.h"

int main()
{
    for (int value = 0; value < static_cast<int>(Data::ObjectType::Count); ++value)
        assert(!Localization::GetObjectTypeName(static_cast<Data::ObjectType>(value)).empty());
    assert(Localization::GetObjectTypeName(Data::ObjectType::DLCShrine) !=
           Localization::GetObjectTypeName(Data::ObjectType::Shrine));
    assert(Localization::GetObjectTypeName(Data::ObjectType::Count) ==
           Localization::Get(Localization::Text::ObjectInfo));
    assert(!Localization::Get(Localization::Text::Exit).empty());

    char work[] = "/tmp/botw-language-XXXXXX";
    assert(mkdtemp(work));
    const std::string folder = work;
    const auto preference = folder + "/language.txt";
    const auto legacy = folder + "/quests.txt";
    const auto ruFile = folder + "/quests.ru.txt";
    const auto enFile = folder + "/quests.en.txt";
    const auto ru = LanguageCatalog::Find("ru");
    const auto en = LanguageCatalog::English;
    Localization::Initialize(ru, preference);
    assert(Localization::IsRussian());
    assert(Localization::Get(Localization::Text::Exit) == "Выход");
    assert(Localization::ExpectedResourcePath(legacy) == ruFile);
    assert(Localization::ResourcePath(legacy).empty());
    std::ofstream(ruFile) << "# BOTW_UNEXPLORED_QUESTS 3\nEND 1\n";
    assert(Localization::ResourcePath(legacy) == ruFile);
    std::ofstream(ruFile) << "# BOTW_UNEXPLORED_QUESTS 3\nEND 2\n";
    assert(Localization::ResourcePath(legacy).empty());
    assert(Localization::SavePreference(en, preference));
    assert(Localization::IsRussian());
    Localization::Initialize(ru, preference);
    assert(Localization::ActiveLanguage() == en);
    assert(Localization::ResourcePath(legacy) == legacy);
    std::ofstream(enFile) << "# BOTW_UNEXPLORED_QUESTS 3\nEND 1\n";
    assert(Localization::ResourcePath(legacy) == enFile);
    assert(Localization::SavePreference(Localization::System, preference));
    Localization::Initialize(ru, preference);
    assert(Localization::IsRussian());

    std::remove(preference.c_str());
    std::remove(ruFile.c_str());
    std::remove(enFile.c_str());
    assert(rmdir(folder.c_str()) == 0);
}
