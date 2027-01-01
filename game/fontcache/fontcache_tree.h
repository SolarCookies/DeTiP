#pragma once

// fontcache_tree, native: the red black tree code both font cache maps run (MSVC's std::_Tree with checked iterators),
// as the guest has it twice over, once per map. Each guest function of a map is a native function in
// fontcache_resource_interface.cpp or fontcache_xui_fontrenderer.cpp that runs the shared code here; the shared code
// calls back into the map's own native functions (its rotations, its node insert and erase) through MapFunctions, as
// each guest copy calls its own.
//
// The checked iterator's trap (twi 31, r0, 22) and the std::length_error the tree raises (also for a bad iterator, with
// the length error's vtable on it) both end the program here: on the console the trap stops in the debugger and the
// raise has no handler above it.

#include <cstdio>
#include <cstdlib>
#include <functional>

#include "game/fontcache/fontcache.h"
#include "core/native_alloc.h"

namespace detip::native::fontcache::tree {

// The most nodes a map may hold (max_size) and the texts of the errors the tree raises.
inline constexpr uint32_t kMaxSize = 0x1FFFFFFE;
inline constexpr const char* kTooLongText = "map/set<T> too long";            // 0x82113F38
inline constexpr const char* kBadIteratorText = "invalid map/set<T> iterator";  // 0x82113F1C

// The checked iterator's trap.
[[noreturn]] inline void IteratorTrap() {
  std::fprintf(stderr, "detip native: font cache map: checked iterator trap\n");
  std::abort();
}

// The std::length_error the tree raises with text.
[[noreturn]] inline void RaiseTreeError(const char* text) {
  std::fprintf(stderr, "detip native: font cache map: std::length_error: %s\n", text);
  std::abort();
}

// The key order of each map: a file name by its address, unsigned; a font id signed.
inline bool KeyLess(const Ptr<const char>& a, const Ptr<const char>& b) {
  return std::less<const char*>()(a.get(), b.get());
}

inline bool KeyLess(int32_t a, int32_t b) {
  return a < b;
}

// Each map's own functions, which the shared code calls as the guest's copy of it does.
template <typename Map>
struct MapFunctions;

template <>
struct MapFunctions<fontcacheFileMap_s> {
  static void RotateLeft(fontcacheFileMap_s* map, fontcacheFileNode_s* where) { FileMapRotateLeft(map, where); }
  static void RotateRight(fontcacheFileMap_s* map, fontcacheFileNode_s* where) { FileMapRotateRight(map, where); }
  static fontcacheFileIterator_s* InsertNode(fontcacheFileIterator_s* result, fontcacheFileMap_s* map, bool addLeft, fontcacheFileNode_s* where, const fontcacheFileMap_s::Pair* value) { return FileMapInsertNode(result, map, addLeft, where, value); }
  static fontcacheFileIterator_s* EraseAt(fontcacheFileIterator_s* result, fontcacheFileMap_s* map, fontcacheFileIterator_s where) { return FileMapEraseAt(result, map, where); }
};

template <>
struct MapFunctions<fontcacheFontMap_s> {
  static void RotateLeft(fontcacheFontMap_s* map, fontcacheFontNode_s* where) { FontMapRotateLeft(map, where); }
  static void RotateRight(fontcacheFontMap_s* map, fontcacheFontNode_s* where) { FontMapRotateRight(map, where); }
  static fontcacheFontIterator_s* InsertNode(fontcacheFontIterator_s* result, fontcacheFontMap_s* map, bool addLeft, fontcacheFontNode_s* where, const fontcacheFontMap_s::Pair* value) { return FontMapInsertNode(result, map, addLeft, where, value); }
  static fontcacheFontIterator_s* EraseAt(fontcacheFontIterator_s* result, fontcacheFontMap_s* map, fontcacheFontIterator_s where) { return FontMapEraseAt(result, map, where); }
};

// The leftmost node under node (node itself when its left is nil).
template <typename Node>
Node* Minimum(Node* node) {
  for (Node* left = node->left; !left->isNil; left = left->left) {
    node = left;
  }
  return node;
}

// The rightmost node under node.
template <typename Node>
Node* Maximum(Node* node) {
  for (Node* right = node->right; !right->isNil; right = right->right) {
    node = right;
  }
  return node;
}

// The head node of a new map: its links cleared (the left only when the allocation succeeded; a null head crashes on
// the next store, as on the guest), not red, nil, and linked to itself.
template <typename Map>
void ConstructMapHead(Map* map, typename Map::Node* head) {
  if (head != nullptr) {
    head->left = nullptr;
  }
  head->parent = nullptr;
  head->right = nullptr;
  head->isNil = 0;
  head->colour = kBlack;
  map->head = head;
  head->isNil = 1;
  map->head->parent = map->head;
  map->head->left = map->head;
  map->head->right = map->head;
  map->size = 0;
}

// The map's whole tree erased and the map left empty.
template <typename Map>
void ClearMap(Map* map) {
  FileMapEraseSubtree(map, map->head->parent.get());
  typename Map::Node* head = map->head;
  head->parent = head;
  map->size = 0;
  map->head->left = map->head;
  map->head->right = map->head;
}

// _Lrotate(map, where): where's right child put in its place, where as its left child.
template <typename Map>
void RotateLeft(Map* map, typename Map::Node* where) {
  using Node = typename Map::Node;
  Node* child = where->right;
  where->right = child->left;
  if (!child->left->isNil) {
    child->left->parent = where;
  }
  child->parent = where->parent;
  Node* head = map->head;
  Node* parent = where->parent;
  if (where == head->parent.get()) {
    head->parent = child;
  } else if (where == parent->left.get()) {
    parent->left = child;
  } else {
    parent->right = child;
  }
  child->left = where;
  where->parent = child;
}

// _Rrotate(map, where): where's left child put in its place, where as its right child.
template <typename Map>
void RotateRight(Map* map, typename Map::Node* where) {
  using Node = typename Map::Node;
  Node* child = where->left;
  where->left = child->right;
  if (!child->right->isNil) {
    child->right->parent = where;
  }
  child->parent = where->parent;
  Node* head = map->head;
  Node* parent = where->parent;
  if (where == head->parent.get()) {
    head->parent = child;
  } else if (where == parent->right.get()) {
    parent->right = child;
  } else {
    parent->left = child;
  }
  child->right = where;
  where->parent = child;
}

// The tree put right after node was inserted: while its parent is red, a red uncle is recoloured and the grandparent
// checked next; otherwise one or two rotations make the parent the subtree's black top.
template <typename Map>
void RebalanceAfterInsert(Map* map, typename Map::Node* node) {
  using Node = typename Map::Node;
  using Functions = MapFunctions<Map>;
  Node* x = node;
  while (x->parent->colour == kRed) {
    Node* parent = x->parent;
    Node* grandparent = parent->parent;
    if (parent == grandparent->left.get()) {
      Node* uncle = grandparent->right;
      if (uncle->colour == kRed) {
        parent->colour = kBlack;
        uncle->colour = kBlack;
        x->parent->parent->colour = kRed;
        x = x->parent->parent;
        continue;
      }
      if (x == parent->right.get()) {
        x = parent;
        Functions::RotateLeft(map, x);
      }
      x->parent->colour = kBlack;
      x->parent->parent->colour = kRed;
      Functions::RotateRight(map, x->parent->parent);
    } else {
      Node* uncle = grandparent->left;
      if (uncle->colour == kRed) {
        parent->colour = kBlack;
        uncle->colour = kBlack;
        x->parent->parent->colour = kRed;
        x = x->parent->parent;
        continue;
      }
      if (x == parent->left.get()) {
        x = parent;
        Functions::RotateRight(map, x);
      }
      x->parent->colour = kBlack;
      x->parent->parent->colour = kRed;
      Functions::RotateLeft(map, x->parent->parent);
    }
  }
}

// _Insert(result, map, addLeft, where, value): a node for value hung under where (on its left with addLeft, the root
// of an empty map), the map's first and last kept, the tree rebalanced and its root made black; *result is the new
// node's iterator. A full map raises length_error first. A failed allocation leaves the node unset, as on the guest.
template <typename Map>
fontcacheMapIterator_s<Map>* InsertNode(fontcacheMapIterator_s<Map>* result, Map* map, bool addLeft, typename Map::Node* where, const typename Map::Pair* value) {
  using Node = typename Map::Node;
  if (!(map->size < kMaxSize)) {
    RaiseTreeError(kTooLongText);
  }
  Node* nil = map->head;
  Node* made = static_cast<Node*>(Allocate(sizeof(Node)));
  if (made != nullptr) {
    made->left = nil;
    made->parent = where;
    made->right = nil;
    made->key = value->key;
    made->value = value->value;
    made->colour = kRed;
    made->isNil = 0;
  }
  ++map->size;
  Node* head = map->head;
  if (where == head) {
    head->parent = made;
    map->head->left = made;
    map->head->right = made;
  } else if (addLeft) {
    where->left = made;
    if (where == map->head->left.get()) {
      map->head->left = made;
    }
  } else {
    where->right = made;
    if (where == map->head->right.get()) {
      map->head->right = made;
    }
  }
  RebalanceAfterInsert(map, made);
  Node* root = map->head->parent;
  result->node = made;
  result->map = map;
  root->colour = kBlack;
  return result;
}

// The parent's link to child pointed at replacement instead (the root's link when child is the root).
template <typename Map>
void ReplaceChild(Map* map, typename Map::Node* parent, typename Map::Node* child, typename Map::Node* replacement) {
  if (map->head->parent.get() == child) {
    map->head->parent = replacement;
  } else if (parent->left.get() == child) {
    parent->left = replacement;
  } else {
    parent->right = replacement;
  }
}

// The tree put right after a black node was taken out above x (whose parent is now parent): while x is black and not
// the root, its sibling is made black (rotating the parent when it is red) and either recoloured red, moving the
// shortfall up, or rotated over so the shortfall is made up; then x made black.
template <typename Map>
void RebalanceAfterErase(Map* map, typename Map::Node* x, typename Map::Node* parent) {
  using Node = typename Map::Node;
  using Functions = MapFunctions<Map>;
  while (x != map->head->parent.get() && x->colour == kBlack) {
    if (x == parent->left.get()) {
      Node* sibling = parent->right;
      if (sibling->colour == kRed) {
        sibling->colour = kBlack;
        parent->colour = kRed;
        Functions::RotateLeft(map, parent);
        sibling = parent->right;
      }
      if (!sibling->isNil) {
        if (sibling->left->colour == kBlack && sibling->right->colour == kBlack) {
          sibling->colour = kRed;
        } else {
          if (sibling->right->colour == kBlack) {
            sibling->left->colour = kBlack;
            sibling->colour = kRed;
            Functions::RotateRight(map, sibling);
            sibling = parent->right;
          }
          sibling->colour = parent->colour;
          parent->colour = kBlack;
          sibling->right->colour = kBlack;
          Functions::RotateLeft(map, parent);
          break;
        }
      }
    } else {
      Node* sibling = parent->left;
      if (sibling->colour == kRed) {
        sibling->colour = kBlack;
        parent->colour = kRed;
        Functions::RotateRight(map, parent);
        sibling = parent->left;
      }
      if (!sibling->isNil) {
        if (sibling->right->colour == kBlack && sibling->left->colour == kBlack) {
          sibling->colour = kRed;
        } else {
          if (sibling->left->colour == kBlack) {
            sibling->right->colour = kBlack;
            sibling->colour = kRed;
            Functions::RotateLeft(map, sibling);
            sibling = parent->left;
          }
          sibling->colour = parent->colour;
          parent->colour = kBlack;
          sibling->left->colour = kBlack;
          Functions::RotateRight(map, parent);
          break;
        }
      }
    }
    x = parent;
    parent = parent->parent;
  }
  x->colour = kBlack;
}

// erase(result, map, where): where's node unlinked (replaced by its one child, or by its successor when it has two, the
// map's first and last kept), the tree rebalanced when a black node went, the node freed and the size lowered; *result
// is the iterator after where. A nil node raises length_error first.
//
// Retail quirk kept: a successor equal to the erased node (impossible with two children) unlinks it as a one child
// node.
template <typename Map>
fontcacheMapIterator_s<Map>* EraseAt(fontcacheMapIterator_s<Map>* result, Map* map, fontcacheMapIterator_s<Map> where) {
  using Node = typename Map::Node;
  fontcacheMapIterator_s<Map> next = where;
  Node* erased = next.node;
  if (erased->isNil) {
    RaiseTreeError(kBadIteratorText);
  }
  TreeIteratorIncrement(&next);
  Node* x = nullptr;
  Node* parent = nullptr;
  if (erased->left->isNil || erased->right->isNil || next.node.get() == erased) {
    x = erased->left->isNil ? erased->right.get() : (erased->right->isNil ? erased->left.get() : next.node->right.get());
    parent = erased->parent;
    if (!x->isNil) {
      x->parent = parent;
    }
    ReplaceChild(map, parent, erased, x);
    if (map->head->left.get() == erased) {
      map->head->left = x->isNil ? parent : Minimum(x);
    }
    if (map->head->right.get() == erased) {
      map->head->right = x->isNil ? parent : Maximum(x);
    }
  } else {
    // The successor takes the erased node's place, its colour swapped with the erased node's.
    Node* successor = next.node;
    x = successor->right;
    erased->left->parent = successor;
    successor->left = erased->left;
    if (successor == erased->right.get()) {
      parent = successor;
    } else {
      parent = successor->parent;
      if (!x->isNil) {
        x->parent = parent;
      }
      parent->left = x;
      successor->right = erased->right;
      erased->right->parent = successor;
    }
    ReplaceChild(map, erased->parent.get(), erased, successor);
    successor->parent = erased->parent;
    const uint8_t erasedColour = erased->colour;
    const uint8_t successorColour = successor->colour;
    successor->colour = erasedColour;
    erased->colour = successorColour;
  }
  if (erased->colour == kBlack) {
    RebalanceAfterErase(map, x, parent);
  }
  Free(erased);
  const uint32_t size = map->size;
  if (size != 0) {
    map->size = size - 1;
  }
  *result = next;
  return result;
}

// erase(result, map, first, last): the nodes from first up to last erased (the whole tree at once, through clear, when
// the range is all of it); *result is last. The checked iterators trap on a range of another map.
template <typename Map, typename Clear>
fontcacheMapIterator_s<Map>* EraseRange(fontcacheMapIterator_s<Map>* result, Map* map, fontcacheMapIterator_s<Map> first, fontcacheMapIterator_s<Map> last, Clear clear) {
  using Node = typename Map::Node;
  Node* head = map->head;
  Node* begin = head->left;
  Map* firstMap = first.map;
  Map* lastMap = last.map;
  if (firstMap == nullptr || firstMap != map) {
    IteratorTrap();
  }
  if (first.node.get() == begin) {
    if (lastMap == nullptr || lastMap != map) {
      IteratorTrap();
    }
    if (last.node.get() == head) {
      clear(map);
      result->map = map;
      result->node = map->head->left;
      return result;
    }
  }
  fontcacheMapIterator_s<Map> at = first;
  fontcacheMapIterator_s<Map> erased = {};
  for (;;) {
    if (firstMap == nullptr || firstMap != lastMap) {
      IteratorTrap();
    }
    if (at.node == last.node) {
      break;
    }
    const fontcacheMapIterator_s<Map> where = at;
    TreeIteratorIncrement(&at);
    MapFunctions<Map>::EraseAt(&erased, map, where);
    firstMap = at.map;
  }
  *result = at;
  return result;
}

// insert(result, map, value): value inserted unless its key is there; *result is the iterator to the key's node and
// whether it was inserted.
template <typename Map>
fontcacheMapInsertResult_s<Map>* Insert(fontcacheMapInsertResult_s<Map>* result, Map* map, const typename Map::Pair* value) {
  using Node = typename Map::Node;
  Node* head = map->head;
  Node* where = head;
  bool addLeft = true;
  for (Node* node = head->parent; !node->isNil;) {
    where = node;
    addLeft = KeyLess(value->key, node->key);
    node = addLeft ? node->left.get() : node->right.get();
  }
  fontcacheMapIterator_s<Map> at = {map, where};
  const auto inserted = [&](bool left) {
    const fontcacheMapIterator_s<Map>* made = MapFunctions<Map>::InsertNode(&at, map, left, where, value);
    result->inserted = 1;
    result->at = *made;
    return result;
  };
  if (addLeft) {
    if (where == head->left.get()) {
      return inserted(true);
    }
    TreeIteratorDecrement(&at);
  }
  if (KeyLess(at.node->key, value->key)) {
    return inserted(addLeft);
  }
  result->inserted = 0;
  result->at = at;
  return result;
}

// The map destroyed: every node erased, its head freed.
template <typename Map, typename EraseRangeFunction>
void Destroy(Map* map, EraseRangeFunction eraseRange) {
  fontcacheMapIterator_s<Map> result = {};
  typename Map::Node* head = map->head;
  eraseRange(&result, map, fontcacheMapIterator_s<Map>{map, head->left}, fontcacheMapIterator_s<Map>{map, head});
  Free(map->head.get());
  map->head = nullptr;
  map->size = 0;
}

}  // namespace detip::native::fontcache::tree
