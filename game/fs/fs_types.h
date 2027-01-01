#pragma once

// fs, native (stage 2): the structures of stage 1 game/fs/fs_types.h on host data.
//
// Same names, fields and order as the guest structures, little endian, every guest address a Ptr and every callback
// an Fn. A kernel handle is a platform::Handle, a 32 bit number as on the console, so the file object keeps the
// guest's size in 32 bit pointer mode. The critical sections are recursive mutexes, as theirs were.

#include <cstdint>
#include <mutex>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs_pending.h"

namespace detip::native::fs {

struct FSObject_s;

// What a file object's pending IO reports to once it finished: the file, the IO's error and the reference given.
using fsIoCallback = void (*)(FSObject_s* file, int32_t error, void* reference);

// FSObject_s: an open file in the object list (fsObjectCreate, 82212F40).
struct FSObject_s {
  Ptr<FSObject_s> prev;  // the previous object; for the first, the workspace, whose first two fields are laid out alike
  Ptr<FSObject_s> next;
  platform::Handle handle;  // kInvalidHandle while closed
  char filename[260];
  uint32_t state;  // kObjectIdle, kObjectPending, or kObjectDeleted (deleted on its next tick)
  platform::Overlapped_s overlapped;  // offset is where the next IO starts; the bytes each read moved are added
  Fn<fsIoCallback> callback;  // when the pending IO finishes
  Ptr<void> reference;
};

inline constexpr uint32_t kObjectIdle = 0;
inline constexpr uint32_t kObjectPending = 1;
inline constexpr uint32_t kObjectDeleted = 2;

// fsObjectWorkspace_s: the object list and its lock, at 0x82C3A684 (fsObjectCreate, 82212F40). Its first two fields
// stand where a file object's prev and next are, so the first object's prev can point at it and unlinking writes head.
struct fsObjectWorkspace_s {
  Ptr<void> unknown_00;
  Ptr<FSObject_s> head;  // the first FSObject_s
  int32_t numObjects;
  int32_t numPendingIO;
  std::recursive_mutex lock;
};

// What a scatter read's callback is told and asked: the file, the read's error and the reference, then where the next
// read goes (its file offset, whether it is compressed, its destination and size), which it fills in.
using fsScatterCallback = int32_t (*)(FSObject_s* file, int32_t error, void* reference, uint32_t* fileOffset, uint32_t* compressed, Ptr<uint8_t>* dest, uint32_t* destSize);

// The scatter read of a file (fsReadFileScatter, 822131A0): a buffer of whole 2 KB sectors after this header that is
// refilled from the file and handed out to the reads the callback asks for.
struct fsScatterRead_s {
  uint32_t bufferOffset;  // the file offset of the buffer, sector aligned
  uint32_t fileOffset;    // the file offset of the next byte handed out
  uint32_t compressed;    // what the callback says of its next read
  Ptr<uint8_t> buffer;    // just past this header
  uint32_t bufferPos;
  uint32_t bufferSize;
  Ptr<uint8_t> dest;  // the callback's current read
  uint32_t destPos;
  uint32_t destSize;
  uint8_t unknown_24[24];
  Fn<fsScatterCallback> callback;
  Ptr<void> reference;
  uint8_t unknown_44[4];
};

// A write stream over a file (fsFlushStream, 822135B0), kept in a list at 0x82C3AE7C.
struct fsStream_s {
  uint8_t unknown_00[4];
  Ptr<fsStream_s> next;
  Ptr<FSObject_s> file;
  uint8_t unknown_0C[4];
  uint32_t size;  // the buffer's size
  Ptr<uint8_t> buffer;
  uint8_t unknown_18[4];
  uint32_t used;  // bytes written to the buffer; the rest is padded with spaces
  int32_t dirty;
  int32_t readOnly;
};

// What an open queued for the async thread reports to: the reference, the new file object (null on failure) and the
// error.
using fsOpenCallback = void (*)(void* reference, FSObject_s* file, int32_t error);

// fsThreadAsyncFileOpenUnit_s: an open queued for the async thread (fsThreadAsyncAddFileOpenOperation, 82213760).
struct fsThreadAsyncFileOpenUnit_s {
  char path[260];
  uint32_t access;
  uint32_t creation;
  Fn<fsOpenCallback> callback;
  Ptr<void> reference;
};

// What a decompress queued for the async thread reports to: the reference, and 1 when the output was not the size
// expected.
using fsDecompressCallback = void (*)(void* reference, uint32_t failed);

// fsThreadAsyncDecompressUnit_s: a zlib decompress queued for the async thread (MeProcessDecompressOperations).
struct fsThreadAsyncDecompressUnit_s {
  Ptr<const uint8_t> source;
  uint32_t sourceSize;
  Ptr<uint8_t> dest;
  uint32_t destSize;
  Fn<fsDecompressCallback> callback;
  Ptr<void> reference;
};

// fsThreadAsyncWorkspace_s: the async thread's queues at 0x82C3AE80 (fsThreadAsyncInit, 822136B8).
struct fsThreadAsyncWorkspace_s {
  ds::dsList2_s openList;        // fsThreadAsyncFileOpenUnit_s
  ds::dsList2_s decompressList;  // fsThreadAsyncDecompressUnit_s, in blocks of an open unit's size as the guest made it
  std::recursive_mutex openLock;
  std::recursive_mutex decompressLock;
  platform::Handle event;  // set when an operation is queued
};

// What fsSyncIO calls while it waits, and how often (syncNotifyFunc and syncNotifyFreq at 0x83D28F0C).
using fsSyncNotifyFunc = void (*)();
struct fsSyncNotify_s {
  Fn<fsSyncNotifyFunc> func;
  uint32_t freq;  // milliseconds
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/fs/fs_types.h).
static_assert(sizeof(platform::Overlapped_s) == 0x14 && sizeof(FSObject_s) == 0x130 && sizeof(fsScatterRead_s) == 0x48);
static_assert(sizeof(fsThreadAsyncFileOpenUnit_s) == 0x114 && sizeof(fsThreadAsyncDecompressUnit_s) == 0x18 && sizeof(fsStream_s) == 0x28);
#endif

}  // namespace detip::native::fs
