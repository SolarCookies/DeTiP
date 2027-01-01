// skeleton_manager, native: the skeleton instances, one per skeleton asset, shared and reference counted.

#include <cstring>

#include "game/asset/asset.h"
#include "game/ds/ds_pagelist.h"
#include "game/skeleton/skeleton.h"
#include "game/skeleton/skeleton_pending.h"
#include "core/native.h"

namespace detip::native::skeleton {

// skeletonManagerOpenSkeleton(list, aid): the skeleton instance of the asset, its reference count raised, or a new one
// built in a block of the page list (a freed block first) when the asset exists. Returns null otherwise. The original
// inlines dsPageListInsert.
skeletonInst_s* skeletonManagerOpenSkeleton(ds::dsPageList_s* list, const uint8_t* aid) {
  ds::dsMemoryContainerUnit_s* firstUnit = &list->memoryContainer.firstUnit;
  uint8_t* first = firstUnit->base;
  if (first != nullptr && first < firstUnit->top) {
    ds::dsPageListIter_s iter;
    iter.unit = firstUnit;
    iter.data = first - list->blockSize;
    for (uint8_t* block = ds::dsPageListGetFirst(list, &iter); block != nullptr; block = ds::dsPageListGetFirst(list, &iter)) {
      skeletonInst_s* inst = reinterpret_cast<skeletonInst_s*>(block);
      if (std::memcmp(inst->skeletonAssetId, aid, sizeof(inst->skeletonAssetId)) == 0) {
        ++inst->refCount;
        return inst;
      }
    }
  }
  if (asset::assetDbExists(aid) == 0) {
    return nullptr;
  }
  skeletonInst_s* inst = static_cast<skeletonInst_s*>(ds::dsPageListInsert(list));
  skeletonInstConstruct(inst, aid);
  return inst;
}
DETIP_NATIVE(sub_82285998, skeletonManagerOpenSkeleton);

}  // namespace detip::native::skeleton
