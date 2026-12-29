#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

#include "ObjectTypes.h"

namespace ManualProgress
{
    struct Context
    {
        uint64_t profileId1 = 0;
        uint64_t profileId2 = 0;
        bool masterMode = false;
    };

    struct Entry
    {
        Context context;
        Data::ObjectType type = Data::ObjectType::Korok;
        uint32_t completionHash = 0;
    };

    struct State
    {
        std::vector<Entry> entries;
        bool dirty = false;
    };

    enum class LoadResult
    {
        Current,
        Invalid,
        FutureVersion,
        Missing,
        IOError
    };

    LoadResult Load(std::istream& input);
    LoadResult LoadFile(const std::string& directory = "sdmc:/switch/botw-unexplored");
    bool Save(std::ostream& output);
    void Clear();
    bool MarkFound(const Context& context, Data::ObjectType type, uint32_t completionHash);
    bool IsMarkedFound(const Context& context, Data::ObjectType type, uint32_t completionHash);
    bool ConfirmFromSave(const Context& context, Data::ObjectType type, uint32_t completionHash);
    bool IsDirty();
    bool CanPersist();
    bool Flush(const std::string& directory = "sdmc:/switch/botw-unexplored");
    const std::string& LastMessage();
    State CaptureState();
    void RestoreState(const State& state);
    const std::vector<Entry>& Entries();
}
