#pragma once

// asset, native: what the asset system's files share: the database slots, the Types table's entries and the patterns
// the compiler inlined (the 8 byte aid copy, the linked list unlink, the page list free).

#include <cstdint>
#include <cstring>

#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_linkedlist.h"
#include "game/ds/ds_types.h"

namespace detip::native::asset {

// The database slot at index.
inline assetDb_s* DbSlot(int32_t index) {
  return &assetDbGetSlots()[index];
}

// assetDbGetUserData(dbId), which returns the database itself: callers read its userData.
inline assetDb_s* GetDb(uint32_t dbId) {
  return assetDbGetUserData(dbId);
}

// The Types table's entry of a type index, null past the table (the guest read whatever followed it).
inline assetType_s* Type(uint32_t index) {
  return assetTypeGet(static_cast<int32_t>(index));
}

using ds::Unlink;

// dsPageListRemove, inlined: the block's in use word cleared and its queue node pushed on the free queue.
inline void FreePageListBlock(ds::dsPageList_s* list, void* block) {
  ++list->numFreeBlocks;
  const int32_t notInUse = 0;
  std::memcpy(block, &notInUse, sizeof(notInUse));
  ds::dsLinkedQueueNode_s* const node = ds::PageListFreeNode(block);
  ds::dsLinkedQueueNode_s* const first = list->freeListSentinel.first;
  if (list->freeListSentinel.last == nullptr) {
    list->freeListSentinel.last = node;
  }
  node->next = first;
  list->freeListSentinel.first = node;
}

// A page list made empty for blocks of blockSize, its container sized for initialBlocks (the construct the guest's
// workspaces got from their init, inlined as dsBinaryTree64Construct inlines it).
void ConstructPageList(ds::dsPageList_s* list, uint32_t blockSize, uint32_t initialBlocks);

// A 64 bit tree's node for key, or the last node the search reached; null for an empty tree.
ds::dsBinaryTree64Node_s* FindNode64(ds::dsBinaryTree64Node_s* root, uint64_t key);

// The 31 bit value a 64 bit tree holds for key, or -1 (the search assetIdArraySearchAidHash makes, inlined).
int32_t SearchTree64(const ds::dsBinaryTree64_s* tree, uint64_t key);

// The inlined strlen.
inline uint32_t StringLength(const char* string) {
  return static_cast<uint32_t>(std::strlen(string));
}

}  // namespace detip::native::asset
