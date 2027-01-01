// fs_file, native: the file system functions stage 1 keeps in game/fx/fx_effect/fx_effect_base.cpp, where the source
// map put them (they are fs_main's neighbours between fsReadFile and the effects): writing, the game volume's file
// system, whether a file exists, setting the offset, and loading a whole file.

#include <cstdint>

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::fs {

namespace {

// The function names fsErrorTrapEx reports.
constexpr const char* kNameWriteFile = "fsWriteFile";
constexpr const char* kNameSetFileOffset = "fsSetFileOffset";
constexpr const char* kNameLoadFile = "fsLoadFile";
constexpr const char* kNameLoadCompleted = "meLoadFileCompleted";

// The volume and the file system names fsGetFileSystemType tells apart.
constexpr const char* kGameVolume = "GAME:\\";
constexpr const char* kNameGdfx = "GDFX";  // the disc: 2
constexpr const char* kNameFatx = "FATX";  // a hard drive or memory unit: 1
constexpr const char* kNameUdfx = "UDFX";  // 3
constexpr uint32_t kFileSystemNameSize = 16;

constexpr int32_t kErrorInvalidParameter = 87;
constexpr int32_t kErrorNotEnoughMemory = 8;
constexpr int32_t kErrorDirectory = 267;
constexpr int32_t kSector = 2048;

// A byte count rounded away from zero to whole 2 KB sectors (the remainder as the original takes it: srawi, addze).
int32_t RoundToSectors(int32_t bytes) {
  const int32_t remainder = bytes - (bytes / kSector) * kSector;
  if (remainder > 0) {
    return bytes - remainder + kSector;
  }
  if (remainder < 0) {
    return bytes - remainder;
  }
  return bytes;
}

}  // namespace

// fsWriteFile(file, buffer, size): an overlapped write of the buffer started once the file's last IO finished, the
// file marked pending and counted in the workspace's pending IO. Returns the error (0 when the write is under way).
int32_t fsWriteFile(FSObject_s* file, const void* buffer, uint32_t size) {
  int32_t error = fsSyncIO(file, 1);
  if (error == 0) {
    file->callback = nullptr;
    file->reference = nullptr;
    bool started = platform::FileWrite(file->handle, buffer, size, nullptr, &file->overlapped) != 0;
    if (!started) {
      error = static_cast<int32_t>(platform::LastError());
      if (error == kErrorIoPending) {
        error = 0;
      }
      started = error == 0;
    }
    if (started) {
      fsObjectWorkspace_s* workspace = fsObjectGetWorkspace();
      ++workspace->numPendingIO;
      file->state = kObjectPending;
    }
  }
  TrapError(kNameWriteFile, file->filename, error);
  return error;
}
DETIP_NATIVE(sub_822141C8, fsWriteFile);

// fsGetFileSystemType(): the file system of the game volume: 2 for GDFX (the disc), 1 for FATX, 3 for UDFX, 0 for
// another or when the volume cannot be read. The installed content is on a PC drive, so natively this is 0.
int32_t fsGetFileSystemType() {
  char fileSystemName[kFileSystemNameSize];
  if (platform::VolumeGetFileSystemName(kGameVolume, fileSystemName, kFileSystemNameSize) == 0) {
    return 0;
  }
  if (gl::glStringCompare(fileSystemName, kNameGdfx) == 0) {
    return 2;
  }
  if (gl::glStringCompare(fileSystemName, kNameFatx) == 0) {
    return 1;
  }
  return gl::glStringCompare(fileSystemName, kNameUdfx) == 0 ? 3 : 0;
}
DETIP_NATIVE(sub_822142A0, fsGetFileSystemType);

// fsCheckFileExists(path): 0 when the path names a file, ERROR_DIRECTORY when it names a directory, else the error of
// reading its attributes.
uint32_t fsCheckFileExists(const char* path) {
  const uint32_t attributes = platform::PathGetAttributes(path);
  if (attributes == kInvalidAttributes) {
    return platform::LastError();
  }
  return (attributes & kFileAttributeDirectory) != 0 ? static_cast<uint32_t>(kErrorDirectory) : 0u;
}
DETIP_NATIVE(sub_82214368, fsCheckFileExists);

// fsSetFileOffset(file, offset): where the file's next IO starts, once its last IO finished; an offset that is not a
// whole number of sectors fails with ERROR_INVALID_PARAMETER. Returns the error.
int32_t fsSetFileOffset(FSObject_s* file, int32_t offset) {
  int32_t error = fsSyncIO(file, 1);
  if (error == 0) {
    if (offset != 0 && offset != RoundToSectors(offset)) {
      error = kErrorInvalidParameter;
    } else {
      file->overlapped.offset = static_cast<uint32_t>(offset);
      file->overlapped.internal = 0;
      file->overlapped.internalHigh = 0;
      file->overlapped.offsetHigh = 0;
      fsSetFilePointer(file, static_cast<uint32_t>(offset));
      return 0;
    }
  }
  TrapError(kNameSetFileOffset, file->filename, error);
  return error;
}
DETIP_NATIVE(sub_822143B8, fsSetFileOffset);

// fsLoadFile(path, data, size): the whole file read into a new buffer of whole sectors, *data and *size set (both 0 on
// failure). Returns the error. Retail quirk: a file whose size cannot be read is left open.
int32_t fsLoadFile(const char* path, void** data, uint32_t* size) {
  FSObject_s* file = nullptr;
  int32_t error = fsOpenFile(&file, path, kGenericRead, kOpenExisting);
  bool loaded = false;
  if (error == 0) {
    uint32_t bytes = 0;
    error = fsGetFileSize(file, &bytes);
    if (error == 0) {
      const uint32_t allocation = static_cast<uint32_t>(RoundToSectors(static_cast<int32_t>(bytes)));
      void* buffer = gl::glMemAlloc(allocation);
      *size = bytes;
      *data = buffer;
      if (buffer == nullptr) {
        error = kErrorNotEnoughMemory;
      } else {
        error = fsReadFile(file, buffer, allocation, &meLoadFileCompleted, nullptr);
        if (error == 0) {
          error = fsSyncIO(file, 1);
          loaded = error == 0;
        }
        if (!loaded) {
          gl::glMemFree(buffer);
        }
      }
    }
  }
  if (!loaded) {
    *data = nullptr;
    *size = 0;
  }
  TrapError(kNameLoadFile, path, error);
  return error;
}
DETIP_NATIVE(sub_822144A0, fsLoadFile);

// meLoadFileCompleted(file, error): fsLoadFile's read finished: its error reported, the file closed. The reference
// fsReadFile hands every callback is not looked at.
void meLoadFileCompleted(FSObject_s* file, int32_t error, void* reference) {
  TrapError(kNameLoadCompleted, file->filename, error);
  fsCloseFile(file);
}
DETIP_NATIVE(sub_822145F8, meLoadFileCompleted);

}  // namespace detip::native::fs
