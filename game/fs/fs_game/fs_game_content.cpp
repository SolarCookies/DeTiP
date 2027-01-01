// fs_game_content, native: save content instances: creating, mounting, flushing and closing a save content, which the
// platform keeps as a folder of the save folder (fs_pending.h).

#include <cstring>

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::fs {

namespace {

constexpr uint32_t kRootNameSize = 256;

// The results the tick turns a failed operation into.
constexpr uint32_t kResultFailed = 0x80141201u;
constexpr uint32_t kResultDiskFull = 0x8014120Bu;
constexpr uint32_t kHresultDiskFull = 0x80070070u;
constexpr int32_t kErrorAlreadyExists = 183;
constexpr int32_t kErrorFileNotFound = 2;
constexpr int32_t kErrorInvalidName = 123;
constexpr uint32_t kCacheSizeExtra = 0x100000;

// The async state made ready for the next call: its event closed, the rest cleared.
void ResetOverlapped(fsGameContentInst_s* inst) {
  if (inst->overlapped.event != 0) {
    platform::HandleClose(inst->overlapped.event);
  }
  gl::glMemClear1(&inst->overlapped, 0, sizeof(platform::AsyncResult_s));
}

// A call's result: 1 when it is done or running (then pending), else 0.
int32_t Started(fsGameContentInst_s* inst, int32_t result) {
  if (result == 0) {
    return 1;
  }
  if (result == kErrorIoPending) {
    inst->pending = 1;
    return 1;
  }
  return 0;
}

}  // namespace

// fsGameContentInstInitByData(inst, userIndex, rootName, contentData, unused): an instance for existing content.
void fsGameContentInstInitByData(fsGameContentInst_s* inst, uint32_t userIndex, const char* rootName, const platform::ContentData_s* contentData, uint32_t unused) {
  meFsGameContentInstInitCommon(inst, userIndex, rootName);
  inst->contentData = *contentData;
}
DETIP_NATIVE(sub_82212320, fsGameContentInstInitByData);

// fsGameContentInstTick(inst, result, wait): the running call checked once it finished. Returns 0, or the failure it
// ended with (disk full kept as the instance's result). result and wait go to the platform as the caller gave them.
uint32_t fsGameContentInstTick(fsGameContentInst_s* inst, uint32_t* result, uint32_t wait) {
  if (inst->pending == 0 || inst->overlapped.internalLow == static_cast<uint32_t>(kErrorIoPending)) {
    return 0;
  }
  inst->pending = 0;
  const int32_t status = static_cast<int32_t>(platform::AsyncGetResult(&inst->overlapped, result, static_cast<int32_t>(wait)));
  inst->lastResult = static_cast<uint32_t>(status);
  if (status == 0) {
    return 0;
  }
  if (status > 0) {
    if (status == kErrorAlreadyExists || status == kErrorIoPending) {
      return 0;
    }
    return kResultFailed;
  }
  if (static_cast<uint32_t>(status) == kHresultDiskFull) {
    inst->lastResult = kResultDiskFull;
    return kResultDiskFull;
  }
  return kResultFailed;
}
DETIP_NATIVE(sub_82212390, fsGameContentInstTick);

// meFsGameContentInstCloseFolder(inst, overlapped): the content unmounted, in the background when asked. Returns 1 when
// the close is done or running, else 0. Retail quirk: the async state is reset a second time after it was cleared,
// and handed to the close only when overlapped was asked for.
int32_t meFsGameContentInstCloseFolder(fsGameContentInst_s* inst, int32_t overlapped) {
  platform::AsyncResult_s* async = nullptr;
  if (overlapped != 0) {
    if (inst->overlapped.event != 0) {
      platform::HandleClose(inst->overlapped.event);
    }
    async = &inst->overlapped;
    gl::glMemClear1(async, 0, sizeof(platform::AsyncResult_s));
  }
  ResetOverlapped(inst);
  const int32_t result = static_cast<int32_t>(platform::SaveContentClose(inst->rootName, async));
  inst->lastResult = static_cast<uint32_t>(result);
  if (result == 0 || result == kErrorFileNotFound) {
    inst->pending = 0;
    inst->isOpen = 0;
    return 1;
  }
  if (result == kErrorIoPending) {
    inst->isOpen = 0;
    inst->pending = 1;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82212460, meFsGameContentInstCloseFolder);

// meFsGameContentManageFolder(inst, flags, cacheSize, contentSize): the content made or opened and mounted under the
// root name, in the background. A content size gets 1 MB extra. Returns 1 when it is open or opening, else 0.
int32_t meFsGameContentManageFolder(fsGameContentInst_s* inst, uint32_t flags, uint32_t cacheSize, uint32_t contentSize) {
  ResetOverlapped(inst);
  const uint64_t size = contentSize != 0 ? static_cast<uint64_t>(contentSize + kCacheSizeExtra) : 0;
  inst->licenseMask = 0;
  const int32_t result = static_cast<int32_t>(platform::SaveContentCreate(inst->userIndex, inst->rootName, &inst->contentData, flags, nullptr, &inst->licenseMask, cacheSize, size, &inst->overlapped));
  inst->lastResult = static_cast<uint32_t>(result);
  if (result > kErrorInvalidName) {
    if (result != kErrorIoPending) {
      return 0;
    }
    inst->pending = 1;
  } else if (result != 0) {
    return 0;
  }
  inst->isOpen = 1;
  return 1;
}
DETIP_NATIVE(sub_82212528, meFsGameContentManageFolder);

// meFsGameContentInstInitCommon(inst, userIndex, rootName): the instance cleared for a content under rootName.
void meFsGameContentInstInitCommon(fsGameContentInst_s* inst, uint32_t userIndex, const char* rootName) {
  inst->userIndex = userIndex;
  inst->pending = 0;
  inst->lastResult = 0;
  inst->initialised = 1;
  inst->isOpen = 0;
  gl::glMemClear1(&inst->overlapped, 0, sizeof(platform::AsyncResult_s));
  ResetOverlapped(inst);
  libcmt::strncpy_s(inst->rootName, kRootNameSize, rootName, kRootNameSize - 1);
  inst->unknown_240[0] = 0;
  inst->unknown_26A = 0;
}
DETIP_NATIVE(sub_822125F0, meFsGameContentInstInitCommon);

// meFsGameContentInstFlushFolder(inst): the content's writes committed, in the background. Returns 1 when done or
// running, else 0.
int32_t meFsGameContentInstFlushFolder(fsGameContentInst_s* inst) {
  ResetOverlapped(inst);
  const int32_t result = static_cast<int32_t>(platform::SaveContentFlush(inst->rootName, &inst->overlapped));
  inst->lastResult = static_cast<uint32_t>(result);
  return Started(inst, result);
}
DETIP_NATIVE(sub_82212678, meFsGameContentInstFlushFolder);

// meFsGameContentSetThumbnail(inst, image, imageSize): the content's thumbnail set, in the background. Returns 1 when
// done or running, else 0.
int32_t meFsGameContentSetThumbnail(fsGameContentInst_s* inst, const void* image, uint32_t imageSize) {
  ResetOverlapped(inst);
  inst->licenseMask = 0;
  const int32_t result = static_cast<int32_t>(platform::SaveContentSetThumbnail(inst->userIndex, &inst->contentData, image, imageSize, &inst->overlapped));
  inst->lastResult = static_cast<uint32_t>(result);
  return Started(inst, result);
}
DETIP_NATIVE(sub_82212700, meFsGameContentSetThumbnail);

}  // namespace detip::native::fs
