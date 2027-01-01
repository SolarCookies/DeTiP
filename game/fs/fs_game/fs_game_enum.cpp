// fs_game_enum, native: enumerating the saved game content of a user on a device (the save folder's saves, fs_pending.h).

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::fs {

namespace {

constexpr uint32_t kFlags = 0x1000;   // XCONTENTFLAG_ENUM_EXCLUDECOMMON
constexpr uint32_t kContentType = 1;  // a saved game
constexpr uint32_t kMaxItems = 500;
constexpr int32_t kErrorNoSuchUser = 1317;
constexpr int32_t kErrorNoMoreFiles = 1627;
constexpr uint32_t kResultNoMoreFiles = 0x80141207u;

}  // namespace

// fsGameEnumInstInit(inst, userIndex, deviceId): a new enumerator into *inst for the user (-1 for the signed in one),
// its first enumerate started. Returns 0, or 1317 when the enumerator could not be made.
int32_t fsGameEnumInstInit(Ptr<fsGameEnumInst_s>* inst, int32_t userIndex, uint32_t deviceId) {
  *inst = static_cast<fsGameEnumInst_s*>(gl::glMemAllocCleared(sizeof(fsGameEnumInst_s)));
  if (userIndex == -1) {
    (*inst)->userIndex = ui::uiSystemInstGetUserIndex();
  } else {
    (*inst)->userIndex = static_cast<uint32_t>(userIndex);
  }
  (*inst)->deviceId = deviceId;
  (*inst)->flags = kFlags;
  (*inst)->contentType = kContentType;
  (*inst)->maxItems = kMaxItems;
  (*inst)->buffer = nullptr;
  (*inst)->handle = 0;
  fsGameEnumInst_s* created = *inst;
  const int32_t result = static_cast<int32_t>(platform::SaveContentEnumeratorCreate(created->userIndex, created->deviceId, created->contentType, created->flags, created->maxItems, &created->bufferSize, &created->handle));
  (*inst)->lastResult = static_cast<uint32_t>(result);
  if ((*inst)->lastResult == static_cast<uint32_t>(kErrorNoSuchUser)) {
    return kErrorNoSuchUser;
  }
  (*inst)->buffer = gl::glMemAllocCleared((*inst)->bufferSize);
  fsGameEnumInst_s* started = *inst;
  (*inst)->lastResult = platform::SaveContentEnumerate(started->handle, started->buffer, started->bufferSize, nullptr, &started->overlapped);
  (*inst)->pending = 1;
  return 0;
}
DETIP_NATIVE(sub_822128B8, fsGameEnumInstInit);

// fsGameEnumInstRelease(inst): the enumerator closed and freed. Returns 0.
int32_t fsGameEnumInstRelease(fsGameEnumInst_s* inst) {
  platform::HandleClose(inst->handle);
  if (inst->buffer != nullptr) {
    gl::glMemFree(inst->buffer);
  }
  gl::glMemFree(inst);
  return 0;
}
DETIP_NATIVE(sub_822129D8, fsGameEnumInstRelease);

// fsGameEnumInstTick(inst): the running enumerate checked once it finished. Returns 0x80141207 when there is no more
// content, else 0.
uint32_t fsGameEnumInstTick(fsGameEnumInst_s* inst) {
  if (inst->pending == 0 || inst->overlapped.internalLow == static_cast<uint32_t>(kErrorIoPending)) {
    return 0;
  }
  inst->pending = 0;
  const int32_t result = static_cast<int32_t>(platform::AsyncGetResult(&inst->overlapped, &inst->itemCount, 1));
  inst->lastResult = static_cast<uint32_t>(result);
  return result == kErrorNoMoreFiles ? kResultNoMoreFiles : 0;
}
DETIP_NATIVE(sub_82212A30, fsGameEnumInstTick);

}  // namespace detip::native::fs
