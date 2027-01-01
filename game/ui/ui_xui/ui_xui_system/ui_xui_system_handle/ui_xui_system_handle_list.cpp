// ui_xui_system_handle_list, native: a list of xui handles and the elements they stand for, kept sorted by handle for a
// binary search, with the adds and removals made while it is being walked held back until the walk ends.

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kIdLimit = 65535;   // the low half of a handle stays below it
constexpr uint32_t kIdMask = 0xFFFFu;

// The node list's binary search on the handle (meListBinarySearchEquals, as meBinarySearch calls it).
int32_t SearchEquals(void* block, void* key) {
  return ds::meListBinarySearchEquals(static_cast<const uint32_t*>(block), static_cast<const uint32_t*>(key));
}

// The node list's qsort order by handle (dsListQSort).
int32_t CompareHandles(const void* a, const void* b) {
  return ds::dsListQSort(static_cast<const uint32_t*>(a), static_cast<const uint32_t*>(b));
}

// The node list sorted by handle again when it is kept sorted and holds anything.
void SortIfWanted(const uiXuiHandleList_s* self, ds::dsList_s* list) {
  if (self->binarySearch == 0) {
    return;
  }
  if (!(list->top > list->base)) {
    return;
  }
  crt::qsort(list->base, list->listSize, list->blockSize, CompareHandles);
}

// The first node of a list from the block given on whose handle is handle; null when none is.
uiXuiHandleNode_s* FindFrom(const ds::dsList_s* list, uint8_t* block, uint8_t* top, uint32_t handle) {
  for (; block < top; block += list->blockSize) {
    auto* node = reinterpret_cast<uiXuiHandleNode_s*>(block);
    if (handle == node->handle) {
      return node;
    }
  }
  return nullptr;
}

}  // namespace

// uiXuiSystemHandleList_c::meGetNode(this, handle): the node of a handle: a binary search of the sorted node list or a
// walk of it, then a walk of the nodes added during a walk. Null when the handle has none.
uiXuiHandleNode_s* uiXuiSystemHandleList_c__meGetNode(uiXuiHandleList_s* self, uint32_t handle) {
  uint32_t key = handle;
  const ds::dsList_s* list = self->list;
  if (list == nullptr) {
    return nullptr;
  }
  if (self->binarySearch != 0) {
    uint8_t* top = list->top;
    uint8_t* first = list->base;
    if (top > first) {
      auto* node = static_cast<uiXuiHandleNode_s*>(ds::meBinarySearch(list, first, top - list->blockSize, SearchEquals, &key));
      handle = key;
      if (node != nullptr) {
        return node;
      }
    }
  } else {
    uiXuiHandleNode_s* node = FindFrom(list, list->base, list->top, handle);
    if (node != nullptr) {
      return node;
    }
  }
  const ds::dsList_s* pending = self->safeInsertList;
  return FindFrom(pending, pending->base, pending->top, handle);
}
DETIP_NATIVE(sub_82297810, uiXuiSystemHandleList_c__meGetNode);

// uiXuiSystemHandleList_c::AddItem(this, object, handle): the lists made on the first add; a new handle for the object
// (the low half of *handle the next id, skipping ids still in use) and its node added, to the held back adds during a
// walk, then that list sorted again. Returns 1.
uint32_t uiXuiSystemHandleList_c__AddItem(uiXuiHandleList_s* self, uiXuiHandle object, uint32_t* handle) {
  if (self->list == nullptr) {
    const int32_t allocSize = static_cast<int32_t>(self->allocSize);
    ds::dsList_s* list = ds::dsListAllocX(static_cast<int32_t>(sizeof(uiXuiHandleNode_s)), allocSize);
    const uint32_t growSize = self->growSize;
    self->list = list;
    list->allocSize = static_cast<uint16_t>(growSize);
    self->safeDeleteList = ds::dsListAllocX(static_cast<int32_t>(sizeof(Ptr<uiXuiHandleNode_s>)), static_cast<int32_t>(self->allocSize));
    self->safeInsertList = ds::dsListAllocX(static_cast<int32_t>(sizeof(uiXuiHandleNode_s)), static_cast<int32_t>(self->allocSize));
  }
  for (;;) {
    const uint32_t id = self->nextId;
    *handle &= ~kIdMask;
    const uint32_t value = (id & kIdMask) | *handle;
    *handle = value;
    self->nextId = (id + 1u) % kIdLimit;
    const uiXuiHandleNode_s* node = uiXuiSystemHandleList_c__meGetNode(self, value);
    if (node == nullptr || node->object == 0) {
      break;
    }
  }
  uiXuiHandleNode_s entry;
  entry.object = object;
  entry.removed = 0;
  entry.handle = *handle;
  Ptr<ds::dsList_s>* listPtr = static_cast<int32_t>(self->iterating) > 0 ? &self->safeInsertList : &self->list;
  ds::dsListInsertAndSetBlock(listPtr, &entry);
  SortIfWanted(self, *listPtr);
  return 1;
}
DETIP_NATIVE(sub_82297910, uiXuiSystemHandleList_c__AddItem);

// uiXuiSystemHandleList_c::RemoveItem(this, handle): the handle's node removed (its pointer held back and the node
// flagged during a walk), the list sorted again, *handle set to -1. Returns 1, 0 when the handle has no node.
uint32_t uiXuiSystemHandleList_c__RemoveItem(uiXuiHandleList_s* self, uint32_t* handle) {
  uiXuiHandleNode_s* node = uiXuiSystemHandleList_c__meGetNode(self, *handle);
  if (node == nullptr) {
    *handle = kNoHandle;
    return 0;
  }
  if (static_cast<int32_t>(self->iterating) > 0) {
    auto* slot = static_cast<Ptr<uiXuiHandleNode_s>*>(ds::dsListInsert(&self->safeDeleteList));
    *slot = node;
    *handle = kNoHandle;
    node->removed = 1;
    return 1;
  }
  *handle = kNoHandle;
  node->object = 0;
  ds::dsListRemoveBlock(self->list, node);
  SortIfWanted(self, self->list);
  return 1;
}
DETIP_NATIVE(sub_82297A58, uiXuiSystemHandleList_c__RemoveItem);

// uiXuiSystemHandleList_c::_meIterateEnd(this): the end of a walk; after the last one, the held back removals made
// (each node cleared and removed, the later held back nodes above it moved down one node) and the held back adds
// added, both lists emptied, and the node list sorted again when anything changed.
void uiXuiSystemHandleList_c___meIterateEnd(uiXuiHandleList_s* self) {
  --self->iterating;
  if (self->iterating != 0) {
    return;
  }
  bool changed = false;
  ds::dsList_s* removals = self->safeDeleteList;
  if (removals->listSize != 0) {
    auto* slot = reinterpret_cast<Ptr<uiXuiHandleNode_s>*>(static_cast<uint8_t*>(removals->base));
    auto* const end = reinterpret_cast<Ptr<uiXuiHandleNode_s>*>(static_cast<uint8_t*>(removals->top));
    while (slot < end) {
      uiXuiHandleNode_s* node = *slot;
      node->object = 0;
      ds::dsListRemoveBlock(self->list, node);
      Ptr<uiXuiHandleNode_s>* const next = slot + 1;
      for (Ptr<uiXuiHandleNode_s>* later = next; later < end; ++later) {
        uiXuiHandleNode_s* laterNode = *later;
        if (!(static_cast<uiXuiHandleNode_s*>(*slot) >= laterNode)) {
          *later = laterNode - 1;
        }
      }
      slot = next;
    }
    removals = self->safeDeleteList;
    removals->listSize = 0;
    removals->top = removals->base;
    changed = true;
  }
  ds::dsList_s* adds = self->safeInsertList;
  uint8_t* top = adds->top;
  uint8_t* first = adds->base;
  if (top != first) {
    for (uint8_t* block = first; block < top; block += sizeof(uiXuiHandleNode_s)) {
      ds::dsListInsertAndSetBlock(&self->list, block);
    }
    ds::dsList_s* addsAgain = self->safeInsertList;
    addsAgain->listSize = 0;
    addsAgain->top = addsAgain->base;
  } else if (!changed) {
    return;
  }
  SortIfWanted(self, self->list);
}
DETIP_NATIVE(sub_82297B28, uiXuiSystemHandleList_c___meIterateEnd);

// uiXuiSystemHandleList_c::Destroy(this) (name proposed, the beta's destructor): the node list cleared inside a walk
// (the inlined memset; its held back changes made at the walk's end), then the node list and the two held back lists
// freed.
void uiXuiSystemHandleList_c__Destroy(uiXuiHandleList_s* self) {
  ds::dsList_s* list = self->list;
  if (list != nullptr) {
    ++self->iterating;
    std::memset(list->base, 0, static_cast<size_t>(list->top - list->base));
    uiXuiSystemHandleList_c___meIterateEnd(self);
  }
  if (self->list == nullptr) {
    return;
  }
  gl::glMemFree(self->list);
  self->list = nullptr;
  gl::glMemFree(self->safeDeleteList);
  self->safeDeleteList = nullptr;
  gl::glMemFree(self->safeInsertList);
  self->safeInsertList = nullptr;
}
DETIP_NATIVE(sub_82297740, uiXuiSystemHandleList_c__Destroy);

}  // namespace detip::native::ui
