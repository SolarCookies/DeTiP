#pragma once

// entity_avatar_pinata_cursor, native: the structures of the game/cursor module the cursor avatar holds and reads in
// place while that module has no native version, laid out as far as the cursor avatar reaches them. Each moves to its
// own module when that module goes native.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct sceneObjDrawView_s;  // a draw view

}  // namespace detip::native::scene

namespace detip::native::cursor {

struct cursorInst_s;            // a player's cursor (stage 1 game/cursor)
struct cursorSurfaceMonitor_s;  // the cursor's watch on the ground

// cursorProjectedTexture_s (stage 1 game/cursor, made by cursorProjectedTextureInit): the texture a cursor projects on
// the ground, as far as the cursor avatar reads it: its cursor, its texture data, whether it shows, its size, where it
// stands and its yaw.
struct cursorProjectedTexture_s {
  Ptr<cursorInst_s> cursor;  // +0x00
  Ptr<void> data;            // +0x04 an opened asset's data
  int32_t shown;             // +0x08
  uint8_t unknown_0C[8];     // +0x0C
  float size;                // +0x14
  uint8_t unknown_18[4];     // +0x18
  ml::mlVec pos;             // +0x1C
  float yaw;                 // +0x28
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(cursorProjectedTexture_s, size) == 20 && offsetof(cursorProjectedTexture_s, pos) == 28 && offsetof(cursorProjectedTexture_s, yaw) == 40);
#endif

}  // namespace detip::native::cursor
