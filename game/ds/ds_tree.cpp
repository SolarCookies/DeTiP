// ds_tree, native: trees of nodes, each with a parent, a first child and a doubly linked list of siblings.

#include "game/ds/ds_tree.h"

#include "core/native.h"

namespace detip::native::ds {

// dsTreeNodeRemove(node): node taken out of the tree (nothing happens without a parent) and cleared. Its children take
// its place among its siblings, under its parent. Returns its first child.
// The walk to the children's last sibling reparents only the first child and rereads the first child's next sibling,
// so it ends only for at most two children, as in the original.
dsTreeNode_s* dsTreeNodeRemove(dsTreeNode_s* node) {
  dsTreeNode_s* const parent = node->parentPtr;
  dsTreeNode_s* const child = node->childPtr;
  if (parent == nullptr) {
    return child;
  }
  dsTreeNode_s* const next = node->nextSiblingPtr;
  dsTreeNode_s* const prev = node->prevSiblingPtr;
  if (child != nullptr) {
    dsTreeNode_s* const first = child;
    dsTreeNode_s* last = child;
    while (last->nextSiblingPtr != nullptr) {
      last = first->nextSiblingPtr;
      first->parentPtr = parent;
      if (last == nullptr) {
        break;
      }
    }
    if (node->parentPtr->childPtr == node) {
      parent->childPtr = child;
    }
    last->nextSiblingPtr = next;
    if (next != nullptr) {
      next->prevSiblingPtr = last;
    }
    first->prevSiblingPtr = prev;
    if (prev != nullptr) {
      prev->nextSiblingPtr = child;
    }
  } else {
    if (prev != nullptr) {
      prev->nextSiblingPtr = next;
    }
    if (next != nullptr) {
      next->prevSiblingPtr = prev;
    }
    if (parent->childPtr == node) {
      parent->childPtr = next;
    }
  }
  node->parentPtr = nullptr;
  node->childPtr = nullptr;
  node->nextSiblingPtr = nullptr;
  node->prevSiblingPtr = nullptr;
  return child;
}
DETIP_NATIVE(sub_8220D160, dsTreeNodeRemove);

}  // namespace detip::native::ds
