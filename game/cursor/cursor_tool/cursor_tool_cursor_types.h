#pragma once

// cursor_tool_cursor, native (stage 2): what the plain cursor tool is opened with (stage 1
// game/cursor/cursor_tool/cursor_tool_cursor.cpp). The cursor tool has no fields past the tool every cursor tool starts
// with (cursorTool_s): it keeps the params' type in the tool's skin word and reads its kind from the tool's level.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::cursor {

// The cursor tool's kinds (cursorTool_s.level).
inline constexpr int32_t kCursorToolKindPlain = 1;
inline constexpr int32_t kCursorToolKindPlacing = 3;
inline constexpr int32_t kCursorToolKindDelivery = 5;
inline constexpr int32_t kCursorToolKindGift = 6;
inline constexpr int32_t kCursorToolKindGiftToo = 7;
inline constexpr int32_t kCursorToolKindMove = 8;

// The params' types: a bundle to load, an item to place, a crate to deliver.
inline constexpr int32_t kCursorToolParamsBundle = 10;
inline constexpr int32_t kCursorToolParamsPlacement = 11;
inline constexpr int32_t kCursorToolParamsCrate = 13;

// cursorToolCursorOpenParams_s: what a shop hands the cursor tool when it opens it (40 bytes on the guest; the slot
// machine fills the same layout as cursorToolParams_s in its pending header): the type, the item's tag and price, the
// player and the shop that sells it, how many may be placed, a callout's image and its size, its look (three words)
// and one more word.
struct cursorToolCursorOpenParams_s {
  int32_t type;                      // +0x00
  int32_t tag;                       // +0x04
  int32_t price;                     // +0x08
  Ptr<player::playerInst_s> player;  // +0x0C
  Ptr<void> owner;                   // +0x10
  uint32_t count;                    // +0x14
  Ptr<const uint8_t> image;          // +0x18 an asset id
  uint32_t imageSize;                // +0x1C
  Ptr<const uint32_t> look;          // +0x20
  uint32_t extra;                    // +0x24
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolCursorOpenParams_s) == 40 && offsetof(cursorToolCursorOpenParams_s, image) == 24 && offsetof(cursorToolCursorOpenParams_s, extra) == 36);
#endif

}  // namespace detip::native::cursor
