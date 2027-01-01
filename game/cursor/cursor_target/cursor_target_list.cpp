// cursor_target_list, native: the cursor's lists of target avatars: nodes of 40 bytes (links, the avatar, the cursor
// that put it there, a position, a distance and a priority), added at the head or the tail, inserted by priority,
// removed and cleared (stage 1 game/cursor/cursor_target/cursor_target_list.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::cursor {

namespace {

// The list as the node before its first: its first two words are a node's links.
cursorTargetListNode_s* AsNode(cursorTargetList_s* list) {
  return reinterpret_cast<cursorTargetListNode_s*>(list);
}

// A node taken out of its links and freed.
void FreeNode(cursorTargetListNode_s* node) {
  if (cursorTargetListNode_s* previous = node->previous; previous != nullptr) {
    previous->next = node->next;
  }
  if (cursorTargetListNode_s* next = node->next; next != nullptr) {
    next->previous = node->previous;
  }
  node->previous = nullptr;
  node->next = nullptr;
  gl::glMemFree(node);
}

// Whether the list already holds the avatar (no avatar is never held).
bool Holds(cursorTargetList_s* list, const avatar::avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return false;
  }
  for (cursorTargetListNode_s* node = AsNode(list)->next; node != nullptr; node = node->next) {
    if (avatar == node->avatar.get()) {
      return true;
    }
  }
  return false;
}

// The end of the list's back links (the list itself when it has none).
cursorTargetListNode_s* LinkEnd(cursorTargetList_s* list) {
  cursorTargetListNode_s* end = AsNode(list);
  while (end->previous != nullptr) {
    end = end->previous;
  }
  return end;
}

// node linked in after `after`.
void LinkAfter(cursorTargetListNode_s* after, cursorTargetListNode_s* node) {
  cursorTargetListNode_s* next = after->next;
  after->next = node;
  node->previous = after;
  node->next = next;
  if (next != nullptr) {
    next->previous = node;
  }
}

}  // namespace

// cursorTargetList_meRemoveNode(node): the node a pointer holds taken out of its list and freed, the pointer cleared.
void cursorTargetList_meRemoveNode(Ptr<cursorTargetListNode_s>* node) {
  FreeNode(*node);
  *node = nullptr;
}
DETIP_NATIVE(sub_822E5690, cursorTargetList_meRemoveNode);

// cursorTargetListClear(list): every node freed.
void cursorTargetListClear(cursorTargetList_s* list) {
  for (cursorTargetListNode_s* node = AsNode(list)->next; node != nullptr; node = AsNode(list)->next) {
    FreeNode(node);
  }
}
DETIP_NATIVE(sub_822E5708, cursorTargetListClear);

// meInitTargetListNode(out, avatar, owner, position, distance, priority, isFixed): a new cleared node for the avatar;
// a fixed node has no priority; the position is copied when there is one.
void meInitTargetListNode(cursorTargetListNode_s** out, avatar::avatarInst_s* avatar, cursorInst_s* owner, const ml::mlVec* position, float distance, float priority, uint32_t isFixed) {
  auto* node = static_cast<cursorTargetListNode_s*>(gl::glMemAllocCleared(sizeof(cursorTargetListNode_s)));
  *out = node;
  node->previous = nullptr;
  node->next = nullptr;
  node->avatar = avatar;
  node->owner = owner;
  node->isFixed = isFixed;
  node->distance = distance;
  node->priority = node->isFixed != 0 ? 0.0f : priority;
  if (position != nullptr) {
    node->position = *position;
  }
}
DETIP_NATIVE(sub_822E5790, meInitTargetListNode);

// cursorTargetList_meCanAvatarBeAdded(list): 1 while the list holds fewer nodes than its limit (always without one).
uint32_t cursorTargetList_meCanAvatarBeAdded(cursorTargetList_s* list) {
  const int32_t max = list->max;
  if (max == -1) {
    return 1;
  }
  int32_t count = 0;
  for (cursorTargetListNode_s* node = LinkEnd(list)->next; node != nullptr; node = node->next) {
    ++count;
  }
  return count < max ? 1u : 0u;
}
DETIP_NATIVE(sub_822E5840, cursorTargetList_meCanAvatarBeAdded);

// cursorTargetListAddAvatarToHead(list, avatar, owner): the avatar added first (a fixed node, no position), unless held
// or the list is full. Returns 1 when added.
uint32_t cursorTargetListAddAvatarToHead(cursorTargetList_s* list, avatar::avatarInst_s* avatar, cursorInst_s* owner) {
  if (Holds(list, avatar) || cursorTargetList_meCanAvatarBeAdded(list) == 0) {
    return 0;
  }
  cursorTargetListNode_s* node = nullptr;
  meInitTargetListNode(&node, avatar, owner, nullptr, 0.0f, 0.0f, 1);
  LinkAfter(LinkEnd(list), node);
  return 1;
}
DETIP_NATIVE(sub_822E58A8, cursorTargetListAddAvatarToHead);

// cursorTargetListAddAvatarToTail(list, avatar, owner, position): the avatar added last (a fixed node), unless held or
// the list is full. Returns 1 when added.
uint32_t cursorTargetListAddAvatarToTail(cursorTargetList_s* list, avatar::avatarInst_s* avatar, cursorInst_s* owner, const ml::mlVec* position) {
  if (Holds(list, avatar) || cursorTargetList_meCanAvatarBeAdded(list) == 0) {
    return 0;
  }
  cursorTargetListNode_s* added = nullptr;
  meInitTargetListNode(&added, avatar, owner, position, 0.0f, 0.0f, 1);
  cursorTargetListNode_s* last = AsNode(list);
  while (last->next != nullptr) {
    last = last->next;
  }
  last->next = added;
  added->previous = last;
  added->next = nullptr;
  return 1;
}
DETIP_NATIVE(sub_822E5988, cursorTargetListAddAvatarToTail);

// cursorTargetListInsertAvatar(list, avatar, owner, position, distance, priority): the avatar inserted before the first
// fixed node or the first of a higher priority, unless held or the list is full. Returns 1 when added.
uint32_t cursorTargetListInsertAvatar(cursorTargetList_s* list, avatar::avatarInst_s* avatar, cursorInst_s* owner, const ml::mlVec* position, float distance, float priority) {
  if (Holds(list, avatar) || cursorTargetList_meCanAvatarBeAdded(list) == 0) {
    return 0;
  }
  cursorTargetListNode_s* added = nullptr;
  meInitTargetListNode(&added, avatar, owner, position, distance, priority, 0);
  cursorTargetListNode_s* after = LinkEnd(list);
  for (;;) {
    cursorTargetListNode_s* next = after->next;
    if (next == nullptr) {
      break;
    }
    after = next;
    if (after->isFixed != 0 || after->priority > added->priority) {
      after = after->previous;
      break;
    }
  }
  LinkAfter(after, added);
  return 1;
}
DETIP_NATIVE(sub_822E5A60, cursorTargetListInsertAvatar);

// cursorTargetListRemoveAvatarIfInList(list, avatar): the avatar's node removed. Returns 1 when it was there.
uint32_t cursorTargetListRemoveAvatarIfInList(cursorTargetList_s* list, avatar::avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return 0;
  }
  for (cursorTargetListNode_s* node = AsNode(list)->next; node != nullptr; node = node->next) {
    if (avatar == node->avatar.get()) {
      Ptr<cursorTargetListNode_s> found = node;
      cursorTargetList_meRemoveNode(&found);
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_822E5B60, cursorTargetListRemoveAvatarIfInList);

}  // namespace detip::native::cursor
