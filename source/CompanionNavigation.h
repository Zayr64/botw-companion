#pragma once

#include <array>

namespace CompanionNavigation
{
    // Keep these IDs stable for saved settings and map trips.
    enum Tab { Map, Dishes, Armor, Reserve, Sell, Experience, Weapons, Wildlife, Treasure, Memories, Npcs };

    struct Group
    {
        std::array<int, 3> tabs;
        int count;
    };

    constexpr Group Groups[] = {
        {{Map}, 1},
        {{Dishes, Reserve, Sell}, 3},
        {{Armor, Weapons}, 2},
        {{Wildlife, Treasure, Npcs}, 3},
        {{Experience, Memories}, 2},
    };
    constexpr int GroupCount = sizeof(Groups) / sizeof(*Groups);
    using LastTabs = std::array<int, GroupCount>;
    constexpr LastTabs DefaultTabs = {Map, Dishes, Armor, Wildlife, Experience};

    constexpr int TabIndex(int group, int tab)
    {
        for (int i = 0; i < Groups[group].count; ++i)
            if (Groups[group].tabs[i] == tab)
                return i;
        return -1;
    }

    constexpr int GroupForTab(int tab)
    {
        for (int i = 0; i < GroupCount; ++i)
            if (TabIndex(i, tab) >= 0)
                return i;
        return 0;
    }

    constexpr int MoveGroup(int tab, int step, const LastTabs& last)
    {
        return last[(GroupForTab(tab) + step + GroupCount) % GroupCount];
    }

    constexpr int NextTab(int tab)
    {
        const int group = GroupForTab(tab);
        return Groups[group].tabs[(TabIndex(group, tab) + 1) % Groups[group].count];
    }

    inline void Remember(int tab, LastTabs& last)
    {
        last[GroupForTab(tab)] = tab;
    }
}
