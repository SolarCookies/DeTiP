#pragma once

// ds, the data structure library, native (stage 2): the structures of stage 1 game/ds/ds_types.h on host data.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr (native_ptr.h):
// a block of a list or a page list is a Ptr<uint8_t> (the list does byte arithmetic on it), a link between nodes a Ptr
// to the node type. In 32 bit pointer mode a Ptr is 4 bytes, so every struct has the guest's size and offsets, checked
// below. serialiseStream_s stays with the serialise module, which owns it.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native_ptr.h"

namespace detip::native::ds {

// dsList_s: a growable array of fixed size blocks whose data follows the header in the same allocation, so growing it
// can move the list (callers hold a dsList_s**).
struct dsList_s {
  uint16_t blockSize;
  uint16_t allocSize;  // blocks to grow by
  Ptr<uint8_t> base;   // first block, just past the header
  uint32_t listSize;   // blocks in use
  Ptr<uint8_t> top;    // one past the last block
  Ptr<uint8_t> max;    // end of the allocation
};

// The bytes of a dsList_s header before its data.
inline constexpr size_t kListHeaderSize = sizeof(dsList_s);

// dsList2_s: a growable array of fixed size blocks with its data in a separate allocation.
struct dsList2_s {
  Ptr<uint8_t> base;   // first block
  Ptr<uint8_t> top;    // one past the last block
  Ptr<uint8_t> max;    // end of the allocation
  uint16_t blockSize;
  uint16_t allocSize;  // blocks to grow by
  uint16_t listSize;   // blocks in use
  uint8_t unknown_12[2];
};

// dsLinkedListNode_s: a node of a doubly linked list, embedded in its owner.
struct dsLinkedListNode_s {
  Ptr<dsLinkedListNode_s> prevPtr;
  Ptr<dsLinkedListNode_s> nextPtr;
};

// dsLinkedList2Sentinel_s: the ends of a doubly linked list.
struct dsLinkedList2Sentinel_s {
  Ptr<dsLinkedListNode_s> first;
  Ptr<dsLinkedListNode_s> last;
};

// dsLinkedQueueNode_s and dsLinkedQueueSentinel_s: a singly linked queue.
struct dsLinkedQueueNode_s {
  Ptr<dsLinkedQueueNode_s> next;
};

struct dsLinkedQueueSentinel_s {
  Ptr<dsLinkedQueueNode_s> first;
  Ptr<dsLinkedQueueNode_s> last;
};

// dsMemoryContainerUnit_s: one allocation memory is handed out from in order. Its data follows the header, except for
// the container's own first unit. The node links the units of a container.
struct dsMemoryContainerUnit_s {
  dsLinkedListNode_s node;
  uint32_t sizeAllocated;
  Ptr<uint8_t> base;
  Ptr<uint8_t> top;  // next free byte
};

// dsMemoryContainer_s: a chain of units, the first one inside the container.
struct dsMemoryContainer_s {
  dsMemoryContainerUnit_s firstUnit;
  Ptr<dsMemoryContainerUnit_s> lastUnit;
  uint32_t allocSize;    // bytes the first unit gets
  uint32_t alwaysClear;  // new units come cleared
};

// dsPageList_s: fixed size blocks from a memory container, with a queue of freed blocks. A block's first word is
// nonzero while it is in use; a freed block's queue node sits after it (kPageListFreeNodeOffset).
struct dsPageList_s {
  uint32_t blockSize;
  uint32_t numFreeBlocks;
  dsMemoryContainer_s memoryContainer;
  dsLinkedQueueSentinel_s freeListSentinel;
};

// dsPageListIter_s: where an iteration over a page list stands.
struct dsPageListIter_s {
  Ptr<dsMemoryContainerUnit_s> unit;
  Ptr<uint8_t> data;  // the current block
};

// dsBinaryTreeNode_s: a node of a red black tree keyed by 32 bits. The last word holds the data value above the colour
// bit (1 is black).
struct dsBinaryTreeNode_s {
  Ptr<dsBinaryTreeNode_s> lower;
  Ptr<dsBinaryTreeNode_s> higher;
  uint32_t comparisonValue;
  uint32_t colourAndData;
};

// dsBinaryTree_s: the 32 bit keyed tree, its nodes from a page list. The node stack holds node pointers.
struct dsBinaryTree_s {
  Ptr<dsBinaryTreeNode_s> rootNode;
  dsList2_s nodeStack;  // the path from the root while adding or deleting
  dsPageList_s nodeMemory;
};

// dsBinaryTree64Node_s: a node of the tree keyed by 64 bits the retail build adds.
struct dsBinaryTree64Node_s {
  Ptr<dsBinaryTree64Node_s> lower;
  Ptr<dsBinaryTree64Node_s> higher;
  uint64_t comparisonValue;
  uint32_t colourAndData;
  uint8_t unknown_14[4];
};

// dsBinaryTree64_s: the 64 bit keyed tree, counting its nodes.
struct dsBinaryTree64_s {
  Ptr<dsBinaryTree64Node_s> rootNode;
  dsList2_s nodeStack;
  dsPageList_s nodeMemory;
  uint32_t nodeCount;
};

// dsBitArray_s: a bit array whose bytes follow the header.
struct dsBitArray_s {
  uint32_t numberOfBits;
  uint32_t numberOfBytes;
  Ptr<uint8_t> base;  // just past the header
};

// dsDynamicList_s: a dsList_s of blocks and a dsList_s of the byte offsets of free ones.
struct dsDynamicList_s {
  Ptr<dsList_s> dataList;
  Ptr<dsList_s> freeList;  // uint32_t byte offsets into dataList
};

// dsHandleUnit_s: what a dsHandle points to, from a page list.
struct dsHandleUnit_s {
  int32_t refCount;
  Ptr<void> object;  // the free queue node while the unit is free
};

// dsHandleWorkspace_s: the page list handle units come from.
struct dsHandleWorkspace_s {
  dsPageList_s handleMemory;
};

// dsTreeNode_s: a node of a tree of siblings under a parent.
struct dsTreeNode_s {
  Ptr<dsTreeNode_s> parentPtr;
  Ptr<dsTreeNode_s> childPtr;  // first child
  Ptr<dsTreeNode_s> nextSiblingPtr;
  Ptr<dsTreeNode_s> prevSiblingPtr;
};

// dsStringArrayUnit_s: a shared string. The retail unit ends in an assetId_s.
struct dsStringArrayUnit_s {
  Ptr<char> string;
  uint16_t refCount;
  uint16_t size;
  uint8_t assetId[8];  // assetId_s
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/ds/ds_types.h).
static_assert(sizeof(dsList_s) == 0x14 && sizeof(dsList2_s) == 0x14 && sizeof(dsLinkedListNode_s) == 0x8);
static_assert(sizeof(dsLinkedList2Sentinel_s) == 0x8 && sizeof(dsLinkedQueueNode_s) == 0x4 && sizeof(dsLinkedQueueSentinel_s) == 0x8);
static_assert(sizeof(dsMemoryContainerUnit_s) == 0x14 && sizeof(dsMemoryContainer_s) == 0x20 && sizeof(dsPageList_s) == 0x30);
static_assert(sizeof(dsPageListIter_s) == 0x8 && sizeof(dsBinaryTreeNode_s) == 0x10 && sizeof(dsBinaryTree_s) == 0x48);
static_assert(sizeof(dsBinaryTree64Node_s) == 0x18 && sizeof(dsBinaryTree64_s) == 0x4C && sizeof(dsBitArray_s) == 0xC);
static_assert(sizeof(dsDynamicList_s) == 0x8 && sizeof(dsHandleUnit_s) == 0x8 && sizeof(dsHandleWorkspace_s) == 0x30);
static_assert(sizeof(dsTreeNode_s) == 0x10 && sizeof(dsStringArrayUnit_s) == 0x10);
#endif

// The callbacks the lists take: an iteration gets each block and the caller's data; a binary search answers 0 for a
// match, 1 to look lower and 2 to look higher.
using dsListIterateFunc = void (*)(void* block, void* data);
using dsListSearchFunc = int32_t (*)(void* block, void* data);

// Where a freed page list block keeps its queue node: just past the in use word (+4 in 32 bit pointer mode, as on the
// guest), over a handle unit's object.
inline constexpr size_t kPageListFreeNodeOffset = offsetof(dsHandleUnit_s, object);

// The queue node of a freed page list block.
inline dsLinkedQueueNode_s* PageListFreeNode(void* block) {
  return reinterpret_cast<dsLinkedQueueNode_s*>(static_cast<uint8_t*>(block) + kPageListFreeNodeOffset);
}

// The block a free queue node belongs to.
inline uint8_t* PageListBlockOfFreeNode(dsLinkedQueueNode_s* node) {
  return reinterpret_cast<uint8_t*>(node) - kPageListFreeNodeOffset;
}

// The in use word of a page list block: its first 32 bits, nonzero while the block is in use.
inline int32_t PageListInUseWord(const uint8_t* block) {
  int32_t word;
  std::memcpy(&word, block, sizeof(word));
  return word;
}

// The memory container unit a unit link points at (the node is the unit's first field).
inline dsMemoryContainerUnit_s* UnitOfNode(dsLinkedListNode_s* node) {
  return reinterpret_cast<dsMemoryContainerUnit_s*>(node);
}

}  // namespace detip::native::ds
