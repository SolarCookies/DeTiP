// ds_linkedlist, native: doubly linked lists of nodes embedded in their owners.

#include "game/ds/ds_linkedlist.h"

#include "core/native.h"

namespace detip::native::ds {

namespace {

// node linked in after `after`.
void InsertAfter(dsLinkedListNode_s* node, dsLinkedListNode_s* after) {
  dsLinkedListNode_s* const next = after->nextPtr;
  after->nextPtr = node;
  node->prevPtr = after;
  node->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = node;
  }
}

}  // namespace

// meSortAvatars(a, b): one step of a list sort: a node moved after the other. When b follows a they swap; otherwise b
// moves to follow a. (The name comes from its caller; dsLinkedListNodeMoveAfter would describe it.)
void meSortAvatars(dsLinkedListNode_s* a, dsLinkedListNode_s* b) {
  if (a->nextPtr == b) {
    Unlink(a);
    InsertAfter(a, b);
  } else {
    Unlink(b);
    InsertAfter(b, a);
  }
}
DETIP_NATIVE(sub_8220ADF0, meSortAvatars);

}  // namespace detip::native::ds
