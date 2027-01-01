// ds_handle, native: reference counted handles to objects, their units from a page list.

#include "game/ds/ds_handle.h"

#include "core/native.h"

namespace detip::native::ds {

namespace {

// The unit freed into the workspace's page list: one more free block, its queue node (over the object) at the front.
void FreeUnit(dsHandleWorkspace_s* workspace, dsHandleUnit_s* unit) {
  dsLinkedQueueSentinel_s& free = workspace->handleMemory.freeListSentinel;
  ++workspace->handleMemory.numFreeBlocks;
  unit->refCount = 0;
  dsLinkedQueueNode_s* const node = PageListFreeNode(unit);
  if (free.last == nullptr) {
    free.last = node;
  }
  node->next = free.first;
  free.first = node;
}

}  // namespace

// dsHandleDelete(workspace, handlePtr): the handle released and cleared. Its unit loses the object at once and goes
// back to the page list when its last reference is gone.
void dsHandleDelete(dsHandleWorkspace_s* workspace, dsHandleUnit_s** handlePtr) {
  dsHandleUnit_s* const unit = *handlePtr;
  if (unit == nullptr) {
    return;
  }
  const int32_t references = unit->refCount - 1;
  unit->object = nullptr;
  unit->refCount = references;
  if (references == 0) {
    FreeUnit(workspace, unit);
  }
  *handlePtr = nullptr;
}
DETIP_NATIVE(sub_8220ABC0, dsHandleDelete);

// dsHandleCompare(workspace, handlePtr): the handle released and cleared; its unit keeps the object until its last
// reference is gone, then goes back to the page list. The beta's name; the retail code is a release.
void dsHandleCompare(dsHandleWorkspace_s* workspace, dsHandleUnit_s** handlePtr) {
  dsHandleUnit_s* const unit = *handlePtr;
  if (unit == nullptr) {
    return;
  }
  const int32_t references = unit->refCount - 1;
  unit->refCount = references;
  if (references == 0) {
    unit->object = nullptr;
    FreeUnit(workspace, unit);
  }
  *handlePtr = nullptr;
}
DETIP_NATIVE(sub_8220AC20, dsHandleCompare);

}  // namespace detip::native::ds
