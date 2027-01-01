#pragma once

// linkedlist, native: doubly linked lists whose head is a link like the others.

#include "core/native_ptr.h"

namespace detip::native::linkedlist {

// linkedlist: one link, and the head of a list.
struct linkedlist {
  Ptr<linkedlist> prevPtr;
  Ptr<linkedlist> nextPtr;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's size (stage 1 lib/linkedlist/linkedlist.cpp).
static_assert(sizeof(linkedlist) == 0x8);
#endif

void linkedlistInitLink(linkedlist* link);
void linkedlistAddLinkToTail(linkedlist* list, linkedlist* link);
void linkedlistRemoveLink(linkedlist* link);
void linkedlistGetNext(const linkedlist* link, linkedlist** next);

}  // namespace detip::native::linkedlist
