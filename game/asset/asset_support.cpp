// asset_support, native: the helpers the asset system's files share (asset_support.h), and the aid as a number.

#include "game/asset/asset_support.h"

#include "game/ds/ds_memorycontainer.h"

namespace detip::native::asset {

// LoadAid(aid): an assetId_s as its 64 bit number; its first byte holds the top bits.
uint64_t LoadAid(const uint8_t* aid) {
  uint64_t value = 0;
  for (uint32_t i = 0; i < kAidSize; ++i) {
    value = (value << 8) | aid[i];
  }
  return value;
}

// StoreAid(aid, value): a 64 bit number as an assetId_s.
void StoreAid(uint8_t* aid, uint64_t value) {
  for (uint32_t i = 0; i < kAidSize; ++i) {
    aid[kAidSize - 1 - i] = static_cast<uint8_t>(value >> (i * 8));
  }
}

void ConstructPageList(ds::dsPageList_s* list, uint32_t blockSize, uint32_t initialBlocks) {
  std::memset(list, 0, sizeof(ds::dsPageList_s));
  ds::dsMemoryContainerConstruct(&list->memoryContainer, initialBlocks * blockSize);
  list->freeListSentinel.first = nullptr;
  list->freeListSentinel.last = nullptr;
  list->blockSize = blockSize;
  list->numFreeBlocks = 0;
}

ds::dsBinaryTree64Node_s* FindNode64(ds::dsBinaryTree64Node_s* root, uint64_t key) {
  ds::dsBinaryTree64Node_s* node = root;
  ds::dsBinaryTree64Node_s* last = nullptr;
  while (node != nullptr) {
    last = node;
    const uint64_t value = node->comparisonValue;
    if (key < value) {
      node = node->lower;
    } else if (key == value) {
      break;
    } else {
      node = node->higher;
    }
  }
  return last;
}

int32_t SearchTree64(const ds::dsBinaryTree64_s* tree, uint64_t key) {
  const ds::dsBinaryTree64Node_s* found = FindNode64(tree->rootNode, key);
  if (found == nullptr || found->comparisonValue != key) {
    return -1;
  }
  return static_cast<int32_t>(found->colourAndData >> 1);
}

}  // namespace detip::native::asset
