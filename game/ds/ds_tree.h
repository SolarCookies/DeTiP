#pragma once

// ds_tree, native: trees of nodes, each with a parent, a first child and a doubly linked list of siblings. Its
// serialiser is in ds_serialise.h.

#include "game/ds/ds_types.h"

namespace detip::native::ds {

// `node` put in the tree under `parent`: after the parent's first child, or as its only child.
inline void TreeInsertChild(dsTreeNode_s* parent, dsTreeNode_s* node) {
  dsTreeNode_s* const first = parent->childPtr;
  if (first == nullptr) {
    parent->childPtr = node;
    node->parentPtr = parent;
    node->nextSiblingPtr = nullptr;
    node->prevSiblingPtr = nullptr;
    return;
  }
  node->parentPtr = first->parentPtr;
  node->nextSiblingPtr = first->nextSiblingPtr;
  node->prevSiblingPtr = first;
  if (first->nextSiblingPtr != nullptr) {
    first->nextSiblingPtr->prevSiblingPtr = node;
  }
  first->nextSiblingPtr = node;
}

dsTreeNode_s* dsTreeNodeRemove(dsTreeNode_s* node);

}  // namespace detip::native::ds
