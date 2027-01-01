#pragma once

// ds_linkedlist, native: doubly linked lists of nodes embedded in their owners. Its serialiser is in ds_serialise.h.

#include "game/ds/ds_types.h"

namespace detip::native::ds {

// A node taken out of its list: its neighbours joined and its own links cleared (dsLinkedListRemove, which the original
// inlines).
inline void Unlink(dsLinkedListNode_s* node) {
  if (node->prevPtr != nullptr) {
    node->prevPtr->nextPtr = node->nextPtr;
  }
  if (node->nextPtr != nullptr) {
    node->nextPtr->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
}

// A node put after the last node reached from the sentinel through its first links (prevPtr), before what followed that
// one.
inline void AppendForward(dsLinkedListNode_s* sentinel, dsLinkedListNode_s* node) {
  dsLinkedListNode_s* last = sentinel;
  while (last->prevPtr != nullptr) {
    last = last->prevPtr;
  }
  dsLinkedListNode_s* const next = last->nextPtr;
  last->nextPtr = node;
  node->prevPtr = last;
  node->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = node;
  }
}

void meSortAvatars(dsLinkedListNode_s* a, dsLinkedListNode_s* b);

}  // namespace detip::native::ds
