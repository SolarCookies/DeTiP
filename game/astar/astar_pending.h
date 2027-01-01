#pragma once

// astar, native: what the path finder uses that has no native version yet. Declared only.

#include <cstdint>

#include "lib/crt/crt.h"  // crt::qsort

namespace detip::native::astar {

// Me_24.ticks (the guest word at 0x82C34528): the game's tick counter, which the path search history records.
uint32_t GameTicks();

}  // namespace detip::native::astar
