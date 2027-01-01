#pragma once

// gl, native: the frame clock and the text iterator of stage 1 game/gl/gl_types.h on host data. The memory system's
// structures are in gl_mem/gl_mem_types.h, the model's in gl_model_types.h.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::gl {

// glTickerWorkspace_s: the frame clock (0x83D2F5E8 on the guest).
struct glTickerWorkspace_s {
  float realSecs;         // +0x00 the real length of the last frame
  uint8_t unknown_04[4];  // +0x04
  uint64_t prev;          // +0x08 performance counter ticks since boot at the last tick
  float secsPrev;         // +0x10 delta.secsPrev
  float secs;             // +0x14 delta.secs: the frame length the game steps by, clamped
  int32_t count;          // +0x18 delta.timeStep.count: whole fixed steps this frame
  float remainder;        // +0x1C delta.timeStep.remainder: the fraction of a step carried to the next frame
};

// glTxtIt_s: an iterator over the lines of a text file held in memory.
struct glTxtIt_s {
  Ptr<const char> ptr;      // +0x00 the read position
  Ptr<const char> txtFile;  // +0x04 the start of the file
  uint32_t fileSize;        // +0x08
  char lineBuffer[256];     // +0x0C the current line
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(glTickerWorkspace_s) == 0x20 && sizeof(glTxtIt_s) == 0x10C);
#endif

}  // namespace detip::native::gl
