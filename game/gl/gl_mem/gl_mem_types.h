#pragma once

// gl_mem, native: the structures of the memory system (stage 1 game/gl/gl_types.h): the arenas' bookkeeping, the
// physical memory free list and the system allocation counters.
//
// Natively every block comes from the native allocator (native_alloc.h); an arena's heap is only its bookkeeping (the
// handle is 1 once meCreateArenas made it), and the region tags glMemRegionAlloc writes behind its blocks are kept.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/thread/thread_types.h"

namespace detip::native::gl {

// RegionHeap_s: a named heap and its accounting.
struct RegionHeap_s {
  char name[32];                 // +0x00
  int32_t id;                    // +0x20 the arena id, also poked behind every allocation
  uint32_t handle;               // +0x24 nonzero once the heap is made
  uint32_t alignment;            // +0x28
  uint32_t heapSize;             // +0x2C bytes the heap was created with
  uint32_t allocationTotal;      // +0x30
  int32_t numAllocations;        // +0x34
  uint32_t peakAllocationTotal;  // +0x38
  int32_t peakNumAllocations;    // +0x3C
};

// glMemArena_s: one arena, its heap and its order in the arena map.
struct glMemArena_s {
  RegionHeap_s heap;  // +0x00
  int32_t order;      // +0x40 1 based position in the arena map
};

// FreeList<20,3>::Node: one cached physical block.
struct FreeListNode_s {
  uint32_t size;      // +0x00 m_size
  Ptr<void> address;  // +0x04 m_address
};

// FreeList<20,3>: up to 20 freed physical blocks in each of three size classes (below 32 KB, 96 KB, 512 KB), each
// class sorted by size.
struct FreeList_s {
  static constexpr int kClasses = 3;
  static constexpr int kNodesPerClass = 20;

  uint8_t stats;                                   // +0x00 FreeList<20,3>::Statistics (empty)
  uint8_t count[kClasses];                         // +0x01 m_hdr: nodes in use per class
  FreeListNode_s node[kClasses * kNodesPerClass];  // +0x04 m_vec
};

// std::pair<Node*, Node*>, as std::_Unguarded_partition returns it through a hidden pointer.
struct FreeListNodePair_s {
  Ptr<FreeListNode_s> first;
  Ptr<FreeListNode_s> second;
};

// glMemWorkspace_s: the memory system's state. Retail has four arenas.
struct glMemWorkspace_s {
  static constexpr int kArenas = 4;

  thread::threadSpinLock_s lock;          // +0x00 for the arenas
  thread::threadSpinLock_s freeListLock;  // +0x04 for the physical free list
  int32_t checking;                       // +0x08
  int32_t isInitialised;                  // +0x0C
  glMemArena_s arenas[kArenas];           // +0x10
  FreeList_s physicalFreeList;            // +0x120 m_PhysicalFreeList
};

// glMemArenasMap_s: one entry of an arena map; the map ends at the entry with id 0.
struct glMemArenasMap_s {
  int32_t idArena;      // +0x00
  uint32_t bytesArena;  // +0x04 0 for an arena the map does not create
};

// glMemSystemDebugWorkspace_s: XMemAlloc's accounting, by allocator id and by kind.
struct glMemSystemDebugWorkspace_s {
  uint8_t unknown_00[16];                    // +0x000
  uint32_t totalVirtualAllocationSize;       // +0x010
  uint32_t totalPhysicalAllocationSize;      // +0x014
  uint32_t virtualAllocationSizeById[256];   // +0x018
  uint32_t physicalAllocationSizeById[256];  // +0x418
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/gl/gl_types.h).
static_assert(sizeof(RegionHeap_s) == 0x40 && sizeof(glMemArena_s) == 0x44 && sizeof(FreeListNode_s) == 8);
static_assert(sizeof(FreeList_s) == 0x1E4 && sizeof(glMemWorkspace_s) == 0x304 && sizeof(glMemArenasMap_s) == 8);
#endif

}  // namespace detip::native::gl
