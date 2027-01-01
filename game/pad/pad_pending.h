#pragma once

// pad, native: what the pad module calls that has no native version yet.

#include <cstdint>

namespace detip::native::app {

// Me_24.ticks (0x82C34528): the game's tick count. Read inline. (As in avatar_pending.h.)
uint32_t appGetTickCount();

}  // namespace detip::native::app
