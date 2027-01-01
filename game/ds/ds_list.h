#pragma once

// ds_list, native: growable arrays of fixed size blocks whose data follows the header. Growing can move a list, so the
// functions that grow take the field holding it (a Ptr<dsList_s>, as lists live in other structs) and update it.
// Its serialisers are in ds_serialise.h.

#include <cstdint>

#include "game/ds/ds_types.h"

namespace detip::native::ds {

// Whether a list's base is the all ones address the guest gives a list that owns no allocation.
inline bool IsUnownedBase(const Ptr<uint8_t>& base) {
#if DETIP_NATIVE_POINTER_BITS == 32
  return base.Offset() == UINT32_MAX;
#else
  return reinterpret_cast<uintptr_t>(base.get()) == UINTPTR_MAX;
#endif
}

dsList_s* dsListAllocX(int32_t blockSize, int32_t allocSize);
void dsListCopy(const dsList_s* input, Ptr<dsList_s>* outputPtr);
dsList_s* dsListCloneX(const dsList_s* list);
void* dsListInsertAndSetBlock(Ptr<dsList_s>* listPtr, const void* block);
dsList_s* meRealloc(dsList_s* list, uint32_t extraUnits);
void* dsListInsert(Ptr<dsList_s>* listPtr);
void* dsListInsertAndClear(Ptr<dsList_s>* listPtr);
void* dsListInsertAndClearBulk(Ptr<dsList_s>* listPtr, uint32_t blockCount);
void* dsListInsertAt(Ptr<dsList_s>* listPtr, uint32_t index);
void dsListRemoveBlock(dsList_s* list, void* block);
void dsListRemoveBlockQuick(dsList_s* list, void* block);
void dsListIterateAll(const dsList_s* list, dsListIterateFunc iterateFunc, void* data);
void* meBinarySearch(const dsList_s* list, void* low, void* high, dsListSearchFunc searchFunc, void* data);
int meListBinarySearchEquals(const uint32_t* block, const uint32_t* key);
int dsListQSort(const uint32_t* a, const uint32_t* b);

}  // namespace detip::native::ds
