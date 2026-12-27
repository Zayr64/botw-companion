#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

#include "ManualProgress.h"

static std::string ReadFile(const std::string& path)
{
    std::ifstream input(path, std::ios::binary);
    assert(input.is_open());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

static void WriteFile(const std::string& path, const std::string& bytes)
{
    std::ofstream output(path, std::ios::binary);
    output << bytes;
    output.close();
    assert(output);
}

static void CheckFiles(const std::string& root)
{
    using namespace ManualProgress;
    const Context profile = {1, 2, false};
    const std::string directory = root + "/progress";
    const std::string path = directory + "/manual_progress.dat";
    const std::string temporary = path + ".tmp";
    const std::string backup = path + ".bak";

    Clear();
    assert(LoadFile(directory) == LoadResult::Missing);
    assert(Flush(directory) && LastMessage().empty());
    assert(!std::ifstream(path));
    assert(MarkFound(profile, Data::ObjectType::Korok, 100));
    assert(Flush(directory) && !IsDirty());
    const std::string original = ReadFile(path);
    assert(original == "BOTW_UNEXPLORED_MANUAL_PROGRESS\n1\n1 2 0 0 100\n");
    WriteFile(temporary, "interrupted write");
    Clear();
    assert(LoadFile(directory) == LoadResult::Current);
    assert(IsMarkedFound(profile, Data::ObjectType::Korok, 100));
    assert(Flush(directory) && LastMessage().empty());
    assert(ReadFile(temporary) == "interrupted write" && ReadFile(path) == original);

    assert(MarkFound(profile, Data::ObjectType::Shrine, 200));
    WriteFile(root + "/not-a-directory", "file");
    assert(!Flush(root + "/not-a-directory") && IsDirty());
    assert(LastMessage().find("prepare directory failed") != std::string::npos);
    assert(std::remove(temporary.c_str()) == 0);
#ifdef _WIN32
    assert(_mkdir(temporary.c_str()) == 0);
#else
    assert(mkdir(temporary.c_str(), 0700) == 0);
#endif
    WriteFile(temporary + "/keep", "fixture");
    assert(!Flush(directory) && IsDirty());
    assert(LastMessage().find("open temporary file failed") != std::string::npos);
    assert(ReadFile(path) == original);
    assert(std::remove((temporary + "/keep").c_str()) == 0);
#ifdef _WIN32
    assert(_rmdir(temporary.c_str()) == 0);
#else
    assert(std::remove(temporary.c_str()) == 0);
#endif
    assert(Flush(directory) && !IsDirty());
#ifdef _WIN32
    assert(LastMessage().find("saved via backup fallback") != std::string::npos);
    std::cout << LastMessage() << '\n';
#endif
    assert(ReadFile(path) != original && !std::ifstream(temporary) && !std::ifstream(backup));

    // Interruption after moving the previous primary out of the way.
    assert(std::rename(path.c_str(), backup.c_str()) == 0);
    WriteFile(temporary, "interrupted write");
    Clear();
    assert(LoadFile(directory) == LoadResult::Current);
    assert(LastMessage().find("recovered from backup") != std::string::npos);
    assert(IsMarkedFound(profile, Data::ObjectType::Korok, 100));
    assert(IsMarkedFound(profile, Data::ObjectType::Shrine, 200));
    assert(std::ifstream(path) && !std::ifstream(backup));

    // Interruption after installing the primary, before deleting the previous backup.
    WriteFile(backup, original);
    Clear();
    assert(LoadFile(directory) == LoadResult::Current);
    assert(IsMarkedFound(profile, Data::ObjectType::Shrine, 200));
    assert(!std::ifstream(backup));

    WriteFile(path, "");
    assert(LoadFile(directory) == LoadResult::Invalid);
    WriteFile(path, "BOTW_UNEXPLORED_MANUAL_PROGRESS\n1\nmalformed\n");
    assert(LoadFile(directory) == LoadResult::Invalid);
    WriteFile(path, "BOTW_UNEXPLORED_MANUAL_PROGRESS\n1\n");
    assert(LoadFile(directory) == LoadResult::Current && Entries().empty());
    const std::string future = "BOTW_UNEXPLORED_MANUAL_PROGRESS\n99\n";
    WriteFile(path, future);
    assert(LoadFile(directory) == LoadResult::FutureVersion && !CanPersist());
    assert(Flush(directory) && ReadFile(path) == future);
    assert(std::remove(path.c_str()) == 0);
    assert(std::remove(temporary.c_str()) == 0);
    assert(std::remove((root + "/not-a-directory").c_str()) == 0);
#ifdef _WIN32
    assert(_rmdir(directory.c_str()) == 0);
#else
    assert(std::remove(directory.c_str()) == 0);
#endif
    std::cout << "Manual progress file scenarios passed\n";
}

int main(int argc, char** argv)
{
    ManualProgress::Clear();
    ManualProgress::Context normal = {1, 2, false};
    ManualProgress::Context master = {1, 2, true};
    ManualProgress::Context otherProfile = {3, 4, false};
    ManualProgress::MarkFound(normal, Data::ObjectType::Korok, 100);
    ManualProgress::MarkFound(master, Data::ObjectType::Korok, 100);
    ManualProgress::MarkFound(otherProfile, Data::ObjectType::Shrine, 200);
    assert(ManualProgress::Entries().size() == 3);
    assert(ManualProgress::IsMarkedFound(normal, Data::ObjectType::Korok, 100));
    assert(!ManualProgress::IsMarkedFound(normal, Data::ObjectType::Shrine, 200));
    ManualProgress::ConfirmFromSave(normal, Data::ObjectType::Korok, 100);
    assert(!ManualProgress::IsMarkedFound(normal, Data::ObjectType::Korok, 100));
    assert(ManualProgress::IsMarkedFound(master, Data::ObjectType::Korok, 100));

    std::stringstream file;
    assert(ManualProgress::Save(file));
    ManualProgress::Clear();
    assert(ManualProgress::Load(file) == ManualProgress::LoadResult::Current);
    assert(ManualProgress::Entries().size() == 2);
    const size_t validEntryCount = ManualProgress::Entries().size();
    std::stringstream truncated("BOTW_UNEXPLORED_MANUAL_PROGRESS\n1\n1 2 0 0\n");
    assert(ManualProgress::Load(truncated) == ManualProgress::LoadResult::Invalid);
    assert(ManualProgress::Entries().size() == validEntryCount);
    std::stringstream garbage("BOTW_UNEXPLORED_MANUAL_PROGRESS\n1\n1 2 0 0 100 trailing\n");
    assert(ManualProgress::Load(garbage) == ManualProgress::LoadResult::Invalid);
    assert(ManualProgress::Entries().size() == validEntryCount);
    std::stringstream malformedMiddle("BOTW_UNEXPLORED_MANUAL_PROGRESS\n1\n1 2 0 0 100\ninvalid line\n3 4 1 1 200\n");
    assert(ManualProgress::Load(malformedMiddle) == ManualProgress::LoadResult::Invalid);
    assert(ManualProgress::Entries().size() == validEntryCount);
    std::stringstream invalid("BOTW_UNEXPLORED_MANUAL_PROGRESS\n99\n");
    assert(ManualProgress::Load(invalid) == ManualProgress::LoadResult::FutureVersion);
    assert(!ManualProgress::CanPersist());
    assert(!ManualProgress::MarkFound(normal, Data::ObjectType::Korok, 300));
    file.clear();
    file.seekg(0);
    assert(ManualProgress::Load(file) == ManualProgress::LoadResult::Current);
    assert(ManualProgress::CanPersist());

    // Without a mark on a chest the file is version 1, which every release reads. With one it is version 2,
    // which the releases from before the chests leave alone instead of calling it invalid.
    ManualProgress::Clear();
    ManualProgress::MarkFound(normal, Data::ObjectType::Molduga, 100);
    std::stringstream base;
    assert(ManualProgress::Save(base));
    assert(base.str() == "BOTW_UNEXPLORED_MANUAL_PROGRESS\n1\n1 2 0 6 100\n");
    assert(ManualProgress::MarkFound(normal, Data::ObjectType::SpecialChest, 500));
    std::stringstream withChest;
    assert(ManualProgress::Save(withChest));
    assert(withChest.str() == "BOTW_UNEXPLORED_MANUAL_PROGRESS\n2\n1 2 0 6 100\n1 2 0 8 500\n");
    ManualProgress::Clear();
    assert(ManualProgress::Load(withChest) == ManualProgress::LoadResult::Current);
    assert(ManualProgress::Entries().size() == 2);
    assert(ManualProgress::IsMarkedFound(normal, Data::ObjectType::SpecialChest, 500));
    assert(!ManualProgress::IsMarkedFound(normal, Data::ObjectType::Chest, 500));
    // The save confirms the chest: the mark goes, and the file is version 1 again.
    assert(ManualProgress::ConfirmFromSave(normal, Data::ObjectType::SpecialChest, 500));
    std::stringstream again;
    assert(ManualProgress::Save(again));
    assert(again.str() == base.str());
    // A mark on a wall makes it version 3, which the releases from before the walls leave alone.
    assert(ManualProgress::MarkFound(normal, Data::ObjectType::BreakableWall, 700));
    std::stringstream withWall;
    assert(ManualProgress::Save(withWall));
    assert(withWall.str() == "BOTW_UNEXPLORED_MANUAL_PROGRESS\n3\n1 2 0 6 100\n1 2 0 9 700\n");
    ManualProgress::Clear();
    assert(ManualProgress::Load(withWall) == ManualProgress::LoadResult::Current);
    assert(ManualProgress::IsMarkedFound(normal, Data::ObjectType::BreakableWall, 700));
    // And one on an enemy camp, version 4.
    assert(ManualProgress::MarkFound(normal, Data::ObjectType::EnemyCamp, 900));
    std::stringstream withCamp;
    assert(ManualProgress::Save(withCamp));
    assert(withCamp.str() == "BOTW_UNEXPLORED_MANUAL_PROGRESS\n4\n1 2 0 6 100\n1 2 0 9 700\n1 2 0 13 900\n");
    ManualProgress::Clear();
    assert(ManualProgress::Load(withCamp) == ManualProgress::LoadResult::Current);
    assert(ManualProgress::IsMarkedFound(normal, Data::ObjectType::EnemyCamp, 900));
    std::stringstream five("BOTW_UNEXPLORED_MANUAL_PROGRESS\n5\n");
    assert(ManualProgress::Load(five) == ManualProgress::LoadResult::FutureVersion);
    std::stringstream reload(base.str());
    assert(ManualProgress::Load(reload) == ManualProgress::LoadResult::Current && ManualProgress::CanPersist());
    std::stringstream zero("BOTW_UNEXPLORED_MANUAL_PROGRESS\n0\n");
    assert(ManualProgress::Load(zero) == ManualProgress::LoadResult::Invalid);
    if (argc == 2)
        CheckFiles(argv[1]);
}
