// fs_util, native: the file calls the game makes: closing, directories, file pointers, sizes and asynchronous reads.
//
// Stage 1's fsCloseFile also logs every close behind a setting of the recompiled build, a debugging aid with no part
// in the game; it is left out.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"

namespace detip::native::fs {

namespace {

constexpr const char* kNameCloseFileHandle = "fsCloseFileHandle";
constexpr const char* kNameCloseFile = "fsCloseFile";
constexpr const char* kNameCreateDirectoryForFile = "fsCreateDirectoryForFile";
constexpr const char* kNameCreateDirectory = "fsCreateDirectory";
constexpr const char* kNameSetFilePointerEx = "fsSetFilePointerEx";
constexpr const char* kNameSetFilePointer = "fsSetFilePointer";
constexpr const char* kNameGetFileSizeEx = "fsGetFileSizeEx";
constexpr const char* kNameGetFileSize = "fsGetFileSize";
constexpr const char* kNameReadFile = "fsReadFile";

constexpr int32_t kErrorPathNotFound = 15;
constexpr int32_t kErrorAlreadyExists = 183;
constexpr int32_t kErrorFileTooLarge = 1;
constexpr uint32_t kFileBegin = 0;

// What an existing path is to a directory maker: 0 for a directory, ERROR_ALREADY_EXISTS for a file.
int32_t ExistingPathError(uint32_t attributes) {
  return (attributes & kFileAttributeDirectory) != 0 ? 0 : kErrorAlreadyExists;
}

int32_t LastError() {
  return static_cast<int32_t>(platform::LastError());
}

}  // namespace

// fsCloseFileHandle(object): the file's handle closed, the object kept. Returns the error.
int32_t fsCloseFileHandle(FSObject_s* object) {
  const platform::Handle handle = object->handle;
  if (handle == platform::kInvalidHandle) {
    return 0;
  }
  if (platform::HandleClose(handle) != 0) {
    object->state = kObjectIdle;
    object->handle = platform::kInvalidHandle;
    return 0;
  }
  const int32_t error = LastError();
  TrapError(kNameCloseFileHandle, object->filename, error);
  return error;
}
DETIP_NATIVE(sub_82213BB8, fsCloseFileHandle);

// fsCloseFile(object): the handle closed and the object deleted on its next tick. Returns the error.
int32_t fsCloseFile(FSObject_s* object) {
  const int32_t error = fsCloseFileHandle(object);
  if (error == 0) {
    object->state = kObjectDeleted;
    return 0;
  }
  TrapError(kNameCloseFile, object->filename, error);
  return error;
}
DETIP_NATIVE(sub_82213C58, fsCloseFile);

// makeDirectory(path): the directory made unless it exists. Returns the error (183 when a file is in the way).
int32_t makeDirectory(const char* path) {
  const uint32_t attributes = platform::PathGetAttributes(path);
  if (attributes != kInvalidAttributes) {
    return ExistingPathError(attributes);
  }
  if (platform::DirectoryCreate(path) != 0) {
    return 0;
  }
  return LastError();
}
DETIP_NATIVE(sub_82213CE0, makeDirectory);

// fsCreateDirectoryForFile(path): every directory on the way to the file made. Returns the error, 15 for a path with
// no directory.
int32_t fsCreateDirectoryForFile(const char* path) {
  char directory[kPathSize];
  libcmt::strncpy_s(directory, kPathSize, path, kPathSize - 1);
  char* last = strrchr(directory, '\\');
  int32_t error;
  if (last == nullptr) {
    error = kErrorPathNotFound;
  } else {
    *last = 0;
    error = fsCreateDirectory(directory);
  }
  TrapError(kNameCreateDirectoryForFile, path, error);
  return error;
}
DETIP_NATIVE(sub_82213D70, fsCreateDirectoryForFile);

// fsCreateDirectory(path): the directory and every one above it made. Returns the error.
int32_t fsCreateDirectory(const char* path) {
  int32_t error = 0;
  const uint32_t attributes = platform::PathGetAttributes(path);
  if (attributes != kInvalidAttributes) {
    error = ExistingPathError(attributes);
  } else {
    char partial[kPathSize];
    libcmt::strncpy_s(partial, kPathSize, path, kPathSize - 1);
    char* separator = std::strchr(partial, '\\');
    while (separator != nullptr && error == 0) {
      *separator = 0;
      error = makeDirectory(partial);
      *separator = '\\';
      separator = std::strchr(separator + 1, '\\');
    }
    if (error == 0) {
      error = makeDirectory(partial);
    }
  }
  TrapError(kNameCreateDirectory, path, error);
  return error;
}
DETIP_NATIVE(sub_82213E20, fsCreateDirectory);

// fsSetFilePointerEx(object, offset): the file pointer moved to offset from the start. Returns the error.
int32_t fsSetFilePointerEx(FSObject_s* object, uint64_t offset) {
  if (platform::FileSetPointer64(object->handle, offset, nullptr, kFileBegin) != 0) {
    return 0;
  }
  const int32_t error = LastError();
  TrapError(kNameSetFilePointerEx, object->filename, error);
  return error;
}
DETIP_NATIVE(sub_82213F18, fsSetFilePointerEx);

// fsSetFilePointer(object, offset): fsSetFilePointerEx with a 32 bit offset.
int32_t fsSetFilePointer(FSObject_s* object, uint32_t offset) {
  const int32_t error = fsSetFilePointerEx(object, static_cast<uint64_t>(offset));
  TrapError(kNameSetFilePointer, object->filename, error);
  return error;
}
DETIP_NATIVE(sub_82213FA8, fsSetFilePointer);

// fsGetFileSize(object, size): the file's size into *size. Returns the error, 1 for a file of 4 GB or more.
int32_t fsGetFileSize(FSObject_s* object, uint32_t* size) {
  uint64_t large = 0;
  int32_t error = 0;
  if (platform::FileGetSize64(object->handle, &large) == 0) {
    error = LastError();
    TrapError(kNameGetFileSizeEx, object->filename, error);
  }
  if (error == 0) {
    *size = static_cast<uint32_t>(large);
    if (static_cast<uint32_t>(large >> 32) != 0) {
      error = kErrorFileTooLarge;
    }
  }
  TrapError(kNameGetFileSize, object->filename, error);
  return error;
}
DETIP_NATIVE(sub_82214020, fsGetFileSize);

// fsReadFile(object, dest, size, callback, reference): an asynchronous read started at the file's offset, once the
// IO before it is done; fsObjectTick calls back when it finishes. Returns the error.
int32_t fsReadFile(FSObject_s* object, void* dest, uint32_t size, fsIoCallback callback, void* reference) {
  int32_t error = fsSyncIO(object, 1);
  if (error == 0) {
    object->callback = callback;
    object->reference = reference;
    if (platform::FileRead(object->handle, dest, size, nullptr, &object->overlapped) == 0) {
      error = LastError();
      if (error == kErrorIoPending) {
        error = 0;
      }
    }
    if (error == 0) {
      fsObjectWorkspace_s* workspace = fsObjectGetWorkspace();
      ++workspace->numPendingIO;
      object->state = kObjectPending;
    }
  }
  TrapError(kNameReadFile, object->filename, error);
  return error;
}
DETIP_NATIVE(sub_822140F0, fsReadFile);

// strrchr(string, character): the last place character is in string (the terminator for 0), or null.
char* strrchr(char* string, int32_t character) {
  const uint32_t wanted = static_cast<uint32_t>(character);
  if (wanted == 0) {
    char* end = string;
    while (*end != 0) {
      ++end;
    }
    return end;
  }
  char* last = nullptr;
  for (char* p = string;; ++p) {
    const uint32_t c = static_cast<uint8_t>(*p);
    if (c == wanted) {
      last = p;
    } else if (c == 0) {
      return last;
    }
  }
}
DETIP_NATIVE(sub_82ADFFB0, strrchr);

}  // namespace detip::native::fs
