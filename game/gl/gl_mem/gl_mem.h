#pragma once

// gl_mem, native: the game's general allocator (glMemAlloc and its family) over the native allocation API
// (native_alloc.h), so in 32 bit pointer mode every block it hands out lives in the native arena and a Ptr can point at
// it.
//
// What callers see is kept: blocks aligned to 16 bytes, cleared ones zeroed, a resize keeping the contents and failing
// with null (the old block left as it was), the size of a block as it was asked for, freeing null doing nothing.
// glMemAlloc and its family do not go through the guest's arenas: there is one native arena, and it records each block
// itself. The arenas' bookkeeping (meCreateArenas, glMemArenasGetHome, mePokeRegionId, glMemRegionAlloc and the
// RegionHeap_s totals), the system allocations (XMemAlloc) and the physical memory free list are native as well, over
// the native allocator (gl_mem_types.h).

#include <cstdint>

#include "game/gl/gl_mem/gl_mem_types.h"

namespace detip::native::gl {

void glMemInit();
void* glMemAlloc(uint32_t size);
void* glMemAllocCleared(uint32_t size);
void glMemFree(void* p);
void* glMemRealloc(void* src, uint32_t newSize);
uint32_t glMemGetAllocSize(const void* ptr);
int glMemCompare8X(const void* dst, const void* src, uint32_t size);
void glMemClear1(void* dst, int32_t value, uint32_t size);

// The workspace (0x83E9C280 on the guest), the active arena of each thread slot (0x82C3BF40), the bytes of physical
// memory handed out (0x83D2F60C) and XMemAlloc's counters (0x83D2F610). Made cleared on first use.
glMemWorkspace_s* glMemGetWorkspace();
int32_t* glMemArenasActiveGetWorkspace();
uint32_t* glMemPhysicalGetBytes();
glMemSystemDebugWorkspace_s* glMemSystemDebugGetWorkspace();

// gl_mem.cpp
void glMemWorkspaceDynamicInitializer();
void glMemWorkspaceDynamicAtexitDestructor();

// gl_mem_arenas.cpp
glMemArena_s* glMemArenasActiveGetHeap();
uint32_t glMemArenasGetHome(const void* address);
void meCreateArenas(int32_t idMap);

// gl_mem_budget.cpp: what the garden budget reads of the guest's arenas and virtual allocations; 0 until the console's
// accounting is emulated (rule D5, docs/native_budget.md 4.6).
int32_t glMemArenaIsSetUp(uint32_t arena);
uint32_t glMemArenaGetBytesInUse(uint32_t arena);
uint32_t glMemDebugGetVirtualAllocationSize(uint32_t slot);

// gl_mem_physical.cpp
void* mePhysicalAlloc(uint32_t size);
void glMemPhysicalFree(void* p);
void* glMemPhysicalAllocNoWriteCombine(uint32_t size, uint32_t alignment);
void* FreeList_Alloc(FreeList_s* list, uint32_t sz);
bool FreeList_DeAlloc(FreeList_s* list, void* p);
void FreeList_Sort(FreeListNode_s* first, FreeListNode_s* last, int32_t ideal);
FreeListNodePair_s* FreeList_UnguardedPartition(FreeListNodePair_s* result, FreeListNode_s* first, FreeListNode_s* last);
void FreeList_Med3(FreeListNode_s* a, FreeListNode_s* b, FreeListNode_s* c);
void FreeList_AdjustHeap(FreeListNode_s* first, int32_t hole, int32_t bottom, FreeListNode_s value);

// gl_mem_support.cpp
void mePokeRegionId(RegionHeap_s* regHeap, void* address);
void* XMemAlloc(uint32_t size, uint32_t attributes);
void XMemFree(void* address, uint32_t attributes);
void* glMemRegionAlloc(RegionHeap_s* regHeap, uint32_t size, int32_t clear);

}  // namespace detip::native::gl
