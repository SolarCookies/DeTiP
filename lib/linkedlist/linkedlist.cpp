// linkedlist, native: doubly linked lists whose head is a link like the others.

#include "lib/linkedlist/linkedlist.h"

#include "core/native.h"

namespace detip::native::linkedlist {

// linkedlistInitLink(link): a link in no list (proposed name).
void linkedlistInitLink(linkedlist* link) {
  link->prevPtr = nullptr;
  link->nextPtr = nullptr;
}
DETIP_NATIVE(sub_82B15698, linkedlistInitLink);

// linkedlistAddLinkToTail(list, link): link after the last link of list.
void linkedlistAddLinkToTail(linkedlist* list, linkedlist* link) {
  linkedlist* tail = list;
  while (tail->nextPtr != nullptr) {
    tail = tail->nextPtr;
  }
  tail->nextPtr = link;
  link->prevPtr = tail;
  link->nextPtr = nullptr;
}
DETIP_NATIVE(sub_82B156A8, linkedlistAddLinkToTail);

// linkedlistRemoveLink(link): link out of its list and reset. It must have a previous link (at least the head): the
// original stores through it unchecked.
void linkedlistRemoveLink(linkedlist* link) {
  linkedlist* const next = link->nextPtr;
  linkedlist* const prev = link->prevPtr;
  prev->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = prev;
  }
  link->prevPtr = nullptr;
  link->nextPtr = nullptr;
}
DETIP_NATIVE(sub_82B156E0, linkedlistRemoveLink);

// linkedlistGetNext(link, next): *next is the link after link.
void linkedlistGetNext(const linkedlist* link, linkedlist** next) {
  *next = link->nextPtr;
}
DETIP_NATIVE(sub_82B15708, linkedlistGetNext);

}  // namespace detip::native::linkedlist
