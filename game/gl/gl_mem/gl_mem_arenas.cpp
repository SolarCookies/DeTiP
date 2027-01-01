// gl_mem_arenas, native: the memory arenas' bookkeeping, which arena is active for each thread, and which arena owns an
// allocation.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/thread/thread.h"

namespace detip::native::gl {

namespace {

// The arena map meCreateArenas builds from (0x820EBEBC): arena 1 of 4 MB, arena 2 not made, arena 3 of 128 MB.
constexpr glMemArenasMap_s kArenasMap[] = {{1, 0x400000}, {2, 0}, {3, 0x8000000}, {0, 0}};
constexpr uint32_t kHomeUnknown = 3;  // glMemArenasGetHome when no arena owns the address
constexpr uint32_t kNoRegionId = 255;  // the region id read when the heap cannot size the block

}  // namespace

// glMemArenasActiveGetHeap(): the calling thread's active arena, or null when it has no heap.
glMemArena_s* glMemArenasActiveGetHeap() {
  const uint32_t slot = thread::threadCurrentId();
  glMemArena_s* const arena = &glMemGetWorkspace()->arenas[glMemArenasActiveGetWorkspace()[slot]];
  return arena->heap.handle != 0 ? arena : nullptr;
}
DETIP_NATIVE(sub_82222C78, glMemArenasActiveGetHeap);

// glMemArenasGetHome(address): the arena that allocated address, found by the region id each region allocation carries
// two bytes before the end of its block; 3 when none matches. (Every arena's heap is the native allocator, which sizes
// any block it handed out.)
uint32_t glMemArenasGetHome(const void* address) {
  for (uint32_t index = 0; index < glMemWorkspace_s::kArenas; ++index) {
    const RegionHeap_s& heap = glMemGetWorkspace()->arenas[index].heap;
    if (heap.handle == 0) {
      continue;
    }
    const size_t size = address != nullptr ? AllocationSize(address) : 0;
    const uint32_t id = size == 0 ? kNoRegionId : static_cast<const uint8_t*>(address)[size - 2];
    if (static_cast<int32_t>(id) == heap.id) {
      return index;
    }
  }
  return kHomeUnknown;
}
DETIP_NATIVE(sub_82222CD8, glMemArenasGetHome);

// meCreateArenas(idMap): makes the heap of every arena the arena map sizes. idMap is not read: retail has one map.
// Natively a heap is only its bookkeeping: its name cleared then set to "", its handle 1, its size, id, alignment 8
// (set to 4 first, as meCreateHeap inlined does) and its order in the map.
void meCreateArenas([[maybe_unused]] int32_t idMap) {
  int32_t order = 1;
  for (const glMemArenasMap_s* map = kArenasMap;; ++map, ++order) {
    const uint32_t bytes = map->bytesArena;
    if (bytes != 0) {
      const int32_t id = map->idArena;
      glMemArena_s& arena = glMemGetWorkspace()->arenas[id];
      glMemClear1(arena.heap.name, 0, 64);
      arena.heap.handle = 1;
      arena.heap.heapSize = bytes;
      arena.heap.name[0] = 0;
      arena.heap.id = id;
      arena.heap.alignment = 4;
      arena.heap.allocationTotal = 0;
      arena.heap.numAllocations = 0;
      arena.heap.peakAllocationTotal = 0;
      arena.heap.peakNumAllocations = 0;
      arena.heap.alignment = 8;
      arena.order = order;
    }
    if (map->idArena == 0) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82222D68, meCreateArenas);

}  // namespace detip::native::gl
