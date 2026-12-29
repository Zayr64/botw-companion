#pragma once

#include <cstdint>

// ZL and ZR held together start a shortcut (the language menu, or the console's own overlay menu), so the second of them
// is not a press of its own: ZR alone shows the Hero's Path on the map, and each changes the group on a tab.
namespace ButtonPair
{
    inline uint64_t Presses(uint64_t down, uint64_t held, uint64_t pair)
    {
        return (held & pair) == pair ? down & ~pair : down;
    }
}
