#pragma once

// cursor_tool_packet, native (stage 2): the structures of the seed packet tool (stage 1
// game/cursor/cursor_tool/cursor_tool_packet.cpp): the tool and the record of its instance parameters.
//
// Stage 1 reaches these by offset only; the names are proposed from what the code does with each field. In 32 bit
// pointer mode the layout is the retail one (checked at the end).

#include <cstddef>
#include <cstdint>

#include "game/cursor/cursor_tool_types.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// The packet's sizes (cursorToolPacket_s.size): the small packet and the big one.
inline constexpr int32_t kPacketToolSmall = 0;
inline constexpr int32_t kPacketToolBig = 1;

// cursorToolPacket_s: the tool, then its size (kPacketTool*), whether it was set up, and the scale and game scale of
// the small and of the big packet (120 bytes on the guest, the size the shared getSize 824077E8 reports).
struct cursorToolPacket_s {
  cursorTool_s tool;         // +0x00
  uint8_t unknown_5C[4];     // +0x5C
  int32_t size;              // +0x60
  int32_t setUp;             // +0x64
  float smallScale;          // +0x68
  float smallGameScale;      // +0x6C
  float bigScale;            // +0x70
  float bigGameScale;        // +0x74
};

// The packet tool's instance parameters (the asset cursorToolInit opens by the tool's level): the tool's skin, then
// the scale and game scale of the small and of the big packet (the json's fields of the same names).
struct cursorToolPacketInstParamsRecord_s : cursorToolInstParamsRecord_s {
  float smallScale;
  float smallGameScale;
  float bigScale;
  float bigGameScale;
};

// The packet tool of a cursor tool (a tool whose functions are the packet's).
inline cursorToolPacket_s* PacketToolOf(cursorTool_s* tool) {
  return reinterpret_cast<cursorToolPacket_s*>(tool);
}


#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolPacket_s) == 120 && offsetof(cursorToolPacket_s, size) == 96 && offsetof(cursorToolPacket_s, smallScale) == 104 && offsetof(cursorToolPacket_s, bigGameScale) == 116);
#endif

}  // namespace detip::native::cursor
