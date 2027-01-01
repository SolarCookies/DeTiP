#pragma once

// cursor_tool_trickstick, native (stage 2): the structure of the trick stick tool (stage 1
// game/cursor/cursor_tool/cursor_tool_trickstick.cpp). In 32 bit pointer mode the layout is the retail one (checked at
// the end).

#include <cstdint>

#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// cursorToolTrickStick_s: the tool, then eight bytes no code reaches (100 bytes on the guest).
struct cursorToolTrickStick_s {
  cursorTool_s tool;         // +0x00
  uint8_t unknown_5C[8];     // +0x5C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolTrickStick_s) == 100);
#endif

}  // namespace detip::native::cursor
