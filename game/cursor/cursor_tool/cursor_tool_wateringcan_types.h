#pragma once

// cursor_tool_wateringcan, native (stage 2): the structures of the watering can tool (stage 1
// game/cursor/cursor_tool/cursor_tool_wateringcan.cpp): the tool, the records of its class and instance parameters and
// the part of the can's stats it reads.
//
// Stage 1 reaches these by offset only; the names are proposed from what the code does with each field. In 32 bit
// pointer mode the layout is the retail one (checked at the end).

#include <cstddef>
#include <cstdint>

#include "game/cursor/cursor_tool_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// cursorToolWateringCan_s: the tool, then whether the can has finished (its finished callback acts only then) and the
// scale it is shown at (104 bytes on the guest).
struct cursorToolWateringCan_s {
  cursorTool_s tool;         // +0x00
  int32_t finished;          // +0x5C
  uint8_t unknown_60[4];     // +0x60
  float scale;               // +0x64
};

// The watering can tool's class parameters (the asset cursorToolInit opens by the tool's type): the target mode, then
// what the can's refill rate is scaled by. A raw asset record, so it holds no pointers and is the same in both pointer
// modes.
struct cursorToolWateringCanClassParamsRecord_s : cursorToolClassParamsRecord_s {
  float refillRateScale;
};

// The watering can tool's instance parameters (the asset cursorToolInit opens by the tool's level): the tool's skin and
// the can's scale (the json's skin and scale).
struct cursorToolWateringCanInstParamsRecord_s : cursorToolInstParamsRecord_s {
  float scale;
};

// The watering can tool of a cursor tool (a tool whose functions are the can's).
inline cursorToolWateringCan_s* WateringCanToolOf(cursorTool_s* tool) {
  return reinterpret_cast<cursorToolWateringCan_s*>(tool);
}


#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolWateringCan_s) == 104 && offsetof(cursorToolWateringCan_s, finished) == 92 && offsetof(cursorToolWateringCan_s, scale) == 100);
#endif

}  // namespace detip::native::cursor
