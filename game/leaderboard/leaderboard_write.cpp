// leaderboard_write, native: writing a player's stats to a session's leaderboards (stage 1
// game/leaderboard/leaderboard_write.cpp): the write's setup, its states (write, flush, done) driven by asynchronous
// session calls, and its property memory. Each view holds its properties in a block sized by
// leaderboardWriteSetNumProperties.

#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/leaderboard/leaderboard.h"
#include "game/leaderboard/leaderboard_pending.h"
#include "game/live/live_online_pending.h"

namespace detip::native::leaderboard {

namespace {

constexpr int32_t kStateWrite = 1;
constexpr int32_t kStateFlush = 2;
constexpr uint32_t kStateIdle = 0;
constexpr uint32_t kStateFailed = 3;
constexpr uint32_t kErrorIoPending = 997;
constexpr float kWriteInterval = 300.0f;  // 0x821614D4

void ClearOverlapped(leaderboardWrite_s* write) {
  gl::glMemClear1(&write->overlapped, 0, sizeof(write->overlapped));
}

}  // namespace

float* leaderboardGetNextWriteTime() {
  static float nextWriteTime = -1.0f;
  return &nextWriteTime;
}

// leaderboardWriteSetup(write, session): the write reset for the session, its property memory freed.
void leaderboardWriteSetup(leaderboardWrite_s* write, const platform::Handle* session) {
  write->session = session;
  write->unknown_00 = 0;
  write->result = 0;
  meFreeAllPropertyMem(write);
  write->viewCount = 0;
  write->xuid = 0;
  ClearOverlapped(write);
  write->state = kStateIdle;
}
DETIP_NATIVE(sub_82228B80, leaderboardWriteSetup);

// leaderboardWriteTick(write): while writing or flushing, a finished asynchronous call ends the state: idle on
// success, failed (3) with its extended error otherwise.
void leaderboardWriteTick(leaderboardWrite_s* write) {
  const int32_t state = write->state;
  if (state != kStateWrite && state != kStateFlush) {
    return;
  }
  if (write->overlapped.internalLow == kErrorIoPending) {
    return;
  }
  const uint32_t result = platform::AsyncGetResult(&write->overlapped, nullptr, 0);
  write->result = result;
  uint32_t next;
  if (result == 0) {
    ClearOverlapped(write);
    next = kStateIdle;
  } else {
    write->result = platform::AsyncGetExtendedError(&write->overlapped);
    ClearOverlapped(write);
    next = kStateFailed;
  }
  write->state = static_cast<int32_t>(next);
}
DETIP_NATIVE(sub_82228BE0, leaderboardWriteTick);

// meSetState(write, state): the write moved to a state, starting its asynchronous call: writing stats (and the next
// write time set to the game clock plus 300) or flushing them. A call that does not go pending moves to failed (3).
void meSetState(leaderboardWrite_s* write, uint32_t state) {
  for (;;) {
    ClearOverlapped(write);
    write->state = static_cast<int32_t>(state);
    if (static_cast<int32_t>(state) == kStateWrite) {
      const uint32_t result = platform::online::SessionWriteStats(*write->session, write->xuid, write->viewCount, write->views, &write->overlapped);
      write->result = result;
      if (result != kErrorIoPending) {
        state = kStateFailed;
        continue;
      }
      *leaderboardGetNextWriteTime() = app::appGetGameSeconds() + kWriteInterval;
      return;
    }
    if (static_cast<int32_t>(state) == kStateFlush) {
      const uint32_t result = platform::online::SessionFlushStats(*write->session, &write->overlapped);
      write->result = result;
      if (result == kErrorIoPending) {
        return;
      }
      state = kStateFailed;
      continue;
    }
    return;
  }
}
DETIP_NATIVE(sub_82228E00, meSetState);

// meFreeAllPropertyMem(write): every view's properties freed (and the view's count cleared), then the views.
void meFreeAllPropertyMem(leaderboardWrite_s* write) {
  if (!write->views) {
    return;
  }
  for (uint32_t i = 0; i < write->viewCount; ++i) {
    leaderboardWriteView_s& view = write->views[i];
    if (view.properties) {
      gl::glMemFree(view.properties);
      view.properties = nullptr;
      view.propertyCount = 0;
    }
  }
  gl::glMemFree(write->views);
  write->views = nullptr;
  write->viewCount = 0;
}
DETIP_NATIVE(sub_82228FC0, meFreeAllPropertyMem);

// leaderboardWrite_meAlloc(size): a block of size bytes (glMemAlloc), cleared; null when it could not be allocated.
void* leaderboardWrite_meAlloc(uint32_t size) {
  void* block = gl::glMemAlloc(size);
  if (block != nullptr) {
    std::memset(block, 0, size);
  }
  return block;
}
DETIP_NATIVE(sub_82229058, leaderboardWrite_meAlloc);

// leaderboardWriteSetNumProperties(write, viewId, count): the view given room for count properties: a free view slot
// (one without properties) is taken for it, or the view's block is resized and cleared when its count changes. A
// view not found while every slot is taken is left out.
void leaderboardWriteSetNumProperties(leaderboardWrite_s* write, uint32_t viewId, uint32_t count) {
  const uint32_t bytes = count * static_cast<uint32_t>(sizeof(leaderboardProperty_s));
  const uint32_t views = write->viewCount;
  for (uint32_t i = 0; i < views; ++i) {
    leaderboardWriteView_s& view = write->views[i];
    if (!view.properties) {
      view.viewId = viewId;
      view.propertyCount = count;
      view.properties = static_cast<leaderboardProperty_s*>(leaderboardWrite_meAlloc(bytes));
      return;
    }
    if (view.viewId != viewId) {
      continue;
    }
    if (view.propertyCount == count) {
      return;
    }
    view.propertyCount = count;
    void* block = gl::glMemRealloc(view.properties, bytes);
    if (block != nullptr) {
      std::memset(block, 0, bytes);
    }
    view.properties = static_cast<leaderboardProperty_s*>(block);
    return;
  }
}
DETIP_NATIVE(sub_82228C88, leaderboardWriteSetNumProperties);

// meFindProperty(write, viewId, propertyId): the data of the property in the first view of that id holding it, the
// first free property of such a view claimed for it when it is not there yet; null when no view has room.
leaderboardStat_s* meFindProperty(leaderboardWrite_s* write, uint32_t viewId, uint32_t propertyId) {
  leaderboardWriteView_s* views = write->views;
  if (views == nullptr) {
    return nullptr;
  }
  const uint32_t count = write->viewCount;
  for (uint32_t i = 0; i < count; ++i) {
    leaderboardWriteView_s& view = views[i];
    if (view.viewId != viewId) {
      continue;
    }
    const uint32_t properties = view.propertyCount;
    for (uint32_t j = 0; j < properties; ++j) {
      leaderboardProperty_s& property = view.properties[j];
      if (property.propertyId == 0) {
        property.propertyId = propertyId;
        return &property.value;
      }
      if (property.propertyId == propertyId) {
        return &property.value;
      }
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82228EB8, meFindProperty);

}  // namespace detip::native::leaderboard
