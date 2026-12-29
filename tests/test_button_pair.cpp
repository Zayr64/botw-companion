// ZL and ZR held together are one shortcut, not two presses.
#include "ButtonPair.h"

#include <cassert>

int main()
{
    const uint64_t zl = 1u << 8, zr = 1u << 9, y = 1u << 3, pair = zl | zr;
    assert(ButtonPair::Presses(zr, zr, pair) == zr);             // alone: its own press
    assert(ButtonPair::Presses(zl, zl, pair) == zl);
    assert(ButtonPair::Presses(zr, pair, pair) == 0);            // the second of the two
    assert(ButtonPair::Presses(pair, pair, pair) == 0);          // both in the same frame
    assert(ButtonPair::Presses(y, pair | y, pair) == y);         // what is pressed with them stays
    assert(ButtonPair::Presses(zr | y, zr | y, pair) == (zr | y));
}
