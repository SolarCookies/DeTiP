#pragma once

// cursor_tool_fertiliser, native (stage 2): the structures of the fertiliser tool (stage 1
// game/cursor/cursor_tool/cursor_tool_fertiliser.cpp): the tool, the record of its instance parameters and the data a
// shop or a fertiliser pile opens it with.
//
// Stage 1 reaches these by offset only; the names are proposed from what the code does with each field. Every guest
// address is a Ptr, so in 32 bit pointer mode the layout is the retail one (checked at the end).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_tool_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::cursor {

// cursorToolFertiliser_s: the tool, then the scale the fertiliser is shown at and whether it is used in one shot from a
// pile (108 bytes on the guest).
struct cursorToolFertiliser_s {
  cursorTool_s tool;         // +0x00
  uint8_t unknown_5C[8];     // +0x5C
  float scale;               // +0x64
  int32_t oneShot;           // +0x68
};

// The fertiliser tool's instance parameters (the asset cursorToolInit opens by the tool's level): the tool's skin and
// the fertiliser's scale (the json's skin and scale).
struct cursorToolFertiliserInstParamsRecord_s : cursorToolInstParamsRecord_s {
  float scale;
};

// What the fertiliser tool is opened with (16 bytes on the guest): the price, the player who buys it and the shop that
// sells it, and whether it is used in one shot (a fertiliser pile picked up). The slot machine fills the same layout
// as cursorToolFertiliserParams_s in its pending header.
struct cursorToolFertiliserData_s {
  int32_t price;                     // +0x00
  Ptr<player::playerInst_s> player;  // +0x04
  Ptr<void> owner;                   // +0x08
  uint32_t oneShot;                  // +0x0C
};

// The fertiliser tool of a cursor tool (a tool whose functions are the fertiliser's).
inline cursorToolFertiliser_s* FertiliserToolOf(cursorTool_s* tool) {
  return reinterpret_cast<cursorToolFertiliser_s*>(tool);
}


#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolFertiliser_s) == 108 && offsetof(cursorToolFertiliser_s, scale) == 100 && offsetof(cursorToolFertiliser_s, oneShot) == 104);
static_assert(sizeof(cursorToolFertiliserData_s) == 16 && offsetof(cursorToolFertiliserData_s, oneShot) == 12);
#endif

}  // namespace detip::native::cursor
