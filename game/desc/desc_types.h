#pragma once

// desc, native: a save's description (stage 1 game/desc): a list of components one after another, each a 68 byte
// header and its data, ended by a component of type 0. Components hold bytes and words only (no pointers), so they are
// the same in both pointer modes; each type's size is the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::desc {

// Where a component's data starts.
inline constexpr uint32_t kDescData = 68;

// descHeader_s (68 bytes): a component's header as descComAdd makes it.
struct descHeader_s {
  uint32_t type;           // +0x00 descType, 0 at the end of the list
  uint16_t version;        // +0x04
  uint8_t unknown_06[2];
  uint32_t size;           // +0x08 the whole component, header included
  uint32_t one;            // +0x0C 1
  uint32_t kind;           // +0x10 0, 7 for the end
  float values[9];         // +0x14 .. +0x34 cleared
  uint16_t unknown_38;     // +0x38
  uint8_t unknown_3A;      // +0x3A 0xFF
  uint8_t unknown_3B;      // +0x3B
  uint8_t unknown_3C;      // +0x3C
  uint8_t unknown_3D;
  uint8_t unknown_3E;      // +0x3E
  uint8_t unknown_3F[5];
};

static_assert(sizeof(descHeader_s) == kDescData && offsetof(descHeader_s, values) == 20 && offsetof(descHeader_s, unknown_38) == 56);

// descList_s: a description, the block its components sit in (glMemAlloc, grown by glMemRealloc), null while empty.
struct descList_s {
  Ptr<uint8_t> components;
};

// descSaveUnit_s: what descAddLabel takes (8 bytes in the original's frame): a conversation item
// (player::playerConversationsItem_s) and the word saved as its pip flag. (player_pending.h lays out the same.)
struct descSaveUnit_s {
  Ptr<const void> data;
  uint32_t unknown_04;
};

// The component types the stage 1 files name.
inline constexpr uint32_t kDescPinatascriptAvatar = 7;
inline constexpr uint32_t kDescShopUnlockable = 9;
inline constexpr uint32_t kDescConversation = 10;

// The execute calls of a component type: what a description's component does when a save is loaded into the garden
// (the scene), whether its data is good, and the software version it was saved with.
using descExecuteFunc = uint32_t (*)(void* garden, uint8_t* desc, uint32_t flags);
using descValidateFunc = int32_t (*)(void* garden, const uint8_t* desc, uint32_t flags);
using descVersionFunc = uint32_t (*)();

}  // namespace detip::native::desc
