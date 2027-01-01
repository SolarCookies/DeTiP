// audiosystem_std, native (the library code of stage 1 lib/fwaudio/audiosystem.cpp): the std::map<std::string, float>
// of the global variables (its tree code), the cue info map's _Advance, and std::string's compare, operator< and the
// two appends, on the shared code of fwaudio_std.h. The cue maps' find, _Buynode and _Init, folded for every map of
// words, are templates in audiosystem.h.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "lib/fwaudio/audiosystem.h"
#include "lib/fwaudio/sourcemanager.h"

namespace detip::native::msstd {

// std::char_traits<char>::compare(a, b, count): the difference of the first bytes that differ (as unsigned bytes), 0
// when none do.
int32_t std__char_traits_char__compare(const char* a, const char* b, uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) {
    const int32_t difference = static_cast<int32_t>(static_cast<uint8_t>(a[i])) - static_cast<int32_t>(static_cast<uint8_t>(b[i]));
    if (difference != 0) {
      return difference;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82A4A388, std__char_traits_char__compare);

// std::string::compare(self, offset, count, text, length): the part of the string from offset (at most count
// characters) against length characters of text: below 0, 0 or above 0. The out of range error for an offset past the
// end.
int32_t std__basic_string_char__compare(const msString_s* self, uint32_t offset, uint32_t count, const char* text, uint32_t length) {
  if (self->size < offset) {
    RaiseLengthError(kStringOutOfRangeText);
  }
  const uint32_t available = self->size - offset;
  count = std::min(count, available);
  const uint32_t compared = std::min(length, count);
  const int32_t result = std__char_traits_char__compare(StringData(self) + offset, text, compared);
  if (result != 0) {
    return result;
  }
  if (count < length) {
    return -1;
  }
  return length != count ? 1 : 0;
}
DETIP_NATIVE(sub_82A4AF10, std__basic_string_char__compare);

// std::operator<(a, b) of strings: whether a sorts before b.
bool std__operator__char_string(const msString_s* a, const msString_s* b) {
  return std__basic_string_char__compare(a, 0, a->size, StringData(b), b->size) < 0;
}
DETIP_NATIVE(sub_82A4B610, std__operator__char_string);

// std::string::append(self, other, offset, count): up to count characters of other from offset appended. The out of
// range error for an offset past its end, the too long error when the result would be too long. Returns self.
msString_s* std__basic_string_char__append_string_uint(msString_s* self, const msString_s* other, uint32_t offset, uint32_t count) {
  if (other->size < offset) {
    RaiseLengthError(kStringOutOfRangeText);
  }
  const uint32_t available = other->size - offset;
  count = std::min(count, available);
  const uint32_t size = self->size;
  if (!(~size > count) || size + count < size) {
    RaiseLengthError(kStringTooLongText);
  }
  if (count == 0) {
    return self;
  }
  const uint32_t grown = self->size + count;
  if (!std__basic_string_char___Grow(self, grown, false)) {
    return self;
  }
  std__Traits_helper__copy_s(StringData(self) + self->size, self->reserved - self->size, StringData(other) + offset, count);
  self->size = grown;
  StringData(self)[grown] = 0;
  return self;
}
DETIP_NATIVE(sub_82A4BB68, std__basic_string_char__append_string_uint);

// std::string::append(self, text, count): count characters of text appended. Text inside the string itself goes
// through append of a part of the string; the too long error when the result would be too long. Returns self.
msString_s* std__basic_string_char__append_charPtr_uint(msString_s* self, const char* text, uint32_t count) {
  const char* begin = StringData(self);
  if (text >= begin && StringData(self) + self->size > text) {
    return std__basic_string_char__append_string_uint(self, self, static_cast<uint32_t>(text - StringData(self)), count);
  }
  const uint32_t size = self->size;
  if (!(~size > count) || size + count < size) {
    RaiseLengthError(kStringTooLongText);
  }
  if (count == 0) {
    return self;
  }
  const uint32_t grown = self->size + count;
  if (!std__basic_string_char___Grow(self, grown, false)) {
    return self;
  }
  std__Traits_helper__copy_s(StringData(self) + self->size, self->reserved - self->size, text, count);
  self->size = grown;
  StringData(self)[grown] = 0;
  return self;
}
DETIP_NATIVE(sub_82A4BE00, std__basic_string_char__append_charPtr_uint);

// std::operator+(result, left, right): a copy of the string left with the text right appended, made at result through
// a temporary. Returns result.
msString_s* std__operator_plus_char(msString_s* result, const msString_s* left, const char* right) {
  msString_s joined;
  std__basic_string_char__basic_string_copy(&joined, left);
  std__basic_string_char__append_charPtr_uint(&joined, right, static_cast<uint32_t>(std::strlen(right)));
  std__basic_string_char__basic_string_copy(result, &joined);
  std__basic_string_char___Tidy(&joined, true, 0);
  return result;
}
DETIP_NATIVE(sub_82A4C6B8, std__operator_plus_char);

}  // namespace detip::native::msstd

namespace detip::native::fwaudio {

namespace {

// The most names the global variable map holds (max_size).
constexpr uint32_t kMaxGlobalVariables = 0x07FFFFFE;

// The value operator[] gives a new name (0x820941D8).
constexpr float kNewVariableValue = 0.0f;

// std::operator< on two names, as the tree code tests it.
bool NameLess(const msstd::msString_s& a, const msstd::msString_s& b) {
  return msstd::std__operator__char_string(&a, &b);
}

// _Insert at where, left of it or right: the iterator to the new node.
audioGlobalVariableIterator_s InsertAt(audioGlobalVariableMap_s* map, bool addLeft, audioGlobalVariableNode_s* where, const audioGlobalVariablePair_s* value) {
  audioGlobalVariableIterator_s inserted;
  std__Tree_string_float___Insert(&inserted, map, addLeft, where, value);
  return inserted;
}

}  // namespace

// std::_Tree::const_iterator::_Dec(it) of the global variable map: the previous node (the last from the head).
void std__Tree_string_float__const_iterator___Dec(audioGlobalVariableIterator_s* it) {
  it->node = msstd::tree::Previous(it->node);
}
DETIP_NATIVE(sub_82A4ABB8, std__Tree_string_float__const_iterator___Dec);

// std::_Tree::const_iterator::_Inc(it) of the global variable map: the next node (the head after the last).
void std__Tree_string_float__const_iterator___Inc(audioGlobalVariableIterator_s* it) {
  it->node = msstd::tree::Next(it->node);
}
DETIP_NATIVE(sub_82A4AC70, std__Tree_string_float__const_iterator___Inc);

// std::_Tree::_Lrotate(map, node) of the global variable map.
void std__Tree_string_float___Lrotate(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* node) {
  msstd::tree::RotateLeft(map, node);
}
DETIP_NATIVE(sub_82A4AD00, std__Tree_string_float___Lrotate);

// std::_Tree::_Rrotate(map, node) of the global variable map.
void std__Tree_string_float___Rrotate(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* node) {
  msstd::tree::RotateRight(map, node);
}
DETIP_NATIVE(sub_82A4AD68, std__Tree_string_float___Rrotate);

// std::_Tree::_Buynode() of the global variable map: its head.
audioGlobalVariableNode_s* std__Tree_string_float___Buynode() {
  return msstd::tree::BuyHead<audioGlobalVariableMap_s>();
}
DETIP_NATIVE(sub_82A4ADD0, std__Tree_string_float___Buynode);

// std::_Advance(it, count) of the cue info map: the iterator stepped count nodes forward, or back for a negative count.
void std__Advance__Tree_uint_AudioCueInfo_cPtr_const_iterator_int(audioCueInfoIterator_s* it, int32_t count) {
  for (; count > 0; --count) {
    std__Tree_IXACTCuePtr_AudioCueInstance_cPtr__const_iterator___Inc(it);
  }
  for (; count < 0; ++count) {
    std_Tree_const_iterator_Dec(it);
  }
}
DETIP_NATIVE(sub_82A4AEA8, std__Advance__Tree_uint_AudioCueInfo_cPtr_const_iterator_int);

// std::_Tree::_Init(map) of the global variable map: an empty map, its head linked to itself.
void std__Tree_int_map_int_AudioPathManager_c_NodeInfoPtrPtr___Init(audioGlobalVariableMap_s* map) {
  msstd::tree::Construct(map);
}
DETIP_NATIVE(sub_82A4AFE8, std__Tree_int_map_int_AudioPathManager_c_NodeInfoPtrPtr___Init);

// std::_Tree::_Lbound(map, key) of the global variable map: the first node not sorting before the name, the head when
// none.
audioGlobalVariableNode_s* std__Tree_string_float___Lbound(const audioGlobalVariableMap_s* map, const msstd::msString_s* key) {
  audioGlobalVariableNode_s* result = map->head;
  for (audioGlobalVariableNode_s* node = map->head->parent; !msstd::tree::IsNil(node);) {
    if (NameLess(node->key, *key)) {
      node = node->right;
    } else {
      result = node;
      node = node->left;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82A4BB10, std__Tree_string_float___Lbound);

// std::_Tree::lower_bound(result, map, key) of the global variable map. Returns result.
audioGlobalVariableIterator_s* std__Tree_string_float__lower_bound(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, const msstd::msString_s* key) {
  *result = {map, std__Tree_string_float___Lbound(map, key)};
  return result;
}
DETIP_NATIVE(sub_82A4BDA0, std__Tree_string_float__lower_bound);

// std::_Tree::find(result, map, key) of the global variable map: the node of the name, the end when none. Returns
// result.
audioGlobalVariableIterator_s* std__Tree_string_float__find(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, const msstd::msString_s* key) {
  audioGlobalVariableIterator_s bound;
  std__Tree_string_float__lower_bound(&bound, map, key);
  if (bound.node == map->head.get() || NameLess(*key, bound.node->key)) {
    *result = {map, map->head};
  } else {
    *result = bound;
  }
  return result;
}
DETIP_NATIVE(sub_82A4BF48, std__Tree_string_float__find);

// std::_Tree::_Erase(map, node) of the global variable map: the subtree freed, right branches first, each name
// destroyed.
void std__Tree_string_float___Erase(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* node) {
  msstd::tree::EraseSubtree(map, node);
}
DETIP_NATIVE(sub_82A4BFD8, std__Tree_string_float___Erase);

// std::_Tree::clear(map) of the global variable map: every node freed and the head linked to itself.
void std__Tree_string_float__clear(audioGlobalVariableMap_s* map) {
  std__Tree_string_float___Erase(map, map->head->parent);
  map->head->parent = map->head;
  map->size = 0;
  map->head->left = map->head;
  map->head->right = map->head;
}
DETIP_NATIVE(sub_82A4C508, std__Tree_string_float__clear);

// std::_Tree::erase(result, map, first, last) of the global variable map: [first, last) erased one node at a time, or
// the whole map cleared when the range is all of it. Returns result.
audioGlobalVariableIterator_s* std__Tree_string_float__erase_it_it(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, audioGlobalVariableIterator_s first, audioGlobalVariableIterator_s last) {
  *result = {map, msstd::tree::EraseRange(map, first.node, last.node)};
  return result;
}
DETIP_NATIVE(sub_82A4C560, std__Tree_string_float__erase_it_it);

// std::_Tree::_Buynode(map, left, parent, right, value, colour) of the global variable map: a node holding a copy of
// the name and value pair.
audioGlobalVariableNode_s* std__Tree_string_float___Buynode_node_value_char(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* left, audioGlobalVariableNode_s* parent, audioGlobalVariableNode_s* right, const audioGlobalVariablePair_s* value, uint8_t colour) {
  (void)map;
  return msstd::tree::BuyNode<audioGlobalVariableMap_s>(left, parent, right, value->name, value->value, colour);
}
DETIP_NATIVE(sub_82A4C640, std__Tree_string_float___Buynode_node_value_char);

// std::_Tree::erase(result, map, where) of the global variable map: the node unlinked and the tree rebalanced, its
// name destroyed and the node freed; result is the iterator after it. Returns result.
audioGlobalVariableIterator_s* std__Tree_string_float__erase_it(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, audioGlobalVariableIterator_s where) {
  *result = {map, msstd::tree::EraseNode(map, where.node)};
  return result;
}
DETIP_NATIVE(sub_82A4C050, std__Tree_string_float__erase_it);

// std::_Tree::_Tidy(map) of the global variable map: every node erased, the head freed, the map left without one.
void std__Tree_string_float___Tidy(audioGlobalVariableMap_s* map) {
  audioGlobalVariableIterator_s erased;
  std__Tree_string_float__erase_it_it(&erased, map, {map, map->head->left}, {map, map->head});
  FwAllocator::Free(map->head.get());
  map->head = nullptr;
  map->size = 0;
}
DETIP_NATIVE(sub_82A4D7B0, std__Tree_string_float___Tidy);

// std::_Tree::_Insert(result, map, addLeft, where, value) of the global variable map: a node for a copy of the pair
// linked in at where. The too long error past the largest size. Returns result.
audioGlobalVariableIterator_s* std__Tree_string_float___Insert(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, bool addLeft, audioGlobalVariableNode_s* where, const audioGlobalVariablePair_s* value) {
  if (map->size >= kMaxGlobalVariables) {
    msstd::RaiseLengthError(msstd::kMapTooLongText);
  }
  *result = {map, msstd::tree::InsertNode(map, addLeft, where, value->name, value->value)};
  return result;
}
DETIP_NATIVE(sub_82A4D828, std__Tree_string_float___Insert);

// std::_Tree::insert(result, map, value) of the global variable map: the pair inserted unless its name is there. The
// result is the iterator to the name's node and whether it was inserted. Returns result.
audioGlobalVariableInsertResult_s* std__Tree_string_float__insert_value(audioGlobalVariableInsertResult_s* result, audioGlobalVariableMap_s* map, const audioGlobalVariablePair_s* value) {
  bool addLeft = true;
  audioGlobalVariableNode_s* where = map->head;
  for (audioGlobalVariableNode_s* node = where->parent; !msstd::tree::IsNil(node);) {
    where = node;
    addLeft = NameLess(value->name, node->key);
    node = addLeft ? node->left : node->right;
  }
  audioGlobalVariableIterator_s it = {map, where};
  if (addLeft) {
    if (where == map->head->left.get()) {
      *result = {InsertAt(map, true, where, value), true};
      return result;
    }
    std__Tree_string_float__const_iterator___Dec(&it);
  }
  if (NameLess(it.node->key, value->name)) {
    *result = {InsertAt(map, addLeft, where, value), true};
    return result;
  }
  *result = {it, false};
  return result;
}
DETIP_NATIVE(sub_82A4E340, std__Tree_string_float__insert_value);

// std::_Tree::insert(result, map, where, value) of the global variable map: the pair inserted right at the hint when it
// belongs there (before it, or after it), else by the plain insert. Next to the hint's node or its neighbour, it is
// linked in right of the left one when that has no right child, else left of the right one. Returns result.
audioGlobalVariableIterator_s* std__Tree_string_float__insert_it_value(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, audioGlobalVariableIterator_s where, const audioGlobalVariablePair_s* value) {
  const auto insertBetween = [&](audioGlobalVariableNode_s* left, audioGlobalVariableNode_s* right) {
    if (msstd::tree::IsNil(left->right.get())) {
      return std__Tree_string_float___Insert(result, map, false, left, value);
    }
    return std__Tree_string_float___Insert(result, map, true, right, value);
  };
  if (map->size == 0) {
    return std__Tree_string_float___Insert(result, map, true, map->head, value);
  }
  audioGlobalVariableNode_s* head = map->head;
  audioGlobalVariableNode_s* node = where.node;
  if (node == head->left.get()) {
    // Before the first node.
    if (NameLess(value->name, node->key)) {
      return std__Tree_string_float___Insert(result, map, true, node, value);
    }
  } else if (node == head) {
    // After the last node.
    if (NameLess(head->right->key, value->name)) {
      return std__Tree_string_float___Insert(result, map, false, map->head->right, value);
    }
  } else {
    // Just before the hint.
    if (NameLess(value->name, node->key)) {
      audioGlobalVariableIterator_s previous = where;
      std__Tree_string_float__const_iterator___Dec(&previous);
      if (NameLess(previous.node->key, value->name)) {
        return insertBetween(previous.node, node);
      }
    }
    // Just after the hint.
    if (NameLess(node->key, value->name)) {
      audioGlobalVariableIterator_s next = where;
      std__Tree_string_float__const_iterator___Inc(&next);
      if (next.node == map->head.get() || NameLess(value->name, next.node->key)) {
        return insertBetween(node, next.node);
      }
    }
  }
  audioGlobalVariableInsertResult_s inserted;
  std__Tree_string_float__insert_value(&inserted, map, value);
  *result = inserted.it;
  return result;
}
DETIP_NATIVE(sub_82A4E838, std__Tree_string_float__insert_it_value);

// std::map<string, float>::operator[](map, key): the value of the name, the name inserted with 0 first when it is not
// there.
float* std__map_string_float__operator_index(audioGlobalVariableMap_s* map, const msstd::msString_s* key) {
  audioGlobalVariableIterator_s it;
  std__Tree_string_float__lower_bound(&it, map, key);
  if (it.node == map->head.get() || NameLess(*key, it.node->key)) {
    audioGlobalVariablePair_s pair;
    msstd::std__basic_string_char__basic_string_copy(&pair.name, key);
    pair.value = kNewVariableValue;
    audioGlobalVariableIterator_s inserted;
    std__Tree_string_float__insert_it_value(&inserted, map, it, &pair);
    it = inserted;
    msstd::std__basic_string_char___Tidy(&pair.name, true, 0);
  }
  return &it.node->value;
}
DETIP_NATIVE(sub_82A4F490, std__map_string_float__operator_index);

}  // namespace detip::native::fwaudio
