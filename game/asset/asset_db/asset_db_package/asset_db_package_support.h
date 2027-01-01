#pragma once

// asset_db_package, native: what the package manager and its network sync share: the local user's key in a live
// session, the session's state, and the growing insert the package manager inlines.

#include <cstdint>

#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_types.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::asset::assetpm {

// The session is starting, running or ending (states 2, 4 and 3), the states the messages go out in.
inline bool SessionIsRunning(const live::liveSessionInst_s* session) {
  const int32_t state = live::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

// The local user's key in the session sessionKey picks, -1 (0xFF) when the local user slot is empty. The original
// keeps it in r3 as liveUserGroupGetSessionKey left it, so only the low byte is meaningful.
inline uint32_t LocalSessionKey(uint32_t sessionKey) {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsUserSet(user) == 0) {
    return 0xFFFFFFFFu;
  }
  return live::liveUserGroupGetSessionKey(user, sessionKey);
}

// dsList2Insert as the package manager inlines it: a new block at the end of list, which grows by allocSize blocks
// through glMemRealloc when it is full (glMemAlloc for a list without an allocation yet). Returns the block, as it is.
inline uint8_t* List2InsertGrowing(ds::dsList2_s* list) {
  uint8_t* top = list->top;
  if (top == list->max) {
    uint8_t* base = list->base;
    const uint32_t used = static_cast<uint32_t>(top - base);
    const uint32_t size = static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(list->allocSize) + used;
    uint8_t* grown = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
    list->base = grown;
    list->max = grown + size;
    top = grown + used;
  }
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = top + list->blockSize;
  return top;
}

// The block at index of a dsList2_s, as its type.
template <typename T>
T* BlockAt(const ds::dsList2_s& list, uint32_t index) {
  return reinterpret_cast<T*>(static_cast<uint8_t*>(list.base) + static_cast<size_t>(list.blockSize) * index);
}

// The blocks of a dsList2_s by its byte span (the guest's loops run from base to top).
inline uint32_t BlockCount(const ds::dsList2_s& list) {
  if (list.blockSize == 0) {
    return 0;
  }
  return static_cast<uint32_t>((static_cast<uint8_t*>(list.top) - static_cast<uint8_t*>(list.base)) / list.blockSize);
}

}  // namespace detip::native::asset::assetpm
