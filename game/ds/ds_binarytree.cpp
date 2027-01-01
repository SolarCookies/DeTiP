// ds_binarytree, native: red black trees mapping a key to a 31 bit value, their nodes from a page list. The retail
// build has two of them, keyed by 32 bits and by 64 bits, each with its own copy of the code; here one template serves
// both, as in the decompiled version.
//
// The path stack (a dsList2_s) holds the nodes from the root down while adding or deleting, one Ptr<Node> per block:
// the guest's 4 byte node addresses in 32 bit pointer mode.

#include "game/ds/ds_binarytree.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <utility>

#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/ds/ds_pagelist.h"
#include "core/native.h"

namespace detip::native::ds {

namespace {

constexpr uint32_t kColourBlack = 1;

// The node pointer a path stack slot holds.
template <typename Node>
Node* LoadNode(const uint8_t* slot) {
  Ptr<Node> node;
  std::memcpy(&node, slot, sizeof(node));
  return node;
}

// node pushed on the stack of the path from the root (dsList2Insert, inlined).
template <typename Node>
void PushNode(dsList2_s* stack, Node* node) {
  if (stack->top == stack->max) {
    meRealloc(stack, stack->allocSize);
  }
  uint8_t* const slot = stack->top;
  stack->top = slot + stack->blockSize;
  stack->listSize = static_cast<uint16_t>(stack->listSize + 1);
  const Ptr<Node> stored = node;
  std::memcpy(slot, &stored, sizeof(stored));
}

// The path stack emptied before a walk from the root.
void ClearStack(dsList2_s* stack) {
  stack->listSize = 0;
  stack->top = stack->base;
}

// The node on top of the path stack, popped.
template <typename Node>
Node* PopNode(dsList2_s* stack) {
  const uint32_t blockSize = stack->blockSize;
  uint8_t* const top = stack->top;
  const uint16_t count = stack->listSize;
  uint8_t* const slot = top - blockSize;
  Node* const node = LoadNode<Node>(slot);
  stack->top = slot;
  stack->listSize = static_cast<uint16_t>(count - 1);
  return node;
}

// The top of the path stack dropped; returns the node under it, or null.
template <typename Node>
Node* DropAndPeek(dsList2_s* stack) {
  uint8_t* const top = stack->top;
  const uint32_t blockSize = stack->blockSize;
  const uint16_t count = stack->listSize;
  uint8_t* const newTop = top - blockSize;
  stack->top = newTop;
  stack->listSize = static_cast<uint16_t>(count - 1);
  if (newTop == stack->base) {
    return nullptr;
  }
  const uint8_t* const slot = newTop - blockSize;
  return slot == nullptr ? nullptr : LoadNode<Node>(slot);
}

// The node on top of the path stack, or null when it is empty.
template <typename Node>
Node* PeekNode(const dsList2_s* stack) {
  if (stack->top == stack->base) {
    return nullptr;
  }
  return LoadNode<Node>(stack->top - stack->blockSize);
}

// The two trees' code is the same but for the node layout, the copy of the code each calls and the 64 bit tree's node
// count.
struct Tree32 {
  using Tree = dsBinaryTree_s;
  using Node = dsBinaryTreeNode_s;
  using Key = uint32_t;
  static constexpr bool kCountsNodes = false;
  static Node* Delete(Tree* tree, Node* node) { return meDelete(tree, node); }
  static Node* DeleteLeafNode(Tree* tree, Node* node, Node* parent) { return meDeleteLeafNode(tree, node, parent); }
  static void RebalanceTree(Tree* tree, Node* node) { meRebalanceTree(tree, node); }
  static void DeleteRebalance(Tree* tree, Node* node, Node* parent) { meDeleteRebalance(tree, node, parent); }
};

struct Tree64 {
  using Tree = dsBinaryTree64_s;
  using Node = dsBinaryTree64Node_s;
  using Key = uint64_t;
  static constexpr bool kCountsNodes = true;
  static Node* Delete(Tree* tree, Node* node) { return meDelete64(tree, node); }
  static Node* DeleteLeafNode(Tree* tree, Node* node, Node* parent) { return meDeleteLeafNode64(tree, node, parent); }
  static void RebalanceTree(Tree* tree, Node* node) { meRebalanceTree64(tree, node); }
  static void DeleteRebalance(Tree* tree, Node* node, Node* parent) { meDeleteRebalance64(tree, node, parent); }
};

template <typename Node>
uint32_t Colour(const Node* node) {
  return node->colourAndData & kColourBlack;
}

// A child's colour, a missing child counting as black.
template <typename Node>
uint32_t ChildColour(const Node* child) {
  return child == nullptr ? kColourBlack : Colour(child);
}

template <typename Node>
void MakeBlack(Node* node) {
  node->colourAndData |= kColourBlack;
}

template <typename Node>
void MakeRed(Node* node) {
  node->colourAndData &= ~kColourBlack;
}

// The link to `old` in parent (the root for no parent) pointed at replacement.
template <typename F>
void Relink(typename F::Tree* tree, typename F::Node* parent, typename F::Node* old, typename F::Node* replacement) {
  if (parent == nullptr) {
    tree->rootNode = replacement;
    return;
  }
  if (parent->lower == old) {
    parent->lower = replacement;
  } else {
    parent->higher = replacement;
  }
}

// meRebalanceTree: after adding the red leaf node, up the path stack: a red uncle is recoloured and the check moves
// up two levels; a black one ends it with one or two rotations. The root ends black.
template <typename F>
void RebalanceAfterAdd(typename F::Tree* tree, typename F::Node* added) {
  using Node = typename F::Node;
  dsList2_s* stack = &tree->nodeStack;
  Node* node = added;
  while (stack->top != stack->base) {
    Node* parent = PopNode<Node>(stack);
    if (Colour(parent) == kColourBlack) {
      return;
    }
    Node* const grand = PopNode<Node>(stack);
    Node* uncle = grand->lower;
    if (parent == uncle) {
      uncle = grand->higher;
    }
    if (uncle != nullptr && Colour(uncle) == 0) {
      MakeBlack(parent);
      MakeBlack(uncle);
      MakeRed(grand);
      node = grand;
      continue;
    }
    // An inner grandchild is rotated outward first; then node and parent trade roles.
    if (node == parent->higher && parent == grand->lower) {
      grand->lower = node;
      parent->higher = node->lower;
      node->lower = parent;
      std::swap(node, parent);
    } else if (node == parent->lower && parent == grand->higher) {
      grand->higher = node;
      parent->lower = node->higher;
      node->higher = parent;
      std::swap(node, parent);
    }
    MakeBlack(parent);
    MakeRed(grand);
    Relink<F>(tree, PeekNode<Node>(stack), grand, parent);
    Node* const lower = parent->lower;
    if (node == lower && parent == grand->lower) {
      grand->lower = parent->higher;
      parent->higher = grand;
      return;
    }
    grand->higher = lower;
    parent->lower = grand;
    return;
  }
  MakeBlack(node);
}

// meDeleteRebalance: after removing a black node from under parent, up the path stack: the double black is pushed up
// through black siblings with black children, or resolved by recolouring and rotations around the sibling.
template <typename F>
void RebalanceAfterDelete(typename F::Tree* tree, typename F::Node* node, typename F::Node* parent) {
  using Node = typename F::Node;
  if (parent == nullptr) {
    return;
  }
  dsList2_s* stack = &tree->nodeStack;
  for (;;) {
    Node* grand = DropAndPeek<Node>(stack);
    Node* const p = parent;
    Node* sibling = p->lower;
    if (node == sibling) {
      sibling = p->higher;
    }
    uint32_t lowerColour = ChildColour<Node>(sibling->lower);
    uint32_t higherColour = ChildColour<Node>(sibling->higher);
    if (Colour(sibling) == 0) {
      // A red sibling is rotated above parent, so node gets a black one.
      MakeRed(p);
      MakeBlack(sibling);
      if (node == p->lower) {
        Node* const up = p->higher;
        Relink<F>(tree, grand, parent, up);
        p->higher = up->lower;
        up->lower = parent;
      } else {
        Node* const up = p->lower;
        Relink<F>(tree, grand, parent, up);
        p->lower = up->higher;
        up->higher = parent;
      }
      grand = sibling;
      Node* const lower = p->lower;
      sibling = node == lower ? p->higher.get() : lower;
      lowerColour = ChildColour<Node>(sibling->lower);
      higherColour = ChildColour<Node>(sibling->higher);
    }
    Node* s = sibling;
    if (Colour(p) == kColourBlack && Colour(s) == kColourBlack && lowerColour == kColourBlack && higherColour == kColourBlack) {
      MakeRed(s);
      node = parent;
      parent = grand;
      if (grand != nullptr) {
        continue;
      }
      return;
    }
    if (Colour(p) == 0 && Colour(s) == kColourBlack && lowerColour == kColourBlack && higherColour == kColourBlack) {
      MakeRed(s);
      MakeBlack(p);
      return;
    }
    // A sibling whose red child is on node's side is rotated so the red child is on the far side.
    if (node == p->lower && Colour(s) == kColourBlack && lowerColour == 0 && higherColour == kColourBlack) {
      MakeRed(s);
      MakeBlack<Node>(s->lower);
      Node* const up = s->lower;
      if (sibling == p->lower) {
        p->lower = up;
      } else {
        p->higher = up;
      }
      s->lower = up->higher;
      up->higher = sibling;
      Node* const lower = p->lower;
      sibling = node == lower ? p->higher.get() : lower;
    } else if (node == p->higher && Colour(s) == kColourBlack && lowerColour == kColourBlack && higherColour == 0) {
      MakeRed(s);
      MakeBlack<Node>(s->higher);
      Node* const up = s->higher;
      if (sibling == p->lower) {
        p->lower = up;
      } else {
        p->higher = up;
      }
      s->higher = up->lower;
      up->lower = sibling;
      Node* const lower = p->lower;
      sibling = node == lower ? p->higher.get() : lower;
    }
    // The sibling takes parent's colour, parent and the far nephew turn black, and parent rotates down to node's side.
    s = sibling;
    s->colourAndData = (s->colourAndData & ~kColourBlack) | (p->colourAndData & kColourBlack);
    Node* const lower = p->lower;
    MakeBlack(p);
    if (node == lower) {
      MakeBlack<Node>(s->higher);
      Node* const up = p->higher;
      Relink<F>(tree, grand, parent, up);
      p->higher = up->lower;
      up->lower = parent;
      return;
    }
    if (Node* const nephew = s->lower) {
      MakeBlack(nephew);
    }
    Node* const up = p->lower;
    Relink<F>(tree, grand, parent, up);
    p->lower = up->higher;
    up->higher = parent;
    return;
  }
}

// meDeleteLeafNode: node, which has at most one child, taken out of the tree under parent: a child's contents move up
// into node and the child goes; a leaf is unlinked from parent. Rebalances when a black node went. Returns the node
// that left the tree, for its block to be freed.
template <typename F>
typename F::Node* DeleteLeaf(typename F::Tree* tree, typename F::Node* node, typename F::Node* parent) {
  using Node = typename F::Node;
  Node* child = node->higher;
  Ptr<Node>* link = &node->higher;
  if (child == nullptr) {
    child = node->lower;
    link = &node->lower;
  }
  if (child != nullptr) {
    node->colourAndData = (node->colourAndData & ~kColourBlack) | (child->colourAndData & kColourBlack);
    const uint32_t colour = node->colourAndData;
    node->comparisonValue = child->comparisonValue;
    node->colourAndData = (child->colourAndData & ~kColourBlack) | (colour & kColourBlack);
    node->higher = child->higher;
    node->lower = child->lower;
    *link = nullptr;
    F::DeleteRebalance(tree, node, parent);
    return child;
  }
  if (Colour(node) == kColourBlack) {
    F::DeleteRebalance(tree, node, parent);
  }
  if (parent == nullptr) {
    tree->rootNode = nullptr;
    return node;
  }
  if (parent->lower == node) {
    parent->lower = nullptr;
  } else {
    parent->higher = nullptr;
  }
  return node;
}

// meDelete: the key of nodeToDelete removed. With two children it takes its predecessor's key and data and the
// predecessor is deleted instead; with one child it takes the child's when one of them is red (the link to the child
// cleared after the child's links were copied, as in the original); otherwise the node is found again from the root
// (leaving the path on the stack) and deleted as a leaf. Returns the node that left the tree.
template <typename F>
typename F::Node* Delete(typename F::Tree* tree, typename F::Node* nodeToDelete) {
  using Node = typename F::Node;
  Node* child = nodeToDelete->higher;
  const typename F::Key key = nodeToDelete->comparisonValue;
  Ptr<Node>* link = nullptr;
  if (child != nullptr) {
    Node* const lower = nodeToDelete->lower;
    if (lower != nullptr) {
      Node* predecessor = lower;
      while (predecessor->higher != nullptr) {
        predecessor = predecessor->higher;
      }
      const uint32_t data = predecessor->colourAndData >> 1;
      const typename F::Key predecessorKey = predecessor->comparisonValue;
      Node* const removed = F::Delete(tree, predecessor);
      nodeToDelete->comparisonValue = predecessorKey;
      nodeToDelete->colourAndData = (nodeToDelete->colourAndData & kColourBlack) | (data << 1);
      return removed;
    }
    link = &nodeToDelete->higher;
  } else {
    child = nodeToDelete->lower;
    link = &nodeToDelete->lower;
  }
  if (child != nullptr && (Colour(nodeToDelete) == 0 || Colour(child) == 0)) {
    const uint32_t colour = nodeToDelete->colourAndData | kColourBlack;
    nodeToDelete->colourAndData = colour;
    nodeToDelete->comparisonValue = child->comparisonValue;
    nodeToDelete->colourAndData = (child->colourAndData & ~kColourBlack) | (colour & kColourBlack);
    nodeToDelete->higher = child->higher;
    nodeToDelete->lower = child->lower;
    *link = nullptr;
    return child;
  }
  dsList2_s* stack = &tree->nodeStack;
  ClearStack(stack);
  Node* parent = nullptr;
  Node* node = tree->rootNode;
  for (;;) {
    if (key == node->comparisonValue) {
      return F::DeleteLeafNode(tree, node, parent);
    }
    const bool lower = key < node->comparisonValue;
    PushNode(stack, node);
    parent = node;
    node = lower ? node->lower : node->higher;
  }
}

// A new node from the tree's page list holding key and dataValue, red, with no children.
template <typename F>
typename F::Node* NewNode(typename F::Tree* tree, typename F::Key key, uint32_t dataValue) {
  using Node = typename F::Node;
  Node* const node = static_cast<Node*>(dsPageListInsert(&tree->nodeMemory));
  node->comparisonValue = key;
  node->lower = nullptr;
  node->colourAndData = dataValue << 1;
  node->higher = nullptr;
  return node;
}

// dsBinaryTreeAddNode: the node for key: the existing one, or a new red leaf holding dataValue (black at the root), the
// tree rebalanced after it. The walk leaves its path on the node stack. The 64 bit tree counts the node before the walk
// and takes it back when the key was there.
template <typename F>
typename F::Node* AddNode(typename F::Tree* tree, typename F::Key key, uint32_t dataValue) {
  using Node = typename F::Node;
  Node* node = tree->rootNode;
  if constexpr (F::kCountsNodes) {
    ++tree->nodeCount;
  }
  if (node == nullptr) {
    Node* const root = NewNode<F>(tree, key, dataValue);
    tree->rootNode = root;
    MakeBlack(root);
    return root;
  }
  dsList2_s* stack = &tree->nodeStack;
  ClearStack(stack);
  for (;;) {
    if (key == node->comparisonValue) {
      if constexpr (F::kCountsNodes) {
        --tree->nodeCount;
      }
      return node;
    }
    const bool lower = key < node->comparisonValue;
    PushNode(stack, node);
    Node* const next = lower ? node->lower : node->higher;
    if (next == nullptr) {
      Node* const leaf = NewNode<F>(tree, key, dataValue);
      if (lower) {
        node->lower = leaf;
      } else {
        node->higher = leaf;
      }
      F::RebalanceTree(tree, leaf);
      return leaf;
    }
    node = next;
  }
}

}  // namespace

// dsBinaryTreeAddNode(tree, comparisonValue, dataValue): see AddNode. (IDA: rex_dsBinaryTreeAddNode; the 64 bit tree's
// copy has the PDB's name.)
dsBinaryTreeNode_s* dsBinaryTreeAddNode(dsBinaryTree_s* tree, uint32_t comparisonValue, uint32_t dataValue) {
  return AddNode<Tree32>(tree, comparisonValue, dataValue);
}
DETIP_NATIVE(sub_82209178, dsBinaryTreeAddNode);

// meDelete(tree, nodeToDelete): see Delete.
dsBinaryTreeNode_s* meDelete(dsBinaryTree_s* tree, dsBinaryTreeNode_s* nodeToDelete) {
  return Delete<Tree32>(tree, nodeToDelete);
}
DETIP_NATIVE(sub_82209308, meDelete);

// meDeleteLeafNode(tree, node, parent): see DeleteLeaf.
dsBinaryTreeNode_s* meDeleteLeafNode(dsBinaryTree_s* tree, dsBinaryTreeNode_s* node, dsBinaryTreeNode_s* parent) {
  return DeleteLeaf<Tree32>(tree, node, parent);
}
DETIP_NATIVE(sub_82209518, meDeleteLeafNode);

// meRebalanceTree(tree, node): see RebalanceAfterAdd.
void meRebalanceTree(dsBinaryTree_s* tree, dsBinaryTreeNode_s* node) {
  RebalanceAfterAdd<Tree32>(tree, node);
}
DETIP_NATIVE(sub_82209618, meRebalanceTree);

// meDeleteRebalance(tree, node, parent): see RebalanceAfterDelete.
void meDeleteRebalance(dsBinaryTree_s* tree, dsBinaryTreeNode_s* node, dsBinaryTreeNode_s* parent) {
  RebalanceAfterDelete<Tree32>(tree, node, parent);
}
DETIP_NATIVE(sub_822097F8, meDeleteRebalance);

// dsBinaryTree64Construct(tree, initialNodes): an empty 64 bit tree with memory for initialNodes nodes and a path stack
// for twice the bits of initialNodes (at least 16). (IDA: rex_dsPageListConstructX, which it inlines.)
void dsBinaryTree64Construct(dsBinaryTree64_s* tree, uint32_t initialNodes) {
  std::memset(tree, 0, sizeof(dsBinaryTree64_s));
  dsMemoryContainerConstruct(&tree->nodeMemory.memoryContainer, initialNodes * static_cast<uint32_t>(sizeof(dsBinaryTree64Node_s)));
  int32_t depth = (32 - std::countl_zero(initialNodes)) * 2;
  tree->nodeMemory.freeListSentinel.first = nullptr;
  tree->nodeMemory.freeListSentinel.last = nullptr;
  tree->nodeMemory.blockSize = sizeof(dsBinaryTree64Node_s);
  tree->nodeMemory.numFreeBlocks = 0;
  tree->rootNode = nullptr;
  tree->nodeCount = 0;
  depth = std::max(depth, 16);
  dsList2ConstructX(&tree->nodeStack, sizeof(Ptr<dsBinaryTree64Node_s>), depth, 0);
}
DETIP_NATIVE(sub_82209C50, dsBinaryTree64Construct);

// dsBinaryTree64AddNode(tree, comparisonValue, dataValue): as dsBinaryTreeAddNode, for 64 bit keys, counting the nodes.
dsBinaryTree64Node_s* dsBinaryTree64AddNode(dsBinaryTree64_s* tree, uint64_t comparisonValue, uint32_t dataValue) {
  return AddNode<Tree64>(tree, comparisonValue, dataValue);
}
DETIP_NATIVE(sub_82209CF0, dsBinaryTree64AddNode);

// dsBinaryTree64DeleteNode(tree, nodeToDelete): the key removed (meDelete64 picks the node that really goes) and that
// node's block given back to the page list: its in use word cleared and its queue node put first.
void dsBinaryTree64DeleteNode(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* nodeToDelete) {
  --tree->nodeCount;
  dsBinaryTree64Node_s* const freed = meDelete64(tree, nodeToDelete);
  dsPageList_s& memory = tree->nodeMemory;
  ++memory.numFreeBlocks;
  dsLinkedQueueNode_s* const queueNode = PageListFreeNode(freed);
  const int32_t notInUse = 0;
  std::memcpy(freed, &notInUse, sizeof(notInUse));
  if (memory.freeListSentinel.last == nullptr) {
    memory.freeListSentinel.last = queueNode;
  }
  queueNode->next = memory.freeListSentinel.first;
  memory.freeListSentinel.first = queueNode;
}
DETIP_NATIVE(sub_82209E98, dsBinaryTree64DeleteNode);

// meDelete64(tree, nodeToDelete): meDelete for the 64 bit tree.
dsBinaryTree64Node_s* meDelete64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* nodeToDelete) {
  return Delete<Tree64>(tree, nodeToDelete);
}
DETIP_NATIVE(sub_82209F18, meDelete64);

// meDeleteLeafNode64(tree, node, parent): meDeleteLeafNode for the 64 bit tree.
dsBinaryTree64Node_s* meDeleteLeafNode64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* node, dsBinaryTree64Node_s* parent) {
  return DeleteLeaf<Tree64>(tree, node, parent);
}
DETIP_NATIVE(sub_8220A128, meDeleteLeafNode64);

// meRebalanceTree64(tree, node): meRebalanceTree for the 64 bit tree.
void meRebalanceTree64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* node) {
  RebalanceAfterAdd<Tree64>(tree, node);
}
DETIP_NATIVE(sub_8220A228, meRebalanceTree64);

// meDeleteRebalance64(tree, node, parent): meDeleteRebalance for the 64 bit tree.
void meDeleteRebalance64(dsBinaryTree64_s* tree, dsBinaryTree64Node_s* node, dsBinaryTree64Node_s* parent) {
  RebalanceAfterDelete<Tree64>(tree, node, parent);
}
DETIP_NATIVE(sub_8220A408, meDeleteRebalance64);

}  // namespace detip::native::ds
