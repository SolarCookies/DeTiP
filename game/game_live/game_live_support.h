#pragma once

// game_live, native: what the game live files share: the scene messages they send and the guest layouts of the
// unpacked messages' words.

#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::game {

// The session messages the game live code sends the scene controllers and scenes (objMsg 127 a member left, 128 a
// player removed, 135 the session ending, 137 the session ending sent, 138 the session left): two key bytes (127, 135,
// 137 and 138 the session key then the member key; 128 the member key then the session key), a value (the reason or
// the member's value) and a word a scene may clear (135: cleared by a scene that objects).
struct gameLiveSessionMsg_s {
  obj::objMsg_s header;   // +0x00
  uint8_t keyA;           // +0x04
  uint8_t keyB;           // +0x05
  uint8_t unknown_06[2];  // +0x06
  uint32_t value;         // +0x08
  uint32_t extra;         // +0x0C
};

// The two word messages: 139 (an invite for another user: the user and 0) and 670 (the properties finished: 8 and
// the owner).
struct gameLiveWordsMsg_s {
  obj::objMsg_s header;  // +0x00
  uint32_t first;        // +0x04
  uint32_t second;       // +0x08
};

static_assert(sizeof(gameLiveSessionMsg_s) == 16 && sizeof(gameLiveWordsMsg_s) == 12);

}  // namespace detip::native::game
