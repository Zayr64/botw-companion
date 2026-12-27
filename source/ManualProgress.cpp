#if defined(__CYGWIN__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "ManualProgress.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace
{
    const char* Header = "BOTW_UNEXPLORED_MANUAL_PROGRESS";
    // Version 1 holds marks on the object types up to Molduga. A release from before the chests calls a file
    // with a mark on a chest invalid, so such a file is written as version 2, which it leaves untouched; and
    // one from before the walls does the same to version 3, and one from before the enemy camps to version 4.
    // The file is written with the lowest version that holds its marks, so that the releases that understand
    // all of them keep reading it.
    const int Version = 4;
    const int BaseVersion = 1;

    int VersionOf(Data::ObjectType type)
    {
        if (type >= Data::ObjectType::EnemyCamp) return 4;
        if (type >= Data::ObjectType::BreakableWall) return 3;
        if (type >= Data::ObjectType::Chest) return 2;
        return BaseVersion;
    }
    std::vector<ManualProgress::Entry> entries;
    bool dirty = false;
    bool preserveFile = false;
    std::string lastMessage;

    std::string Failure(const char* stage, const std::string& path, int code)
    {
        if (code == 0)
            code = EIO;
        return std::string(stage) + " failed [" + path + "]: errno=" + std::to_string(code) +
            " (" + std::strerror(code) + ")";
    }

    int EnsureDirectory(const std::string& path)
    {
        struct stat info;
        if (stat(path.c_str(), &info) == 0)
            return (info.st_mode & S_IFMT) == S_IFDIR ? 0 : ENOTDIR;
        if (errno != ENOENT)
            return errno;
#ifdef _WIN32
        const int result = _mkdir(path.c_str());
#else
        const int result = mkdir(path.c_str(), 0777);
#endif
        if (result == 0)
            return 0;
        if (errno != EEXIST)
            return errno;
        if (stat(path.c_str(), &info) != 0)
            return errno;
        return (info.st_mode & S_IFMT) == S_IFDIR ? 0 : ENOTDIR;
    }

    bool FailWrite(const char* stage, const std::string& path, int code)
    {
        lastMessage = "Manual progress write: " + Failure(stage, path, code);
        return false;
    }

    bool WriteTemporary(const std::string& path)
    {
        std::ostringstream data;
        if (!ManualProgress::Save(data))
            return FailWrite("serialize", path, EIO);
        const std::string bytes = data.str();
        errno = 0;
        std::FILE* file = std::fopen(path.c_str(), "wb");
        if (file == nullptr)
            return FailWrite("open temporary file", path, errno);

        const char* stage = nullptr;
        if (std::fwrite(bytes.data(), 1, bytes.size(), file) != bytes.size())
            stage = "write temporary file";
        else if (std::fflush(file) != 0)
            stage = "flush temporary file";
#ifdef _WIN32
        else if (_commit(_fileno(file)) != 0)
#else
        else if (fsync(fileno(file)) != 0)
#endif
            stage = "sync temporary file";

        const int operationError = errno;
        const int closeResult = std::fclose(file);
        if (stage != nullptr)
            return FailWrite(stage, path, operationError);
        if (closeResult != 0)
            return FailWrite("close temporary file", path, errno);
        return true;
    }

    void RemoveTemporary(const std::string& path)
    {
        // unlink also leaves a directory at this path alone.
#ifdef _WIN32
        const int result = _unlink(path.c_str());
#else
        const int result = unlink(path.c_str());
#endif
        if (result != 0 && errno != ENOENT)
            lastMessage += "; " + Failure("remove temporary file", path, errno);
    }

    bool ReplaceFile(const std::string& path, const std::string& temporary)
    {
        if (std::rename(temporary.c_str(), path.c_str()) == 0)
        {
            lastMessage = "Manual progress saved [" + path + "]";
            return true;
        }
        const int replaceError = errno;
        if (replaceError != EEXIST)
            return FailWrite("replace file", path, replaceError);

        // libnx/FAT and the Windows CRT can reject a rename over an existing file.
        // After the first rename, either the new primary is installed or the old file remains in .bak.
        struct stat info;
        if (stat(path.c_str(), &info) != 0)
            return FailWrite("inspect existing file", path, errno);
        if ((info.st_mode & S_IFMT) != S_IFREG)
            return FailWrite("inspect existing file", path, EINVAL);
        const std::string backup = path + ".bak";
        if (stat(backup.c_str(), &info) == 0)
            return FailWrite("backup already exists", backup, EEXIST);
        if (errno != ENOENT)
            return FailWrite("inspect backup", backup, errno);
        if (std::rename(path.c_str(), backup.c_str()) != 0)
            return FailWrite("move existing file to backup", backup, errno);
        if (std::rename(temporary.c_str(), path.c_str()) != 0)
        {
            FailWrite("install temporary file after backup", path, errno);
            if (std::rename(backup.c_str(), path.c_str()) != 0)
                lastMessage += "; " + Failure("restore backup", backup, errno);
            else
                lastMessage += "; previous file restored";
            return false;
        }
        lastMessage = "Manual progress saved via backup fallback [" + path + "]: initial rename errno=" +
            std::to_string(replaceError);
        if (std::remove(backup.c_str()) != 0)
            lastMessage += "; " + Failure("remove backup", backup, errno);
        return true;
    }

    bool SameKey(const ManualProgress::Entry& entry, const ManualProgress::Context& context,
                 Data::ObjectType type, uint32_t hash)
    {
        return entry.context.profileId1 == context.profileId1 && entry.context.profileId2 == context.profileId2 &&
               entry.context.masterMode == context.masterMode && entry.type == type && entry.completionHash == hash;
    }

    bool ParseVersion(const std::string& line, int& version)
    {
        std::istringstream parser(line);
        return static_cast<bool>(parser >> version) && (parser >> std::ws).eof();
    }

    bool ParseEntry(const std::string& line, ManualProgress::Entry& entry)
    {
        std::istringstream parser(line);
        int master = 0;
        int type = 0;
        if (!(parser >> entry.context.profileId1 >> entry.context.profileId2 >> master >> type >> entry.completionHash) ||
            !(parser >> std::ws).eof() || (master != 0 && master != 1) ||
            type < 0 || type >= static_cast<int>(Data::ObjectType::Count))
            return false;
        entry.context.masterMode = master != 0;
        entry.type = static_cast<Data::ObjectType>(type);
        return true;
    }

    void RemoveCarriageReturn(std::string& line)
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
    }
}

ManualProgress::LoadResult ManualProgress::Load(std::istream& input)
{
    std::string header;
    if (!std::getline(input, header))
        return LoadResult::Invalid;
    RemoveCarriageReturn(header);
    if (header != Header)
        return LoadResult::Invalid;

    std::string versionLine;
    int version = 0;
    if (!std::getline(input, versionLine))
        return LoadResult::Invalid;
    RemoveCarriageReturn(versionLine);
    if (!ParseVersion(versionLine, version))
        return LoadResult::Invalid;
    if (version > Version)
    {
        preserveFile = true;
        return LoadResult::FutureVersion;
    }
    if (version < BaseVersion)
        return LoadResult::Invalid;

    std::vector<Entry> parsedEntries;
    std::string line;
    while (std::getline(input, line))
    {
        RemoveCarriageReturn(line);
        Entry entry;
        if (!ParseEntry(line, entry))
            return LoadResult::Invalid;
        if (std::find_if(parsedEntries.begin(), parsedEntries.end(), [&](const Entry& existing)
        {
            return SameKey(existing, entry.context, entry.type, entry.completionHash);
        }) == parsedEntries.end())
            parsedEntries.push_back(entry);
    }
    if (input.bad() || !input.eof())
        return LoadResult::Invalid;

    entries = std::move(parsedEntries);
    dirty = false;
    preserveFile = false;
    return LoadResult::Current;
}

ManualProgress::LoadResult ManualProgress::LoadFile(const std::string& directory)
{
    lastMessage.clear();
    const std::string path = directory + "/manual_progress.dat";
    const std::string backup = path + ".bak";
    const int directoryError = EnsureDirectory(directory);
    if (directoryError != 0)
    {
        preserveFile = true;
        lastMessage = "Manual progress read: " + Failure("prepare directory", directory, directoryError);
        return LoadResult::IOError;
    }

    for (const std::string* candidate : {&path, &backup})
    {
        errno = 0;
        std::ifstream input(*candidate, std::ios::binary);
        if (!input.is_open())
        {
            if (errno == ENOENT)
                continue;
            preserveFile = true;
            lastMessage = "Manual progress read: " + Failure("open file", *candidate, errno);
            return LoadResult::IOError;
        }

        errno = 0;
        const LoadResult result = Load(input);
        const int readError = input.bad() ? (errno != 0 ? errno : EIO) : 0;
        input.clear();
        errno = 0;
        input.close();
        if (readError != 0 || !input)
        {
            preserveFile = true;
            lastMessage = "Manual progress read: " +
                Failure(readError != 0 ? "read file" : "close file", *candidate, readError != 0 ? readError : errno);
            return LoadResult::IOError;
        }
        if (result == LoadResult::FutureVersion || result == LoadResult::Invalid)
        {
            lastMessage = std::string("Manual progress read: ") +
                (result == LoadResult::FutureVersion ? "unsupported future version [" : "invalid file [") +
                *candidate + "]";
            return result;
        }
        if (candidate == &backup)
        {
            if (std::rename(backup.c_str(), path.c_str()) != 0)
                lastMessage = "Manual progress loaded from backup; " + Failure("restore file", path, errno);
            else
                lastMessage = "Manual progress recovered from backup [" + path + "]";
        }
        else
        {
            lastMessage = "Manual progress loaded [" + path + "]";
            struct stat info;
            if (stat(backup.c_str(), &info) == 0 && (info.st_mode & S_IFMT) == S_IFREG &&
                std::remove(backup.c_str()) != 0)
                lastMessage += "; " + Failure("remove stale backup", backup, errno);
        }
        return result;
    }
    lastMessage = "Manual progress read: file absent [" + path + "]";
    return LoadResult::Missing;
}

bool ManualProgress::Save(std::ostream& output)
{
    int version = BaseVersion;
    for (const Entry& entry : entries)
        version = std::max(version, VersionOf(entry.type));
    output << Header << '\n' << version << '\n';
    for (const Entry& entry : entries)
        output << entry.context.profileId1 << ' ' << entry.context.profileId2 << ' '
               << static_cast<int>(entry.context.masterMode) << ' ' << static_cast<int>(entry.type) << ' '
               << entry.completionHash << '\n';
    return static_cast<bool>(output);
}

void ManualProgress::Clear()
{
    entries.clear();
    dirty = false;
}

bool ManualProgress::MarkFound(const Context& context, Data::ObjectType type, uint32_t completionHash)
{
    if (!CanPersist() || static_cast<int>(type) < 0 || type >= Data::ObjectType::Count || completionHash == 0 ||
        IsMarkedFound(context, type, completionHash))
        return false;
    Entry entry;
    entry.context = context;
    entry.type = type;
    entry.completionHash = completionHash;
    entries.push_back(entry);
    dirty = true;
    return true;
}

bool ManualProgress::IsMarkedFound(const Context& context, Data::ObjectType type, uint32_t completionHash)
{
    return std::find_if(entries.begin(), entries.end(), [&](const Entry& entry)
    {
        return SameKey(entry, context, type, completionHash);
    }) != entries.end();
}

bool ManualProgress::ConfirmFromSave(const Context& context, Data::ObjectType type, uint32_t completionHash)
{
    const size_t before = entries.size();
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const Entry& entry)
    {
        return SameKey(entry, context, type, completionHash);
    }), entries.end());
    const bool changed = entries.size() != before;
    dirty = dirty || changed;
    return changed;
}

bool ManualProgress::IsDirty()
{
    return dirty;
}

bool ManualProgress::CanPersist()
{
    return !preserveFile;
}

bool ManualProgress::Flush(const std::string& directory)
{
    lastMessage.clear();
    if (!dirty)
        return true;
    const std::string path = directory + "/manual_progress.dat";
    if (!CanPersist())
        return FailWrite("preserve existing file", path, EACCES);
    const int directoryError = EnsureDirectory(directory);
    if (directoryError != 0)
        return FailWrite("prepare directory", directory, directoryError);
    const std::string temporary = path + ".tmp";
    if (!WriteTemporary(temporary) || !ReplaceFile(path, temporary))
    {
        RemoveTemporary(temporary);
        return false;
    }
    dirty = false;
    return true;
}

const std::string& ManualProgress::LastMessage()
{
    return lastMessage;
}

ManualProgress::State ManualProgress::CaptureState()
{
    State state;
    state.entries = entries;
    state.dirty = dirty;
    return state;
}

void ManualProgress::RestoreState(const State& state)
{
    entries = state.entries;
    dirty = state.dirty;
}

const std::vector<ManualProgress::Entry>& ManualProgress::Entries()
{
    return entries;
}
