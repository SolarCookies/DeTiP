// fs_game_file, native: files inside a mounted save content (or on the game drive): opening, writing and closing them.

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::fs {

namespace {

constexpr const char* kContentPathFormat = "%s:\\%s";
constexpr const char* kGamePathFormat = "GAME:\\%s";
constexpr uint32_t kNameSize = 256;
constexpr uint32_t kStatusPending = 259;
constexpr uint32_t kOpenAlways = 4;
constexpr int32_t kErrorAlreadyExists = 183;
constexpr uint32_t kFileHeaderSize = 1024;
constexpr uint32_t kFileBegin = 0;

// The file's overlapped made ready for an IO at offset: its event closed, the rest cleared.
void ResetOverlapped(fsGameFileInst_s* file, uint32_t offset) {
  if (file->overlapped.event != 0) {
    platform::HandleClose(file->overlapped.event);
  }
  gl::glMemClear1(&file->overlapped, 0, sizeof(platform::Overlapped_s));
  file->overlapped.offset = offset;
}

}  // namespace

// fsGameFileInstInit(file, contentInst, name): a new closed file into *file, named in the mounted content (its root
// name as the drive) or on the game drive without one.
void fsGameFileInstInit(Ptr<fsGameFileInst_s>* file, fsGameContentInst_s* contentInst, const char* name) {
  *file = static_cast<fsGameFileInst_s*>(gl::glMemAllocCleared(sizeof(fsGameFileInst_s)));
  (*file)->handle = platform::kInvalidHandle;
  (*file)->contentInst = contentInst;
  (*file)->pending = 0;
  (*file)->closed = 1;
  libcmt::strncpy_s((*file)->name, kNameSize, name, kNameSize - 1);
  char* path = (*file)->path;
  if (contentInst != nullptr) {
    libcmt::sprintf_s(path, kNameSize, kContentPathFormat, contentInst->rootName, name);
  } else {
    libcmt::sprintf_s(path, kNameSize, kGamePathFormat, name);
  }
}
DETIP_NATIVE(sub_82212AB8, fsGameFileInstInit);

// fsGameFileInstTick(file): the running IO checked; once it finished, the file's size is read again, else its error
// kept.
void fsGameFileInstTick(fsGameFileInst_s* file) {
  if (file->pending == 0 || file->overlapped.internal == kStatusPending) {
    return;
  }
  uint32_t transferred = 0;
  if (platform::FileGetOverlappedResult(file->handle, &file->overlapped, &transferred, 0) != 0) {
    file->pending = 0;
    file->size = platform::FileGetSize(file->handle, nullptr);
  } else {
    file->lastError = platform::LastError();
  }
}
DETIP_NATIVE(sub_82212B68, fsGameFileInstTick);

// fsGameFileInstCloseFile(file): the handle closed unless it is already. Returns 1.
int32_t fsGameFileInstCloseFile(fsGameFileInst_s* file) {
  if (file->closed == 0) {
    meFsGameFileClearOverlapped(file, 0);
    platform::HandleClose(file->handle);
    file->handle = platform::kInvalidHandle;
    file->closed = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82212BF8, fsGameFileInstCloseFile);

// meFsGameInstOpenFile(file, access, share, unused, flags, size): the file opened (made when missing) and, given a
// size, set to it plus a 1 KB header; its times read. Returns 1, or 0 when it could not be opened. Native only: a size
// means that the file is written, which goes beside it until fsGameFileInstComplete.
int32_t meFsGameInstOpenFile(fsGameFileInst_s* file, uint32_t access, uint32_t share, uint32_t unused, uint32_t flags, uint32_t size) {
  ResetOverlapped(file, 0);
  const platform::Handle handle = platform::FileCreate(file->path, access, share, kOpenAlways, flags);
  file->handle = handle;
  if (handle == platform::kInvalidHandle) {
    const int32_t error = static_cast<int32_t>(platform::LastError());
    file->lastError = static_cast<uint32_t>(error);
    if (error != kErrorAlreadyExists) {
      platform::LogFileError("meFsGameInstOpenFile", file->path, error);  // native only: a read only save, for one
      return 0;
    }
  }
  file->closed = 0;
  if (size != 0) {
    if (platform::FileReplaceBegin(file->handle) == 0) {
      file->lastError = platform::LastError();
      fsGameFileInstCloseFile(file);
      return 0;
    }
    platform::FileSetPointer(file->handle, static_cast<int32_t>(size + kFileHeaderSize), nullptr, kFileBegin);
    platform::FileSetEnd(file->handle);
  }
  if (platform::FileGetTimes(file->handle, &file->creationTime, &file->lastAccessTime, &file->lastWriteTime) == 0) {
    platform::LastError();
  }
  return 1;
}
DETIP_NATIVE(sub_82212C50, meFsGameInstOpenFile);

// meFsGameInstWriteFile(file, buffer, size, offset): a write at offset (in the background), or at once at the file
// pointer for -1. Returns 1 when it is done or running, else 0.
int32_t meFsGameInstWriteFile(fsGameFileInst_s* file, const void* buffer, uint32_t size, int32_t offset) {
  platform::Overlapped_s* overlapped = nullptr;
  if (offset != -1) {
    meFsGameFileClearOverlapped(file, static_cast<uint32_t>(offset));
    overlapped = &file->overlapped;
  }
  uint32_t written = 0;
  if (platform::FileWrite(file->handle, buffer, size, &written, overlapped) != 0) {
    return 1;
  }
  const int32_t error = static_cast<int32_t>(platform::LastError());
  file->lastError = static_cast<uint32_t>(error);
  if (error != kErrorIoPending) {
    return 0;
  }
  file->pending = 1;
  return 1;
}
DETIP_NATIVE(sub_82212D38, meFsGameInstWriteFile);

// fsGameFileInstComplete(file, bytes): native only: the file is written, `bytes` in all: once closed it takes the place
// of the old one, which otherwise stays. Returns 0 when bytes are missing.
int32_t fsGameFileInstComplete(fsGameFileInst_s* file, uint32_t bytes) {
  if (platform::FileReplaceComplete(file->handle, bytes) != 0) {
    return 1;
  }
  file->lastError = platform::LastError();
  return 0;
}

// meFsGameFileClearOverlapped(file, offset): the overlapped made ready for an IO at offset.
void meFsGameFileClearOverlapped(fsGameFileInst_s* file, uint32_t offset) {
  ResetOverlapped(file, offset);
}
DETIP_NATIVE(sub_82212DC0, meFsGameFileClearOverlapped);

}  // namespace detip::native::fs
