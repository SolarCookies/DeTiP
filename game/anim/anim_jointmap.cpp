// anim_jointmap, native: the joints a controller calls back for while it builds a pose, kept sorted by joint index in
// three lists in step (indices, callbacks, user data). The callbacks list holds 4 byte callback handles and the user
// data list 4 byte Ptrs in 32 bit pointer mode, as the guest's hold 4 byte addresses.

#include <cstring>

#include "game/anim/anim.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

constexpr uint16_t kEndOfIndices = 0xFFFF;

using CallbackHandle = skeleton::skeletonJointCallbackHandle;

// The entry at index of one of the joint map's lists.
uint8_t* Entry(const ds::dsList_s* list, uint32_t index) {
  return list->base + list->blockSize * index;
}

template <typename T>
void Store(uint8_t* entry, const T& value) {
  std::memcpy(entry, &value, sizeof(T));
}

// The joint index of an entry of the indices list.
uint16_t JointAt(const uint8_t* entry) {
  uint16_t joint;
  std::memcpy(&joint, entry, sizeof(joint));
  return joint;
}

}  // namespace

// animJointMapFree(map): the three lists freed.
void animJointMapFree(animJointMap_s* map) {
  if (map->indices != nullptr) {
    gl::glMemFree(map->indices);
    map->indices = nullptr;
  }
  if (map->callbacks != nullptr) {
    gl::glMemFree(map->callbacks);
    map->callbacks = nullptr;
  }
  if (map->userdata != nullptr) {
    gl::glMemFree(map->userdata);
    map->userdata = nullptr;
  }
}
DETIP_NATIVE(sub_821C0E78, animJointMapFree);

// meCreateSpaceInListsForFirstTime(map, joint, callback, userData): joint mapped to callback and userData, creating the
// lists (with their end marker) for the first joint. Returns the joint's index in the lists.
uint32_t meCreateSpaceInListsForFirstTime(animJointMap_s* map, uint32_t joint, skeleton::skeletonJointCallback callback, void* userData) {
  uint32_t index;
  if (map->indices == nullptr) {
    map->indices = ds::dsListAllocX(sizeof(uint16_t), 2);
    map->callbacks = ds::dsListAllocX(sizeof(CallbackHandle), 1);
    map->userdata = ds::dsListAllocX(sizeof(Ptr<void>), 2);
    ds::dsListInsertAt(&map->indices, 0);
    ds::dsListInsertAt(&map->indices, 0);
    ds::dsListInsertAt(&map->callbacks, 0);
    ds::dsListInsertAt(&map->userdata, 0);
    index = 0;
    Store(Entry(map->indices, 1), kEndOfIndices);
    Store(Entry(map->callbacks, 0), CallbackHandle(nullptr));
  } else {
    index = meCreateSpaceInListsByInsertion(map, joint);
  }
  Store(Entry(map->indices, index), static_cast<uint16_t>(joint));
  Store(Entry(map->callbacks, index), CallbackHandle(callback));
  Store(Entry(map->userdata, index), Ptr<void>(userData));
  return index;
}
DETIP_NATIVE(sub_821C0EF8, meCreateSpaceInListsForFirstTime);

// meCreateSpaceInListsByInsertion(map, joint): the index joint has in the sorted lists, after making room for it there
// (its callback cleared) unless it is already mapped. The original inlines dsListInsertAt for each list.
uint32_t meCreateSpaceInListsByInsertion(animJointMap_s* map, uint32_t joint) {
  const uint16_t key = static_cast<uint16_t>(joint);
  const ds::dsList_s* const indices = map->indices;
  uint32_t index = 0;
  const uint8_t* entry = indices->base;
  const uint8_t* const top = indices->top;
  while (entry < top && key > JointAt(entry)) {
    entry += sizeof(uint16_t);
    ++index;
  }
  if (entry == top) {
    ++index;  // past the end marker: cannot happen in a list that has it
  } else if (JointAt(entry) == key) {
    return index;
  }
  ds::dsListInsertAt(&map->indices, index);
  ds::dsListInsertAt(&map->callbacks, index);
  ds::dsListInsertAt(&map->userdata, index);
  Store(Entry(map->callbacks, index), CallbackHandle(nullptr));
  return index;
}
DETIP_NATIVE(sub_821C1000, meCreateSpaceInListsByInsertion);

}  // namespace detip::native::anim
