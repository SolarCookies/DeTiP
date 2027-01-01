#pragma once

// fs_game, native: the save game side of the file system (stage 1 game/fs/fs_game/fs_game_types.h): content instances
// (a save content mounted under a root name), enumerators of the content on a device, and files inside a mounted
// content. The console's XContent packages are folders of the save folder natively (fs_pending.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/fs/fs_pending.h"

namespace detip::native::fs {

// fsGameContentInst_s: a save content and its mount (meFsGameContentInstInitCommon, 822125F0). Its size is not pinned;
// only the fields the code touches are named.
struct fsGameContentInst_s {
  uint32_t userIndex;
  int32_t initialised;
  int32_t isOpen;
  platform::ContentData_s contentData;
  char rootName[256];
  uint8_t unknown_240[42];
  uint16_t unknown_26A;  // cleared by the init
  uint8_t unknown_26C[256];
  int32_t pending;  // an asynchronous call runs
  platform::AsyncResult_s overlapped;
  uint32_t lastResult;
  uint32_t licenseMask;
};

// fsGameEnumInst_s: an enumerator of the content on a device (fsGameEnumInstInit, 822128B8).
struct fsGameEnumInst_s {
  uint32_t userIndex;
  uint32_t deviceId;
  uint32_t flags;
  uint32_t contentType;
  uint32_t maxItems;
  Ptr<void> buffer;  // platform::ContentData_s items
  uint32_t bufferSize;
  uint32_t itemCount;
  platform::Handle handle;
  int32_t pending;
  platform::AsyncResult_s overlapped;
  uint32_t lastResult;
};

// fsGameFileInst_s: a file inside a mounted content or on the game drive (fsGameFileInstInit, 82212AB8).
struct fsGameFileInst_s {
  char name[256];
  char path[256];
  uint32_t size;
  Ptr<fsGameContentInst_s> contentInst;  // null for the game drive
  platform::Handle handle;
  int32_t pending;
  platform::Overlapped_s overlapped;
  uint32_t lastError;
  platform::FileTime_s creationTime;
  platform::FileTime_s lastAccessTime;
  platform::FileTime_s lastWriteTime;
  int32_t closed;
};

// fsGameDeviceWorkspace_s at 0x83D28F04: the device the selector chose (its result goes here) and whether a device
// change is in flight.
struct fsGameDeviceWorkspace_s {
  uint32_t deviceId;
  uint32_t deviceChanged;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/fs/fs_game/fs_game_types.h).
static_assert(sizeof(platform::AsyncResult_s) == 0x1C && sizeof(platform::ContentData_s) == 308);
static_assert(offsetof(fsGameContentInst_s, rootName) == 0x140 && offsetof(fsGameContentInst_s, pending) == 0x36C && offsetof(fsGameContentInst_s, licenseMask) == 0x390);
static_assert(sizeof(fsGameEnumInst_s) == 0x48 && sizeof(fsGameFileInst_s) == 0x244);
#endif

}  // namespace detip::native::fs
