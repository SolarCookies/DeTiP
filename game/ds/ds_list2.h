#pragma once

// ds_list2, native: growable arrays of fixed size blocks with the data in its own allocation, and the cache of spare
// small allocations that lists of 2 and 4 byte blocks reuse. Its serialisers are in ds_serialise.h.

#include <cstdint>
#include <mutex>

#include "game/ds/ds_types.h"

namespace detip::native::ds {

// One spare allocation: its size in bytes and where it is (null for a free slot).
struct dsList2SpareList_s {
  int32_t size;
  Ptr<uint8_t> base;
};

// The spare allocations kept for lists of 4 byte and of 2 byte blocks (the guest's at 0x83D28DE0, which the scene
// counts its users in and empties when it goes). The guest's spin lock is a mutex here, so the struct is a module
// global rather than a guest layout.
struct dsList2SpareLists_s {
  int32_t enabled;  // nonzero while lists may keep and reuse spares
  std::mutex lock;
  dsList2SpareList_s fourByte[16];
  dsList2SpareList_s twoByte[16];
};

// The spare allocations, shared by every list.
dsList2SpareLists_s& dsList2SpareLists();

void dsList2ConstructX(dsList2_s* list, int32_t blockSize, int32_t allocSize, int32_t insertAndClear);
void dsList2Destruct(dsList2_s* list);
void dsList2Clone(const dsList2_s* input, dsList2_s* output, int32_t copyData);
dsList2_s* dsList2Dupe(const dsList2_s* input, int32_t copyData);
void dsList2Copy(const dsList2_s* input, dsList2_s* output, int32_t copyData);
void* dsList2GetLastBlockSafe(const dsList2_s* list);
void* dsList2InsertAndSetBlock(dsList2_s* list, const void* block);
void meRealloc(dsList2_s* list, uint32_t extraSize);
void* dsList2Insert(dsList2_s* list);
void* dsList2InsertAndClear(dsList2_s* list);
void* dsList2InsertAt(dsList2_s* list, uint32_t index);
void dsList2RemoveBlock(dsList2_s* list, void* block);
void dsList2RemoveBlockQuick(dsList2_s* list, void* block);
void* dsList2BinarySearch(const dsList2_s* list, void* low, void* high, dsListSearchFunc searchFunc, void* data);
int32_t meKeepSpareList(const dsList2_s* list);

}  // namespace detip::native::ds
