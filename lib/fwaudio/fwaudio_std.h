#pragma once

// fwaudio_std, native: the guest's MSVC standard library as the game's sound code was compiled against it (the debug
// library with checked iterators), on native structs with the guest's layouts: std::string, std::map, std::list,
// std::vector and the exceptions they raise. Every stage 1 copy of one of these functions (the compiler made one per
// container type, and the linker placed some in game/audio and the rest in fwaudio's files) is a marked native
// function beside the code that uses it, running the shared code here.
//
// The checked iterators' traps (twi 31, r0, 22) are a log line on the console after which the code carries on, so
// natively they are nothing: the code after each one runs as it did. An exception the containers raise has no handler
// above it on the console, so natively a raise stops the program with its text (stdext::exception::_Raise).
//
// Layouts (32 bit pointer mode keeps the guest's sizes):
//   std::string (28)   +0x00 the debug proxy, +0x04 the characters (inline below 16) or a pointer to them, +0x14 the
//                      size, +0x18 the capacity
//   std::map (12)      +0x00 the debug proxy, +0x04 the head node, +0x08 the size; a node is left, parent, right, the
//                      key, the value, then its colour byte (0 red, 1 black) and the byte set on the head
//   std::list (12)     +0x00 the debug proxy, +0x04 the head node, +0x08 the size; a node is next, previous, value
//   std::vector (16)   +0x00 the debug proxy, +0x04 first, +0x08 last, +0x0C the end of the storage

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "core/native_alloc.h"
#include "core/native_ptr.h"

namespace detip::native::msstd {

// The checked iterator trap: a log line on the console, nothing natively.
inline void IteratorTrap() {}

// The texts the containers raise with.
inline constexpr const char* kMapTooLongText = "map/set<T> too long";               // 0x82113F38
inline constexpr const char* kInvalidMapIteratorText = "invalid map/set<T> iterator";  // 0x82113F1C
inline constexpr const char* kListTooLongText = "list<T> too long";                  // 0x82113F4C
inline constexpr const char* kVectorTooLongText = "vector<T> too long";
inline constexpr const char* kStringTooLongText = "string too long";
inline constexpr const char* kStringOutOfRangeText = "invalid string position";
inline constexpr const char* kUnknownExceptionText = "unknown";                      // 0x82113F60

// The most elements a container of each kind may hold (max_size).
inline constexpr uint32_t kMapMaxSize = 0x1FFFFFFE;
inline constexpr uint32_t kStringMaxSize = 0xFFFFFFFEu;
inline constexpr uint32_t kNpos = 0xFFFFFFFFu;

// ---------------------------------------------------------------------------------------------------------------------
// std::string

inline constexpr uint32_t kStringSmallReserved = 15;  // the capacity of the inline buffer
inline constexpr uint32_t kStringSmallBuffer = 16;

struct msString_s {
  uint32_t proxy;
  union {
    char buffer[kStringSmallBuffer];
    Ptr<char> pointer;
  };
  uint32_t size;
  uint32_t reserved;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(msString_s) == 28);
#endif

// The characters: inline up to 15, else on the heap (_Myptr).
inline char* StringData(msString_s* self) {
  return self->reserved >= kStringSmallBuffer ? self->pointer.get() : self->buffer;
}

inline const char* StringData(const msString_s* self) {
  return self->reserved >= kStringSmallBuffer ? self->pointer.get() : self->buffer;
}

// An empty string as the constructors leave it.
inline void StringInitEmpty(msString_s* self) {
  self->size = 0;
  self->reserved = kStringSmallReserved;
  self->buffer[0] = 0;
}

// The marked std::string functions (defined where the guest's linker placed them: game/audio/audio_main_std.cpp and
// fwaudio's files).
msString_s* std__basic_string_char__basic_string(msString_s* self, const char* text);
msString_s* std__basic_string_char__basic_string_copy(msString_s* self, const msString_s* other);
msString_s* std__basic_string_char__assign_charPtr_uint(msString_s* self, const char* text, uint32_t count);
msString_s* std__basic_string_char__assign_basic_string_uint_uint(msString_s* self, const msString_s* other, uint32_t offset, uint32_t count);
msString_s* std__basic_string_char__erase_uint_uint(msString_s* self, uint32_t offset, uint32_t count);
bool std__basic_string_char___Grow(msString_s* self, uint32_t size, bool trim);
void std__basic_string_char___Copy(msString_s* self, uint32_t size, uint32_t length);
void std__basic_string_char___Tidy(msString_s* self, bool built, uint32_t length);
void std__basic_string_char__dtor(msString_s* self);
char* std__basic_string_char__Myptr(msString_s* self);
char* std__allocator_char__allocate(uint32_t count, const void* hint);
char* std__Traits_helper__copy_s(char* dst, uint32_t dstSize, const char* src, uint32_t count);
char* std__Traits_helper__move_s(char* dst, uint32_t dstSize, const char* src, uint32_t count);
uint32_t std__char_traits_char__length(const char* text);
void std__char_traits_char__assign(char* dst, const char* src);
void std__swap_char(char* a, char* b);

// ---------------------------------------------------------------------------------------------------------------------
// Exceptions

struct msException_s;

// An exception class's vtable: its deleting destructor, what() and _Doraise.
using msExceptionDeletingDtor = msException_s* (*)(msException_s* self, uint32_t flags);
using msExceptionWhat = const char* (*)(const msException_s* self);
using msExceptionDoRaise = void (*)(const msException_s* self);

struct msExceptionFuncs_s {
  Fn<msExceptionDeletingDtor> deletingDtor;
  Fn<msExceptionWhat> what;
  Fn<msExceptionDoRaise> doRaise;
};

// stdext::exception (8): its vtable and the text what() gives.
struct msException_s {
  Ptr<const msExceptionFuncs_s> vtable;
  Ptr<const char> text;
};

// std::logic_error and the errors derived from it (36): the message after the exception.
struct msLogicError_s {
  msException_s base;
  msString_s message;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(msException_s) == 8 && sizeof(msLogicError_s) == 36);
#endif

// The vtables (the guest's 0x82113F68 stdext::exception, 0x82113F74 bad_alloc, 0x82113F80 logic_error and 0x82113F8C
// length_error), built on first use.
const msExceptionFuncs_s* ExceptionFuncs();
const msExceptionFuncs_s* BadAllocFuncs();
const msExceptionFuncs_s* LogicErrorFuncs();
const msExceptionFuncs_s* LengthErrorFuncs();

msException_s* stdext__exception__scalar_deleting_dtor(msException_s* self, uint32_t flags);
void stdext__bad_alloc___Doraise(const msException_s* self);
[[noreturn]] void stdext__exception___Raise(const msException_s* self);
msLogicError_s* std__logic_error__logic_error(msLogicError_s* self, const msString_s* message);
void std__logic_error__dtor(msLogicError_s* self);
msLogicError_s* std__logic_error__vector_deleting_dtor(msLogicError_s* self, uint32_t flags);
const char* std__logic_error__what(const msLogicError_s* self);
msLogicError_s* std__length_error__length_error(msLogicError_s* self, const msString_s* message);
void std__length_error__dtor(msLogicError_s* self);
msLogicError_s* std__length_error__vector_deleting_dtor(msLogicError_s* self, uint32_t flags);

// A container that grew too long (or was handed a bad iterator) raises a std::length_error with text. Never returns.
[[noreturn]] void RaiseLengthError(const char* text);

// ---------------------------------------------------------------------------------------------------------------------
// Allocators: where a container's nodes and storage come from. The game's containers use operator new; fwaudio's use
// the audio system's allocator (fwaudio_types.h).

struct NewAllocator {
  static void* Allocate(uint32_t bytes) { return detip::native::Allocate(bytes); }
  static void Free(void* block) { detip::native::Free(block); }
};

// ---------------------------------------------------------------------------------------------------------------------
// Elements: copied in and destroyed as the guest's containers do, a string through its own constructor and destructor
// and anything else as plain data.

template <typename T>
void ConstructElement(T* at, const T& from) {
  ::new (static_cast<void*>(at)) T(from);
}

inline void ConstructElement(msString_s* at, const msString_s& from) {
  std__basic_string_char__basic_string_copy(at, &from);
}

template <typename T>
void DestroyElement(T& element) {
  static_assert(std::is_trivially_destructible_v<T>);
  (void)element;
}

inline void DestroyElement(msString_s& element) {
  std__basic_string_char__dtor(&element);
}

// ---------------------------------------------------------------------------------------------------------------------
// std::map and std::set (a set's nodes carry msNoValue)

struct msNoValue {};

inline constexpr uint8_t kRed = 0;
inline constexpr uint8_t kBlack = 1;

template <typename K, typename V>
struct msTreeNode_s {
  Ptr<msTreeNode_s> left;
  Ptr<msTreeNode_s> parent;
  Ptr<msTreeNode_s> right;
  K key;
  V value;
  uint8_t colour;
  uint8_t isNil;
};

template <typename K, typename V, typename A>
struct msMap_s {
  using Key = K;
  using Value = V;
  using Allocator = A;
  using Node = msTreeNode_s<K, V>;

  uint32_t proxy;
  Ptr<Node> head;
  uint32_t size;
};

// An iterator: the map and the node.
template <typename Map>
struct msMapIterator_s {
  Map* container;
  typename Map::Node* node;
};

// What insert gives: the node and whether it was made.
template <typename Map>
struct msMapInsertResult_s {
  msMapIterator_s<Map> it;
  bool inserted;
};

// The key order: words and pointers unsigned, signed words signed, strings by their characters.
template <typename K>
bool KeyLess(const K& a, const K& b) {
  if constexpr (std::is_pointer_v<K>) {
    return reinterpret_cast<uintptr_t>(a) < reinterpret_cast<uintptr_t>(b);
  } else {
    return a < b;
  }
}

template <typename T>
bool KeyLess(const Ptr<T>& a, const Ptr<T>& b) {
  return reinterpret_cast<uintptr_t>(a.get()) < reinterpret_cast<uintptr_t>(b.get());
}

// basic_string::compare: the characters of the shorter length as unsigned bytes, then the lengths.
inline int32_t StringCompare(const msString_s* a, const msString_s* b) {
  const uint32_t count = std::min(b->size, a->size);
  const int32_t difference = count == 0 ? 0 : std::memcmp(StringData(a), StringData(b), count);
  if (difference != 0) {
    return difference;
  }
  return a->size < b->size ? -1 : (a->size != b->size ? 1 : 0);
}

inline bool KeyLess(const msString_s& a, const msString_s& b) {
  return StringCompare(&a, &b) < 0;
}

namespace tree {

template <typename Node>
bool IsNil(const Node* node) {
  return node->isNil != 0;
}

// The leftmost and rightmost nodes under node.
template <typename Node>
Node* Min(Node* node) {
  while (!IsNil(node->left.get())) {
    node = node->left;
  }
  return node;
}

template <typename Node>
Node* Max(Node* node) {
  while (!IsNil(node->right.get())) {
    node = node->right;
  }
  return node;
}

// _Buynode() of the head: a black node with null links, the nil byte cleared (the caller sets it).
template <typename Map>
typename Map::Node* BuyHead() {
  using Node = typename Map::Node;
  Node* node = static_cast<Node*>(Map::Allocator::Allocate(sizeof(Node)));
  node->left = nullptr;
  node->parent = nullptr;
  node->right = nullptr;
  node->isNil = 0;
  node->colour = kBlack;
  return node;
}

// _Init(): an empty map, its head linked to itself.
template <typename Map>
void Construct(Map* map) {
  typename Map::Node* head = BuyHead<Map>();
  map->head = head;
  head->isNil = 1;
  map->head->parent = map->head;
  map->head->left = map->head;
  map->head->right = map->head;
  map->size = 0;
}

// _Buynode(left, parent, right, value, colour): a node for the value (its key and value copied in).
template <typename Map>
typename Map::Node* BuyNode(typename Map::Node* left, typename Map::Node* parent, typename Map::Node* right, const typename Map::Key& key, const typename Map::Value& value, uint8_t colour) {
  using Node = typename Map::Node;
  Node* node = static_cast<Node*>(Map::Allocator::Allocate(sizeof(Node)));
  if (node != nullptr) {
    node->left = left;
    node->parent = parent;
    node->right = right;
    ConstructElement(&node->key, key);
    ConstructElement(&node->value, value);
    node->colour = colour;
    node->isNil = 0;
  }
  return node;
}

// _Lrotate(where): where's right child put in its place, where as its left child.
template <typename Map>
void RotateLeft(Map* map, typename Map::Node* where) {
  typename Map::Node* pivot = where->right;
  where->right = pivot->left;
  if (!IsNil(pivot->left.get())) {
    pivot->left->parent = where;
  }
  pivot->parent = where->parent;
  if (where == map->head->parent.get()) {
    map->head->parent = pivot;
  } else if (where == where->parent->left.get()) {
    where->parent->left = pivot;
  } else {
    where->parent->right = pivot;
  }
  pivot->left = where;
  where->parent = pivot;
}

// _Rrotate(where): where's left child put in its place, where as its right child.
template <typename Map>
void RotateRight(Map* map, typename Map::Node* where) {
  typename Map::Node* pivot = where->left;
  where->left = pivot->right;
  if (!IsNil(pivot->right.get())) {
    pivot->right->parent = where;
  }
  pivot->parent = where->parent;
  if (where == map->head->parent.get()) {
    map->head->parent = pivot;
  } else if (where == where->parent->right.get()) {
    where->parent->right = pivot;
  } else {
    where->parent->left = pivot;
  }
  pivot->right = where;
  where->parent = pivot;
}

// const_iterator::_Inc: the next node (the head after the last).
template <typename Node>
Node* Next(Node* node) {
  if (IsNil(node)) {
    IteratorTrap();
    return node;
  }
  if (!IsNil(node->right.get())) {
    return Min(node->right.get());
  }
  Node* parent = node->parent;
  while (!IsNil(parent) && node == parent->right.get()) {
    node = parent;
    parent = parent->parent;
  }
  return parent;
}

// const_iterator::_Dec: the previous node (the last from the head).
template <typename Node>
Node* Previous(Node* node) {
  if (IsNil(node)) {
    return node->right;
  }
  if (!IsNil(node->left.get())) {
    return Max(node->left.get());
  }
  Node* parent = node->parent;
  while (!IsNil(parent) && node == parent->left.get()) {
    node = parent;
    parent = parent->parent;
  }
  if (IsNil(node)) {
    IteratorTrap();
  }
  return parent;
}

// _Insert(addLeft, where, key, value): a red node linked in left or right of where (as the root when where is the
// head), the head's leftmost and rightmost kept, then the tree rebalanced. The new node.
template <typename Map>
typename Map::Node* InsertNode(Map* map, bool addLeft, typename Map::Node* where, const typename Map::Key& key, const typename Map::Value& value) {
  using Node = typename Map::Node;
  if (map->size >= kMapMaxSize) {
    RaiseLengthError(kMapTooLongText);
  }
  Node* node = BuyNode<Map>(map->head, where, map->head, key, value, kRed);
  ++map->size;
  if (where == map->head.get()) {
    map->head->parent = node;
    map->head->left = node;
    map->head->right = node;
  } else if (addLeft) {
    where->left = node;
    if (where == map->head->left.get()) {
      map->head->left = node;
    }
  } else {
    where->right = node;
    if (where == map->head->right.get()) {
      map->head->right = node;
    }
  }
  Node* x = node;
  while (x->parent->colour == kRed) {
    Node* parent = x->parent;
    Node* grandparent = parent->parent;
    if (parent == grandparent->left.get()) {
      Node* uncle = grandparent->right;
      if (uncle->colour == kRed) {
        parent->colour = kBlack;
        uncle->colour = kBlack;
        grandparent->colour = kRed;
        x = grandparent;
        continue;
      }
      if (x == parent->right.get()) {
        x = parent;
        RotateLeft(map, x);
      }
      x->parent->colour = kBlack;
      x->parent->parent->colour = kRed;
      RotateRight(map, x->parent->parent.get());
    } else {
      Node* uncle = grandparent->left;
      if (uncle->colour == kRed) {
        parent->colour = kBlack;
        uncle->colour = kBlack;
        grandparent->colour = kRed;
        x = grandparent;
        continue;
      }
      if (x == parent->left.get()) {
        x = parent;
        RotateRight(map, x);
      }
      x->parent->colour = kBlack;
      x->parent->parent->colour = kRed;
      RotateLeft(map, x->parent->parent.get());
    }
  }
  map->head->parent->colour = kBlack;
  return node;
}

// insert(key, value): the node of the key, made when the map has none.
template <typename Map>
msMapInsertResult_s<Map> InsertUnique(Map* map, const typename Map::Key& key, const typename Map::Value& value) {
  using Node = typename Map::Node;
  Node* where = map->head;
  bool addLeft = true;
  for (Node* node = map->head->parent; !IsNil(node);) {
    where = node;
    addLeft = KeyLess(key, node->key);
    node = addLeft ? node->left.get() : node->right.get();
  }
  Node* candidate = where;
  if (addLeft) {
    if (where == map->head->left.get()) {
      return {{map, InsertNode(map, true, where, key, value)}, true};
    }
    candidate = Previous(where);
  }
  if (KeyLess(candidate->key, key)) {
    return {{map, InsertNode(map, addLeft, where, key, value)}, true};
  }
  return {{map, candidate}, false};
}

// lower_bound(key): the first node not less than the key, or the head.
template <typename Map>
typename Map::Node* LowerBound(const Map* map, const typename Map::Key& key) {
  using Node = typename Map::Node;
  Node* where = map->head;
  for (Node* node = map->head->parent; !IsNil(node);) {
    if (KeyLess(node->key, key)) {
      node = node->right;
    } else {
      where = node;
      node = node->left;
    }
  }
  return where;
}

// find(key): the key's node, or the head.
template <typename Map>
typename Map::Node* Find(const Map* map, const typename Map::Key& key) {
  typename Map::Node* where = LowerBound(map, key);
  if (where == map->head.get() || KeyLess(key, where->key)) {
    return map->head;
  }
  return where;
}

// operator[](key): the key's value, inserted with a cleared value when the map has none.
template <typename Map>
typename Map::Value* Index(Map* map, const typename Map::Key& key) {
  typename Map::Node* where = LowerBound(map, key);
  if (where == map->head.get() || KeyLess(key, where->key)) {
    typename Map::Value cleared{};
    where = InsertUnique(map, key, cleared).it.node;
  }
  return &where->value;
}

// A node's key and value destroyed and the node freed.
template <typename Map>
void FreeNode(typename Map::Node* node) {
  DestroyElement(node->key);
  DestroyElement(node->value);
  Map::Allocator::Free(node);
}

// _Erase(node): the subtree under node freed, right subtrees first, then down the left side.
template <typename Map>
void EraseSubtree(Map* map, typename Map::Node* node) {
  while (!IsNil(node)) {
    EraseSubtree(map, node->right.get());
    typename Map::Node* left = node->left;
    FreeNode<Map>(node);
    node = left;
  }
}

// clear(): every node freed, the head linked to itself.
template <typename Map>
void Clear(Map* map) {
  EraseSubtree(map, map->head->parent.get());
  map->head->parent = map->head;
  map->size = 0;
  map->head->left = map->head;
  map->head->right = map->head;
}

// erase(where): the node unlinked, the tree rebalanced and the node freed. The node after it. Erasing the head raises
// the invalid iterator error.
template <typename Map>
typename Map::Node* EraseNode(Map* map, typename Map::Node* erased) {
  using Node = typename Map::Node;
  if (IsNil(erased)) {
    RaiseLengthError(kInvalidMapIteratorText);
  }
  Node* const next = Next(erased);
  Node* fix = nullptr;
  Node* fixParent = nullptr;
  Node* successor = erased;
  if (IsNil(erased->left.get())) {
    fix = erased->right;
  } else if (IsNil(erased->right.get())) {
    fix = erased->left;
  } else {
    successor = next;
    fix = successor->right;
  }
  if (successor == erased) {
    fixParent = erased->parent;
    if (!IsNil(fix)) {
      fix->parent = fixParent;
    }
    if (map->head->parent.get() == erased) {
      map->head->parent = fix;
    } else if (fixParent->left.get() == erased) {
      fixParent->left = fix;
    } else {
      fixParent->right = fix;
    }
    if (map->head->left.get() == erased) {
      map->head->left = IsNil(fix) ? fixParent : Min(fix);
    }
    if (map->head->right.get() == erased) {
      map->head->right = IsNil(fix) ? fixParent : Max(fix);
    }
  } else {
    erased->left->parent = successor;
    successor->left = erased->left;
    if (successor == erased->right.get()) {
      fixParent = successor;
    } else {
      fixParent = successor->parent;
      if (!IsNil(fix)) {
        fix->parent = fixParent;
      }
      fixParent->left = fix;
      successor->right = erased->right;
      erased->right->parent = successor;
    }
    if (map->head->parent.get() == erased) {
      map->head->parent = successor;
    } else if (erased->parent->left.get() == erased) {
      erased->parent->left = successor;
    } else {
      erased->parent->right = successor;
    }
    successor->parent = erased->parent;
    const uint8_t colour = erased->colour;
    erased->colour = successor->colour;
    successor->colour = colour;
  }
  if (erased->colour == kBlack) {
    for (; fix != map->head->parent.get() && fix->colour == kBlack; fixParent = fix->parent) {
      if (fix == fixParent->left.get()) {
        Node* sibling = fixParent->right;
        if (sibling->colour == kRed) {
          sibling->colour = kBlack;
          fixParent->colour = kRed;
          RotateLeft(map, fixParent);
          sibling = fixParent->right;
        }
        if (IsNil(sibling)) {
          fix = fixParent;
        } else if (sibling->left->colour == kBlack && sibling->right->colour == kBlack) {
          sibling->colour = kRed;
          fix = fixParent;
        } else {
          if (sibling->right->colour == kBlack) {
            sibling->left->colour = kBlack;
            sibling->colour = kRed;
            RotateRight(map, sibling);
            sibling = fixParent->right;
          }
          sibling->colour = fixParent->colour;
          fixParent->colour = kBlack;
          sibling->right->colour = kBlack;
          RotateLeft(map, fixParent);
          break;
        }
      } else {
        Node* sibling = fixParent->left;
        if (sibling->colour == kRed) {
          sibling->colour = kBlack;
          fixParent->colour = kRed;
          RotateRight(map, fixParent);
          sibling = fixParent->left;
        }
        if (IsNil(sibling)) {
          fix = fixParent;
        } else if (sibling->right->colour == kBlack && sibling->left->colour == kBlack) {
          sibling->colour = kRed;
          fix = fixParent;
        } else {
          if (sibling->left->colour == kBlack) {
            sibling->right->colour = kBlack;
            sibling->colour = kRed;
            RotateLeft(map, sibling);
            sibling = fixParent->left;
          }
          sibling->colour = fixParent->colour;
          fixParent->colour = kBlack;
          sibling->left->colour = kBlack;
          RotateRight(map, fixParent);
          break;
        }
      }
    }
    fix->colour = kBlack;
  }
  FreeNode<Map>(erased);
  if (map->size != 0) {
    --map->size;
  }
  return next;
}

// erase(first, last): the nodes from first up to last erased (all at once when the range is the whole map). last.
template <typename Map>
typename Map::Node* EraseRange(Map* map, typename Map::Node* first, typename Map::Node* last) {
  if (first == map->head->left.get() && last == map->head.get()) {
    Clear(map);
    return map->head->left;
  }
  while (first != last) {
    typename Map::Node* current = first;
    first = Next(first);
    EraseNode(map, current);
  }
  return first;
}

// ~map(): every node erased, the head freed.
template <typename Map>
void Destroy(Map* map) {
  EraseRange(map, map->head->left.get(), map->head.get());
  Map::Allocator::Free(map->head.get());
  map->head = nullptr;
  map->size = 0;
}

}  // namespace tree

// ---------------------------------------------------------------------------------------------------------------------
// std::list

inline constexpr uint32_t kListMaxSize = 0x00E07038;  // the request list's max_size (its 292 byte value)

template <typename T>
struct msListNode_s {
  Ptr<msListNode_s> next;
  Ptr<msListNode_s> prev;
  T value;
};

template <typename T, typename A>
struct msList_s {
  using Value = T;
  using Allocator = A;
  using Node = msListNode_s<T>;

  uint32_t proxy;
  Ptr<Node> head;
  uint32_t size;
};

namespace list {

// The head node linked to itself and an empty list.
template <typename List>
void Construct(List* list) {
  using Node = typename List::Node;
  Node* head = static_cast<Node*>(List::Allocator::Allocate(sizeof(Node)));
  head->next = head;
  head->prev = head;
  list->head = head;
  list->size = 0;
}

// _Insert(where, value): a node holding a copy of value linked in before where.
template <typename List>
typename List::Node* Insert(List* list, typename List::Node* where, const typename List::Value& value, uint32_t maxSize) {
  using Node = typename List::Node;
  Node* prev = where->prev;
  Node* node = static_cast<Node*>(List::Allocator::Allocate(sizeof(Node)));
  node->next = where;
  node->prev = prev;
  ConstructElement(&node->value, value);
  if (maxSize - list->size < 1) {
    RaiseLengthError(kListTooLongText);
  }
  ++list->size;
  where->prev = node;
  node->prev->next = node;
  return node;
}

// erase(where): the node unlinked and freed (nothing for the head). The node after it.
template <typename List>
typename List::Node* Erase(List* list, typename List::Node* where) {
  if (where == list->head.get()) {
    IteratorTrap();
  }
  typename List::Node* next = where->next;
  if (where != list->head.get()) {
    where->prev->next = where->next;
    where->next->prev = where->prev;
    DestroyElement(where->value);
    List::Allocator::Free(where);
    --list->size;
  }
  return next;
}

// ~list(): every node freed, then the head.
template <typename List>
void Destroy(List* list) {
  typename List::Node* node = list->head->next;
  list->head->next = list->head;
  list->head->prev = list->head;
  list->size = 0;
  while (node != list->head.get()) {
    typename List::Node* next = node->next;
    DestroyElement(node->value);
    List::Allocator::Free(node);
    node = next;
  }
  List::Allocator::Free(list->head.get());
  list->head = nullptr;
}

}  // namespace list

// ---------------------------------------------------------------------------------------------------------------------
// std::vector

template <typename T, typename A>
struct msVector_s {
  using Value = T;
  using Allocator = A;

  uint32_t proxy;
  Ptr<T> first;
  Ptr<T> last;
  Ptr<T> end;
};

// An iterator: the vector and the element.
template <typename Vector>
struct msVectorIterator_s {
  Vector* container;
  typename Vector::Value* element;
};

namespace vector {

// size(): 0 without storage.
template <typename Vector>
uint32_t Size(const Vector* self) {
  return self->first ? static_cast<uint32_t>(self->last.get() - self->first.get()) : 0;
}

// capacity(): 0 without storage.
template <typename Vector>
uint32_t Capacity(const Vector* self) {
  return self->first ? static_cast<uint32_t>(self->end.get() - self->first.get()) : 0;
}

// max_size(): the most elements of the guest's size that fit 4 GB.
template <typename Vector>
constexpr uint32_t MaxSize(uint32_t guestElementSize) {
  return 0xFFFFFFFFu / guestElementSize;
}

// _Buy(count): storage for count elements, none for 0. Whether there is storage.
template <typename Vector>
bool Buy(Vector* self, uint32_t count, uint32_t maxSize) {
  using T = typename Vector::Value;
  self->first = nullptr;
  self->last = nullptr;
  self->end = nullptr;
  if (count == 0) {
    return false;
  }
  if (count > maxSize) {
    RaiseLengthError(kVectorTooLongText);
  }
  T* storage = static_cast<T*>(Vector::Allocator::Allocate(count * static_cast<uint32_t>(sizeof(T))));
  self->first = storage;
  self->last = storage;
  self->end = storage + count;
  return true;
}

// _Destroy(first, last): each element destroyed.
template <typename T>
void DestroyRange(T* first, T* last) {
  for (; first != last; ++first) {
    DestroyElement(*first);
  }
}

// _Tidy(): the elements destroyed and the storage freed.
template <typename Vector>
void Tidy(Vector* self) {
  if (self->first) {
    DestroyRange(self->first.get(), self->last.get());
    Vector::Allocator::Free(self->first.get());
  }
  self->first = nullptr;
  self->last = nullptr;
  self->end = nullptr;
}

// vector(other): a copy.
template <typename Vector>
void Copy(Vector* self, const Vector* other, uint32_t maxSize) {
  if (Buy(self, Size(other), maxSize)) {
    typename Vector::Value* dst = self->first;
    for (const typename Vector::Value* src = other->first; src != other->last.get(); ++src, ++dst) {
      ConstructElement(dst, *src);
    }
    self->last = dst;
  }
}

// An element assigned (for a string, through its assign).
template <typename T>
void AssignElement(T* dst, const T& src) {
  if constexpr (std::is_same_v<T, msString_s>) {
    std__basic_string_char__assign_basic_string_uint_uint(dst, &src, 0, kNpos);
  } else {
    *dst = src;
  }
}

// _Insert_n(where, count, value): count copies of value inserted before where, the storage grown by half (or to fit)
// when it is full. The value is copied first, since it may live in the vector itself. The index where they went.
template <typename Vector>
uint32_t InsertN(Vector* self, typename Vector::Value* where, uint32_t count, const typename Vector::Value& value, uint32_t maxSize) {
  using T = typename Vector::Value;
  const uint32_t index = self->first ? static_cast<uint32_t>(where - self->first.get()) : 0;
  if (count == 0) {
    return index;
  }
  T temp;
  ConstructElement(&temp, value);
  const uint32_t capacity = Capacity(self);
  if (maxSize - Size(self) < count) {
    RaiseLengthError(kVectorTooLongText);
  }
  if (capacity < Size(self) + count) {
    const uint32_t half = capacity >> 1;
    uint32_t grown = maxSize - half < capacity ? 0 : capacity + half;
    if (grown < Size(self) + count) {
      grown = Size(self) + count;
    }
    T* storage = static_cast<T*>(Vector::Allocator::Allocate(grown * static_cast<uint32_t>(sizeof(T))));
    T* dst = storage;
    for (T* src = self->first; src != where; ++src, ++dst) {
      ConstructElement(dst, *src);
    }
    for (uint32_t i = 0; i < count; ++i, ++dst) {
      ConstructElement(dst, temp);
    }
    for (T* src = where; src != self->last.get(); ++src, ++dst) {
      ConstructElement(dst, *src);
    }
    const uint32_t newCount = Size(self) + count;
    if (self->first) {
      DestroyRange(self->first.get(), self->last.get());
      Vector::Allocator::Free(self->first.get());
    }
    self->first = storage;
    self->end = storage + grown;
    self->last = storage + newCount;
  } else if (static_cast<uint32_t>(self->last.get() - where) < count) {
    // The copies reach past the end: the elements after where move up, the copies fill the gap past the old end, then
    // the moved elements' old places are assigned.
    T* end = self->last;
    T* dst = where + count;
    for (T* src = where; src != end; ++src, ++dst) {
      ConstructElement(dst, *src);
    }
    T* fill = end;
    for (uint32_t i = 0; i < count - static_cast<uint32_t>(end - where); ++i, ++fill) {
      ConstructElement(fill, temp);
    }
    self->last = end + count;
    for (T* slot = where; slot != end; ++slot) {
      AssignElement(slot, temp);
    }
  } else {
    // The copies fit before the end: the last count elements copied past the end, the rest moved back, then the gap
    // assigned.
    T* end = self->last;
    T* tail = end - count;
    T* dst = end;
    for (T* src = tail; src != end; ++src, ++dst) {
      ConstructElement(dst, *src);
    }
    self->last = dst;
    for (T *src = tail, *back = end; src != where;) {
      --src;
      --back;
      AssignElement(back, *src);
    }
    for (T* slot = where; slot != where + count; ++slot) {
      AssignElement(slot, temp);
    }
  }
  DestroyElement(temp);
  return index;
}

// insert(where, value): one element inserted before where. The element.
template <typename Vector>
typename Vector::Value* Insert(Vector* self, typename Vector::Value* where, const typename Vector::Value& value, uint32_t maxSize) {
  const uint32_t index = InsertN(self, where, 1, value, maxSize);
  return self->first.get() + index;
}

// push_back(value): the element appended, through insert at the end when the storage is full.
template <typename Vector>
void PushBack(Vector* self, const typename Vector::Value& value, uint32_t maxSize) {
  if (self->first && Size(self) < Capacity(self)) {
    ConstructElement(self->last.get(), value);
    ++self->last;
    return;
  }
  Insert(self, self->last.get(), value, maxSize);
}

// reserve(count): storage for at least count elements, the elements moved over.
template <typename Vector>
void Reserve(Vector* self, uint32_t count, uint32_t maxSize) {
  using T = typename Vector::Value;
  if (count > maxSize) {
    RaiseLengthError(kVectorTooLongText);
  }
  if (Capacity(self) >= count) {
    return;
  }
  T* storage = static_cast<T*>(Vector::Allocator::Allocate(count * static_cast<uint32_t>(sizeof(T))));
  T* dst = storage;
  for (T* src = self->first; src != self->last.get(); ++src, ++dst) {
    ConstructElement(dst, *src);
  }
  const uint32_t size = Size(self);
  if (self->first) {
    DestroyRange(self->first.get(), self->last.get());
    Vector::Allocator::Free(self->first.get());
  }
  self->first = storage;
  self->end = storage + count;
  self->last = storage + size;
}

// erase(first, last): the elements of [first, last) taken out, the rest moved down. first.
template <typename Vector>
typename Vector::Value* EraseRange(Vector* self, typename Vector::Value* first, typename Vector::Value* last) {
  using T = typename Vector::Value;
  if (first != last) {
    T* dst = first;
    for (T* src = last; src != self->last.get(); ++src, ++dst) {
      AssignElement(dst, *src);
    }
    DestroyRange(dst, self->last.get());
    self->last = dst;
  }
  return first;
}

// erase(where): one element taken out. where.
template <typename Vector>
typename Vector::Value* Erase(Vector* self, typename Vector::Value* where) {
  return EraseRange(self, where, where + 1);
}

// clear(): every element taken out, the storage kept.
template <typename Vector>
void Clear(Vector* self) {
  EraseRange(self, self->first.get(), self->last.get());
}

}  // namespace vector

}  // namespace detip::native::msstd
