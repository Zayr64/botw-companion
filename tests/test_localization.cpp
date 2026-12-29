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
    const auto quests = folder + "/quests.txt";
    const auto ruFile = folder + "/quests.ru.txt";
    const auto ru = LanguageCatalog::Find("ru");

    // The console's language; English for one without a catalog
    Localization::Initialize(LanguageCatalog::Find("pt-BR"));
    assert(Localization::ActiveLanguage() == LanguageCatalog::English);
    assert(Localization::Get(Localization::Text::Exit) == "Exit");
    Localization::Initialize(ru);
    assert(Localization::IsRussian());
    assert(Localization::Get(Localization::Text::Exit) == "Выход");

    // The names of the game: the Russian file when it is whole, else the English one
    assert(Localization::ResourcePath(quests) == quests);
    std::ofstream(ruFile) << "# BOTW_UNEXPLORED_QUESTS 3\nEND 1\n";
    assert(Localization::ResourcePath(quests) == ruFile);
    std::ofstream(ruFile) << "# BOTW_UNEXPLORED_QUESTS 3\nEND 2\n";
    assert(Localization::ResourcePath(quests) == quests);
    std::ofstream(ruFile) << "# BOTW_UNEXPLORED_QUESTS 3\nEND 1\n";
    Localization::Initialize(LanguageCatalog::English);
    assert(Localization::ResourcePath(quests) == quests);

    // Why the game could not be read
    assert(Localization::LiveError("no game is running") == "no game is running");
    Localization::Initialize(ru);
    assert(Localization::LiveError("no game is running") != "no game is running");
    assert(Localization::LiveError("").empty());

    // The language menu's choice: over the console's, until it goes back to it
    const auto choice = folder + "/language.txt";
    const auto en = LanguageCatalog::English;
    Localization::Initialize(en, choice);
    assert(Localization::Preference() == Localization::System && Localization::ActiveLanguage() == en);
    assert(Localization::SavePreference(ru, choice));
    assert(Localization::Preference() == ru && Localization::ActiveLanguage() == en); // for the next time
    Localization::Initialize(en, choice);
    assert(Localization::Preference() == ru && Localization::IsRussian());
    assert(Localization::SavePreference(en, choice)); // over a file that is there
    Localization::Initialize(ru, choice);
    assert(Localization::Preference() == en && Localization::ActiveLanguage() == en);
    assert(Localization::SavePreference(Localization::System, choice));
    Localization::Initialize(ru, choice);
    assert(Localization::Preference() == Localization::System && Localization::IsRussian());
    // The app closed between the two renames: the copy is read. A file that says nothing known: the console's
    std::ofstream(choice + ".bak") << "ru\n";
    std::remove(choice.c_str());
    Localization::Initialize(en, choice);
    assert(Localization::IsRussian());
    std::ofstream(choice) << "xx\n";
    Localization::Initialize(en, choice);
    assert(Localization::Preference() == Localization::System && Localization::ActiveLanguage() == en);
    assert(!Localization::SavePreference(ru, folder + "/missing/folder/language.txt"));
    assert(!Localization::SavePreference(ru, std::string()));
    assert(Localization::Preference() == Localization::System);

    std::remove(choice.c_str());
    std::remove((choice + ".bak").c_str());
    std::remove(ruFile.c_str());
    assert(rmdir(folder.c_str()) == 0);
}
