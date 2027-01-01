#pragma once

// cursor_tool_spade, native (stage 2): the structures of the spade tool (stage 1
// game/cursor/cursor_tool/cursor_tool_spade.cpp): the tool and the message about an avatar its handler reads.
//
// Stage 1 reaches these by offset only; the names are proposed from what the code does with each field. Every guest
// address is a Ptr, so in 32 bit pointer mode the layout is the retail one (checked at the end).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::cursor {

// The spade tool's dig modes (cursorToolSpade_s.digMode): none, aiming at an area's next point, digging.
inline constexpr int32_t kSpadeToolDigNone = 0;
inline constexpr int32_t kSpadeToolDigAiming = 1;
inline constexpr int32_t kSpadeToolDigDigging = 2;

// cursorToolSpade_s: the tool, then its dig mode (kSpadeToolDig*), whether it is opening, whether it holds the cursor's
// position lock and whether the spade avatar digs (its modes 13 to 15) as the search flags were last set (120 bytes on
// the guest, the size the shared getSize 824077E8 reports).
struct cursorToolSpade_s {
  cursorTool_s tool;         // +0x00
  int32_t digMode;           // +0x5C
  uint8_t unknown_60[4];     // +0x60
  int32_t opening;           // +0x64
  int32_t positionLocked;    // +0x68
  int32_t digging;           // +0x6C
  uint8_t unknown_70[8];     // +0x70
};

// A message about an avatar (293 and the like: the avatar at +4).
struct cursorToolSpadeMsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

// The spade tool of a cursor tool (a tool whose functions are the spade's).
inline cursorToolSpade_s* SpadeToolOf(cursorTool_s* tool) {
  return reinterpret_cast<cursorToolSpade_s*>(tool);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolSpade_s) == 120 && offsetof(cursorToolSpade_s, digMode) == 92 && offsetof(cursorToolSpade_s, opening) == 100 && offsetof(cursorToolSpade_s, digging) == 108);
static_assert(sizeof(cursorToolSpadeMsgAvatar_s) == 8);
#endif

}  // namespace detip::native::cursor
