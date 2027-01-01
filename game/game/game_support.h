#pragma once

// game, native: the patterns the compiler inlined across the game module (stage 1 game/game/game_support.h): the 6
// byte game id copy and the linked list insert and unlink.

#include <cstring>

#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::game {

// The inlined game id copy (callers skip it themselves when the two are one).
inline void CopyGameIdComplete(obj::gameIdComplete_s* dst, const obj::gameIdComplete_s* src) {
  std::memcpy(dst, src, sizeof(obj::gameIdComplete_s));
}

// The inlined list insert: from node, back along prevPtr to the first node (a sentinel, whose prevPtr is null), and
// item linked right after it.
inline void LinkAfterFirst(ds::dsLinkedListNode_s* node, ds::dsLinkedListNode_s* item) {
  while (node->prevPtr != nullptr) {
    node = node->prevPtr;
  }
  ds::dsLinkedListNode_s* next = node->nextPtr;
  node->nextPtr = item;
  item->prevPtr = node;
  item->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = item;
  }
}

using ds::Unlink;

}  // namespace detip::native::game
