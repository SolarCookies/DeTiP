// fs_scatter, native: scatter reads: a file streamed through a sector aligned buffer into the reads a callback names in
// turn.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::fs {

namespace {

constexpr const char* kNameReadFileScatter = "fsReadFileScatter";
constexpr const char* kNameCreateScatterBuffer = "meCreateScatterBuffer";
constexpr const char* kNameReadFromFile = "meReadFromFile";
constexpr const char* kNameNotifyUser = "meNotifyUser";

constexpr uint32_t kSectorSize = 2048;
constexpr uint32_t kMaxBuffer = 0x20000;
constexpr uint32_t kHeaderSize = sizeof(fsScatterRead_s);
constexpr int32_t kErrorOutOfMemory = 8;
constexpr int32_t kErrorMoreData = 234;

// Retail has one scatter reader, the bundle streamer, whose first read is fixed at 40 bytes.
constexpr uint32_t kFirstReadSize = 40;

}  // namespace

// fsReadFileScatter(file, dest, size, callback, reference): starts a scatter read of the file whose first read fills
// dest. The buffer covers the file up to 128 KB, rounded up to whole sectors. The first read is 40 bytes whatever size
// says. Retail also ignores callback, calling meLoadBundleUpdate, the one callback its one caller passes; natively the
// callback given is called (the native bundle streamer opens bundles through the assets layer and never scatter
// reads). Returns the error, 0 when the read started.
int32_t fsReadFileScatter(FSObject_s* file, void* dest, uint32_t size, fsScatterCallback callback, void* reference) {
  uint32_t fileSize = 0;
  int32_t error = fsGetFileSize(file, &fileSize);
  if (error == 0) {
    uint32_t bufferSize = fileSize;
    bufferSize = std::min(bufferSize, kMaxBuffer);
    const int32_t rest = static_cast<int32_t>(bufferSize) % static_cast<int32_t>(kSectorSize);
    if (rest > 0) {
      bufferSize = bufferSize - rest + kSectorSize;
    } else if (rest < 0) {
      bufferSize -= rest;
    }
    fsScatterRead_s* scatter = static_cast<fsScatterRead_s*>(gl::glMemAlloc(bufferSize + kHeaderSize));
    if (scatter != nullptr) {
      scatter->bufferSize = bufferSize;
      scatter->bufferOffset = 0;
      scatter->fileOffset = 0;
      scatter->compressed = 0;
      scatter->buffer = reinterpret_cast<uint8_t*>(scatter) + kHeaderSize;
      scatter->bufferPos = 0;
      scatter->dest = nullptr;
      scatter->destPos = 0;
      scatter->destSize = 0;
      scatter->dest = static_cast<uint8_t*>(dest);
      scatter->callback = callback;
      scatter->destSize = kFirstReadSize;
      scatter->reference = reference;
      error = meReadFromFile(file, 0, scatter);
      if (error == 0) {
        return 0;
      }
    } else {
      error = kErrorOutOfMemory;
      fsErrorTrapEx(kNameCreateScatterBuffer, nullptr, kErrorOutOfMemory);
    }
    if (scatter != nullptr) {
      gl::glMemFree(scatter);
    }
  }
  TrapError(kNameReadFileScatter, file->filename, error);
  return error;
}
DETIP_NATIVE(sub_822131A0, fsReadFileScatter);

// meReadFromFile(file, offset, scatter): the buffer refilled from the sector holding offset, asynchronously, with
// meReadScatterUpdate to hear back. Returns the error.
int32_t meReadFromFile(FSObject_s* file, uint32_t offset, fsScatterRead_s* scatter) {
  int32_t error = fsSyncIO(file, 1);
  if (error == 0) {
    const int32_t rest = static_cast<int32_t>(offset) % static_cast<int32_t>(kSectorSize);
    uint32_t aligned = offset;
    if (rest > 0) {
      aligned = offset - rest;
    } else if (rest < 0) {
      aligned = offset - rest - kSectorSize;
    }
    scatter->bufferOffset = aligned;
    error = fsSetFileOffset(file, static_cast<int32_t>(aligned));
    if (error == 0) {
      error = fsReadFile(file, scatter->buffer, scatter->bufferSize, &meReadScatterUpdate, scatter);
    }
  }
  scatter->bufferPos = scatter->fileOffset - scatter->bufferOffset;
  TrapError(kNameReadFromFile, file->filename, error);
  return error;
}
DETIP_NATIVE(sub_82213308, meReadFromFile);

// meReadScatterUpdate(file, error, scatter): the buffer just read (234, more data) is handed out to the callback's
// reads until it runs dry (read the next sectors) or the callback is done (0) or fails; then the scatter is freed.
void meReadScatterUpdate(FSObject_s* file, int32_t error, void* reference) {
  fsScatterRead_s* scatter = static_cast<fsScatterRead_s*>(reference);
  if (error == kErrorMoreData) {
    for (;;) {
      const uint32_t destPos = scatter->destPos;
      const int32_t wanted = static_cast<int32_t>(scatter->destSize - destPos);
      const uint32_t bufferPos = scatter->bufferPos;
      int32_t count = static_cast<int32_t>(scatter->bufferSize - bufferPos);
      const uint8_t* source = scatter->buffer + bufferPos;
      uint8_t* target = scatter->dest + destPos;
      count = std::min(count, wanted);
      std::memcpy(target, source, static_cast<uint32_t>(count));
      const uint32_t newBufferPos = static_cast<uint32_t>(count) + scatter->bufferPos;
      const uint32_t newDestPos = scatter->destPos + static_cast<uint32_t>(count);
      scatter->bufferPos = newBufferPos;
      scatter->destPos = newDestPos;
      error = count == wanted ? 0 : kErrorContinue;
      scatter->fileOffset = newBufferPos + scatter->bufferOffset;
      if (error == 0) {
        error = meNotifyUser(file, 0, scatter);
        if (error == 0) {
          gl::glMemFree(scatter);
          return;
        }
      }
      if (error == kErrorContinue) {
        scatter->bufferPos = scatter->fileOffset - scatter->bufferOffset;
        if (scatter->bufferPos < scatter->bufferSize) {
          continue;
        }
        break;
      }
      if (error != kErrorMoreData) {
        break;
      }
    }
  }
  if (error == kErrorContinue) {
    error = meReadFromFile(file, scatter->fileOffset, scatter);
  }
  if (error == 0) {
    return;
  }
  meNotifyUser(file, error, scatter);
  gl::glMemFree(scatter);
}
DETIP_NATIVE(sub_822133F8, meReadScatterUpdate);

// meNotifyUser(file, error, scatter): the callback hears of the finished read and names the next one (or returns 0
// when done). Returns what it returned; at 1246 the next read starts empty.
int32_t meNotifyUser(FSObject_s* file, int32_t error, fsScatterRead_s* scatter) {
  const int32_t result = scatter->callback(file, error, scatter->reference.get(), &scatter->fileOffset, &scatter->compressed, &scatter->dest, &scatter->destSize);
  if (result == kErrorContinue) {
    scatter->destPos = 0;
    return kErrorContinue;
  }
  TrapError(kNameNotifyUser, file->filename, result);
  return result;
}
DETIP_NATIVE(sub_82213520, meNotifyUser);

}  // namespace detip::native::fs
