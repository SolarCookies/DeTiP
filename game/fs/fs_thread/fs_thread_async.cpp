// fs_thread_async, native: the async file thread: its queues of opens and decompresses, worked through on that thread,
// and the waits and opens around them.

#include <cstring>
#include <mutex>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"

namespace detip::native::fs {

namespace {

constexpr const char* kEventName = "OperationsWaiting";
constexpr const char* kNameOpenFile = "fsOpenFile";
constexpr uint32_t kOpenUnitSize = sizeof(fsThreadAsyncFileOpenUnit_s);
constexpr uint32_t kShareAll = 7;
constexpr uint32_t kOpenFlags = 0x60000080u;  // FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING | FILE_ATTRIBUTE_NORMAL

// The first block of a dsList2_s taken off: copied out, the rest moved down.
void TakeFirst(ds::dsList2_s* list, void* copy, uint32_t size) {
  uint8_t* const first = list->base;
  if (copy != first) {
    std::memcpy(copy, first, size);
  }
  const uint32_t blockSize = list->blockSize;
  uint8_t* const end = list->top - blockSize;
  if (first < end) {
    std::memmove(first, first + blockSize, static_cast<size_t>(end - first));
  }
  list->top -= list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFF);
}

}  // namespace

// The async thread's queues (the guest's static at 0x82C3AE80).
fsThreadAsyncWorkspace_s* fsThreadAsyncGetWorkspace() {
  static fsThreadAsyncWorkspace_s workspace;
  return &workspace;
}

// What fsSyncIO calls while it waits (the guest's syncNotifyFunc and syncNotifyFreq at 0x83D28F0C); nothing sets it in
// the retail build's fs.
fsSyncNotify_s* fsGetSyncNotify() {
  static fsSyncNotify_s notify;
  return &notify;
}

// fsThreadAsyncInit(): the open and decompress queues (both of 276 byte blocks, an open unit's size), their locks and
// the event that wakes the thread. The locks are mutexes made with the workspace.
void fsThreadAsyncInit() {
  fsThreadAsyncWorkspace_s* workspace = fsThreadAsyncGetWorkspace();
  ds::dsList2ConstructX(&workspace->openList, kOpenUnitSize, 1, 0);
  ds::dsList2ConstructX(&workspace->decompressList, kOpenUnitSize, 1, 0);
  workspace->event = platform::EventCreate(0, 0, kEventName);
}
DETIP_NATIVE(sub_822136B8, fsThreadAsyncInit);

// fsThreadAsyncCheckPostbox(): every message waiting for the thread taken (and dropped).
void fsThreadAsyncCheckPostbox() {
  while (thread::threadMsgGetNextMail() != nullptr) {
  }
}
DETIP_NATIVE(sub_82213738, fsThreadAsyncCheckPostbox);

// fsThreadAsyncAddFileOpenOperation(path, access, creation, callback, reference): an open for reading queued, and the
// thread woken. Retail always opens existing files for reading, whatever access and creation say.
void fsThreadAsyncAddFileOpenOperation(const char* path, uint32_t access, uint32_t creation, fsOpenCallback callback, void* reference) {
  fsThreadAsyncWorkspace_s* workspace = fsThreadAsyncGetWorkspace();
  {
    std::lock_guard<std::recursive_mutex> guard(workspace->openLock);
    fsThreadAsyncFileOpenUnit_s* unit = static_cast<fsThreadAsyncFileOpenUnit_s*>(ds::dsList2Insert(&workspace->openList));
    unit->callback = callback;
    unit->reference = reference;
    unit->access = kGenericRead;
    unit->creation = kOpenExisting;
    libcmt::strncpy_s(unit->path, sizeof(unit->path), path, static_cast<uint32_t>(std::strlen(path)));
  }
  platform::EventSet(workspace->event);
}
DETIP_NATIVE(sub_82213760, fsThreadAsyncAddFileOpenOperation);

// MeProcessFileOpenOperations(): every queued open done, each callback told of its file and error.
void MeProcessFileOpenOperations() {
  fsThreadAsyncWorkspace_s* workspace = fsThreadAsyncGetWorkspace();
  if (workspace->openList.listSize == 0) {
    return;
  }
  FSObject_s* file = nullptr;
  fsThreadAsyncFileOpenUnit_s unit;
  do {
    {
      std::lock_guard<std::recursive_mutex> guard(workspace->openLock);
      TakeFirst(&workspace->openList, &unit, kOpenUnitSize);
    }
    const int32_t error = fsOpenFile(&file, unit.path, unit.access, unit.creation);
    unit.callback(unit.reference.get(), file, error);
  } while (workspace->openList.listSize != 0);
}
DETIP_NATIVE(sub_822137F0, MeProcessFileOpenOperations);

// MeProcessDecompressOperations(): every queued decompress done, each callback told whether it failed (the output was
// not the expected size).
void MeProcessDecompressOperations() {
  fsThreadAsyncWorkspace_s* workspace = fsThreadAsyncGetWorkspace();
  if (workspace->decompressList.listSize == 0) {
    return;
  }
  uint32_t produced = 0;
  fsThreadAsyncDecompressUnit_s unit;
  do {
    {
      std::lock_guard<std::recursive_mutex> guard(workspace->decompressLock);
      TakeFirst(&workspace->decompressList, &unit, sizeof(fsThreadAsyncDecompressUnit_s));
    }
    produced = unit.destSize;
    xenontv::ZlibUncompressMemory(unit.source, unit.sourceSize, unit.dest, &produced);
    const uint32_t failed = unit.destSize == produced ? 0 : 1;
    unit.callback(unit.reference.get(), failed);
  } while (workspace->decompressList.listSize != 0);
}
DETIP_NATIVE(sub_822138F0, MeProcessDecompressOperations);

// fsSyncIO(file, wait): ticks the file until its IO is no longer pending, keeping the loading screen alive and calling
// the sync notify function every freq milliseconds. Returns the IO's error. Retail always waits.
int32_t fsSyncIO(FSObject_s* file, uint32_t wait) {
  fsSyncNotify_s* notify = fsGetSyncNotify();
  uint32_t last = 0;
  for (;;) {
    const int32_t error = fsObjectTick(file);
    if (!(error >= kErrorIoIncomplete && (error <= kErrorIoPending || error == kErrorContinue))) {
      return error;
    }
    video::videoMainUpdateUILoadingScreen();
    if (notify->func == nullptr) {
      continue;
    }
    if (platform::TickCount() - last < notify->freq) {
      continue;
    }
    last = platform::TickCount();
    notify->func();
  }
}
DETIP_NATIVE(sub_82213A08, fsSyncIO);

// fsOpenFile(file, path, access, creation): a new file object for path into *file (null on failure). Opening for
// writing with a creation that makes the file first makes its directory. Returns the error. The path goes to the
// platform as the game wrote it, its drive mapped there (fs_pending.h).
int32_t fsOpenFile(FSObject_s** file, const char* path, uint32_t access, uint32_t creation) {
  FSObject_s* object = nullptr;
  int32_t error = fsObjectCreate(&object);
  if (error == 0) {
    libcmt::strncpy_s(object->filename, sizeof(object->filename), path, sizeof(object->filename) - 1);
  }
  if ((access & kGenericWrite) != 0 && creation != 0 && (creation <= 2 || creation == 4)) {
    error = fsCreateDirectoryForFile(path);
  }
  bool failed = error != 0;
  if (!failed) {
    // Retail quirk: when the object could not be made but making the directory then succeeded, the handle is stored
    // through the null object (guest address 8); natively that store is skipped, and the handle leaks as it does there.
    const platform::Handle handle = platform::FileCreate(path, access, kShareAll, creation, kOpenFlags);
    if (object != nullptr) {
      object->handle = handle;
    }
    if (handle == platform::kInvalidHandle) {
      error = static_cast<int32_t>(platform::LastError());
      failed = error != 0;
    }
  }
  if (failed && object != nullptr) {
    object->state = kObjectDeleted;
    fsObjectDelete(object);
    object = nullptr;
  }
  *file = object;
  TrapError(kNameOpenFile, path, error);
  return error;
}
DETIP_NATIVE(sub_82213A88, fsOpenFile);

}  // namespace detip::native::fs
