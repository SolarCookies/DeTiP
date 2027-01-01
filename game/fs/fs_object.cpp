// fs_object, native: file objects: the locked list of open files, and ticking a pending IO to its end.

#include <cstddef>
#include <mutex>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::fs {

namespace {

constexpr const char* kNameObjectCreate = "fsObjectCreate";
constexpr int32_t kErrorOutOfMemory = 14;

// The workspace standing as the node before the first object: its first two fields are laid out as an object's prev
// and next.
FSObject_s* WorkspaceAsNode(fsObjectWorkspace_s* workspace) {
  static_assert(offsetof(fsObjectWorkspace_s, head) == offsetof(FSObject_s, next));
  return reinterpret_cast<FSObject_s*>(workspace);
}

}  // namespace

// The object list (the guest's static at 0x82C3A684), made on first use. It is allocated so that in 32 bit pointer
// mode the first object's prev can point at it.
fsObjectWorkspace_s* fsObjectGetWorkspace() {
  static fsObjectWorkspace_s* const workspace = New<fsObjectWorkspace_s>();
  return workspace;
}

// fsObjectCreate(object): a new closed file object at the head of the list into *object. Returns 0, or 14 when out of
// memory (reported, *object untouched).
int32_t fsObjectCreate(FSObject_s** object) {
  fsObjectWorkspace_s* workspace = fsObjectGetWorkspace();
  int32_t error = 0;
  {
    std::lock_guard<std::recursive_mutex> guard(workspace->lock);
    FSObject_s* created = static_cast<FSObject_s*>(gl::glMemAlloc(sizeof(FSObject_s)));
    if (created != nullptr) {
      FSObject_s* const head = workspace->head;
      workspace->head = created;
      *object = created;
      created->prev = WorkspaceAsNode(workspace);
      created->next = head;
      if (head != nullptr) {
        head->prev = created;
      }
      ++workspace->numObjects;
      created->handle = platform::kInvalidHandle;
      created->state = kObjectIdle;
      created->overlapped.internal = 0;
      created->overlapped.internalHigh = 0;
      created->overlapped.offset = 0;
      created->overlapped.offsetHigh = 0;
      created->overlapped.event = 0;
    } else {
      error = kErrorOutOfMemory;
    }
  }
  TrapError(kNameObjectCreate, nullptr, error);
  return error;
}
DETIP_NATIVE(sub_82212F40, fsObjectCreate);

// fsObjectDelete(object): the object out of the list and freed.
void fsObjectDelete(FSObject_s* object) {
  fsObjectWorkspace_s* workspace = fsObjectGetWorkspace();
  std::lock_guard<std::recursive_mutex> guard(workspace->lock);
  if (object == nullptr) {
    return;
  }
  if (object->prev != nullptr) {
    object->prev->next = object->next;
  }
  if (object->next != nullptr) {
    object->next->prev = object->prev;
  }
  object->prev = nullptr;
  object->next = nullptr;
  gl::glMemFree(object);
  --workspace->numObjects;
}
DETIP_NATIVE(sub_82213018, fsObjectDelete);

// fsObjectTick(object): a pending IO checked: still going returns 1246; finished, the bytes moved advance the offset
// and the object's callback runs (1246 again when it started another IO). Returns the IO's error. A closed object is
// deleted.
int32_t fsObjectTick(FSObject_s* object) {
  const uint32_t state = object->state;
  if (state < kObjectPending) {
    return 0;
  }
  if (state != kObjectPending) {
    if (state < 3) {
      fsObjectDelete(object);
    }
    return 0;
  }
  uint32_t transferred = 0;
  int32_t error = 0;
  if (platform::FileGetOverlappedResult(object->handle, &object->overlapped, &transferred, 0) == 0) {
    error = static_cast<int32_t>(platform::LastError());
    if (error >= kErrorIoIncomplete && error <= kErrorIoPending) {
      return kErrorContinue;
    }
    transferred = 0;
  }
  fsObjectWorkspace_s* workspace = fsObjectGetWorkspace();
  --workspace->numPendingIO;
  const uint32_t moved = transferred;
  const Fn<fsIoCallback> callback = object->callback;
  const uint32_t offset = object->overlapped.offset;
  object->state = kObjectIdle;
  object->overlapped.offset = moved + offset;
  if (callback == nullptr) {
    return error;
  }
  callback(object, error, object->reference.get());
  if (object->state == kObjectPending) {
    return kErrorContinue;
  }
  return error;
}
DETIP_NATIVE(sub_822130B8, fsObjectTick);

}  // namespace detip::native::fs
