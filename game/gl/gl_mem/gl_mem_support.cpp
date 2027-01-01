// gl_mem_support, native: the general allocator (glMemAlloc and its family) over the native allocation API.
//
// The guest allocates from the calling thread's active arena (an Rtl heap) under the workspace lock, tags each block
// with its arena two bytes before its end, and counts every arena's allocations and peaks. Natively glMemAlloc's arena
// and lock are the native allocator's (native_arena.cpp, thread safe), which also records each block's size. The
// region allocation (glMemRegionAlloc, mePokeRegionId) and XMemAlloc keep the guest's tags and counters over it.

#include "game/gl/gl_mem/gl_mem.h"

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::gl {

namespace {

// The alignment the guest heap gives every block (the vector unit's loads and stores need it).
constexpr size_t kBlockAlignment = 16;

}  // namespace

// glMemInit(): the memory system ready. The guest creates its arenas and makes arena 3 every thread's active one;
// natively there is one arena, reserved here (it would be at the first allocation anyway). Once, as on the guest: every
// thread's active arena 3, the workspace's two spin locks free (-1; the workspace's cleared memory would read as held
// by thread 0, and appMainTickPreDraw's arena walk would spin on it for ever) and the workspace marked initialised.
void glMemInit() {
  glMemWorkspace_s* const workspace = glMemGetWorkspace();
  if (workspace->isInitialised != 0) {
    return;
  }
  arena::Reserve();
  for (int32_t index = 0; index < 8; ++index) {
    glMemArenasActiveGetWorkspace()[index] = 3;
  }
  workspace->lock.lockedThread = -1;
  workspace->freeListLock.lockedThread = -1;
  workspace->isInitialised = 1;
}
DETIP_NATIVE(sub_82223C48, glMemInit);

// glMemAlloc(size): size bytes, or null when out of memory. Retail drops the beta's needsTrim.
void* glMemAlloc(uint32_t size) {
  return Allocate(size, kBlockAlignment);
}
DETIP_NATIVE(sub_82223CC0, glMemAlloc);

// glMemAllocCleared(size): as glMemAlloc, the block cleared to zero.
void* glMemAllocCleared(uint32_t size) {
  return AllocateCleared(size, kBlockAlignment);
}
DETIP_NATIVE(sub_82223D40, glMemAllocCleared);

// glMemFree(p): a glMemAlloc block given back; null does nothing. The guest returns what its last call left in r3 (the
// calling thread's arena slot), which no caller reads.
void glMemFree(void* p) {
  Free(p);
}
DETIP_NATIVE(sub_82223DC0, glMemFree);

// glMemRealloc(src, newSize): a glMemAlloc block resized, its contents kept up to the smaller size. Returns the block,
// which may have moved, or null with src left as it was. A null src is no block of any arena, so the guest's heap
// refuses it: null.
void* glMemRealloc(void* src, uint32_t newSize) {
  if (src == nullptr) {
    return nullptr;
  }
  return Reallocate(src, newSize, kBlockAlignment);
}
DETIP_NATIVE(sub_82223E98, glMemRealloc);

// glMemGetAllocSize(ptr): the bytes ptr was allocated (or last reallocated) with.
uint32_t glMemGetAllocSize(const void* ptr) {
  return static_cast<uint32_t>(AllocationSize(ptr));
}
DETIP_NATIVE(sub_82223FB8, glMemGetAllocSize);

// glMemCompare8X(dst, src, size): 0 when the size bytes at dst and src are the same, else 1. The guest compares eight
// bytes at a time, then the rest byte by byte, which comes to the same answer.
// Stage 1 not verified yet.
int glMemCompare8X(const void* dst, const void* src, uint32_t size) {
  return std::memcmp(dst, src, size) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82223A38, glMemCompare8X);

// glMemClear1(dst, value, size): size bytes at dst set to value's low byte (the guest's memset at 0x82B0A290, which
// stage 1 calls but has not decompiled).
// Stage 1 not verified yet.
void glMemClear1(void* dst, int32_t value, uint32_t size) {
  std::memset(dst, value & 0xFF, size);
}
DETIP_NATIVE(sub_82B0A290, glMemClear1);

namespace {

constexpr uint16_t kRegionMagic = 0x1234;  // glMemMagicNumber_e: marks the region id behind an allocation
constexpr uint32_t kRegionTagBytes = 4;    // the magic and the id, after every block

// XMemAlloc's allocator id: bits 16 to 23 of the attributes.
uint32_t AllocatorId(uint32_t attributes) {
  return (attributes >> 16) & 0xFF;
}

// XALLOC_ATTRIBUTES' memory type: physical when its top bit is set. Bit 30 under it is the zero initialise flag.
bool IsPhysical(uint32_t attributes) {
  return (attributes >> 31) != 0;
}

}  // namespace

glMemWorkspace_s* glMemGetWorkspace() {
  static glMemWorkspace_s* const workspace = static_cast<glMemWorkspace_s*>(AllocateCleared(sizeof(glMemWorkspace_s)));
  return workspace;
}

int32_t* glMemArenasActiveGetWorkspace() {
  static int32_t active[8] = {};
  return active;
}

uint32_t* glMemPhysicalGetBytes() {
  static uint32_t bytes = 0;
  return &bytes;
}

glMemSystemDebugWorkspace_s* glMemSystemDebugGetWorkspace() {
  static glMemSystemDebugWorkspace_s workspace{};
  return &workspace;
}

// mePokeRegionId(regHeap, address): tags an allocation with its region, the magic number and the region id in the
// last four bytes of its block. Nothing happens for a null address.
void mePokeRegionId(RegionHeap_s* regHeap, void* address) {
  if (address == nullptr) {
    return;
  }
  uint8_t* const tag = static_cast<uint8_t*>(address) + AllocationSize(address) - kRegionTagBytes;
  std::memcpy(tag, &kRegionMagic, sizeof(kRegionMagic));
  tag[2] = static_cast<uint8_t>(regHeap->id);
}
DETIP_NATIVE(sub_822239D0, mePokeRegionId);

// XMemAlloc(size, attributes): the system allocation, counted by allocator id and by kind (virtual or physical). The
// guest's XMemAllocDefault is the native allocator, its zero initialise flag kept.
void* XMemAlloc(uint32_t size, uint32_t attributes) {
  constexpr uint32_t kZeroInitialise = 0x40000000u;
  void* const address = (attributes & kZeroInitialise) != 0 ? AllocateCleared(size, kBlockAlignment) : Allocate(size, kBlockAlignment);
  if (address == nullptr) {
    return nullptr;
  }
  const uint32_t bytes = static_cast<uint32_t>(AllocationSize(address));
  const uint32_t byId = AllocatorId(attributes);
  glMemSystemDebugWorkspace_s* debug = glMemSystemDebugGetWorkspace();
  if (!IsPhysical(attributes)) {
    debug->virtualAllocationSizeById[byId] += bytes;
    debug->totalVirtualAllocationSize += bytes;
  } else {
    debug->physicalAllocationSizeById[byId] += bytes;
    debug->totalPhysicalAllocationSize += bytes;
  }
  return address;
}
DETIP_NATIVE(sub_82223AB0, XMemAlloc);

// XMemFree(address, attributes): frees a system allocation, taking it off the counters first.
void XMemFree(void* address, uint32_t attributes) {
  if (address == nullptr) {
    return;
  }
  const uint32_t byId = AllocatorId(attributes);
  glMemSystemDebugWorkspace_s* debug = glMemSystemDebugGetWorkspace();
  uint32_t* const byIdTable = IsPhysical(attributes) ? debug->physicalAllocationSizeById : debug->virtualAllocationSizeById;
  uint32_t& total = IsPhysical(attributes) ? debug->totalPhysicalAllocationSize : debug->totalVirtualAllocationSize;
  const uint32_t idBytes = static_cast<uint32_t>(AllocationSize(address));
  byIdTable[byId] -= idBytes;
  const uint32_t totalBytes = static_cast<uint32_t>(AllocationSize(address));
  total -= totalBytes;
  Free(address);
}
DETIP_NATIVE(sub_82223B70, XMemFree);

// glMemRegionAlloc(regHeap, size, clear): size bytes from a region heap, cleared when clear is set, tagged with the
// region and counted (total, count and both peaks). Null when out of memory.
void* glMemRegionAlloc(RegionHeap_s* regHeap, uint32_t size, int32_t clear) {
  void* const address = clear != 0 ? AllocateCleared(size + kRegionTagBytes, kBlockAlignment) : Allocate(size + kRegionTagBytes, kBlockAlignment);
  mePokeRegionId(regHeap, address);
  if (address == nullptr) {
    return nullptr;
  }
  const uint32_t total = regHeap->allocationTotal + size;
  const int32_t count = regHeap->numAllocations + 1;
  regHeap->allocationTotal = total;
  regHeap->numAllocations = count;
  regHeap->peakAllocationTotal = std::max(regHeap->peakAllocationTotal, total);
  regHeap->peakNumAllocations = std::max(regHeap->peakNumAllocations, count);
  return address;
}
DETIP_NATIVE(sub_82224020, glMemRegionAlloc);

}  // namespace detip::native::gl
