// ds_memorycontainer, native: memory handed out in order from a chain of allocations, freed all at once.

#include "game/ds/ds_memorycontainer.h"

#include <algorithm>
#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::ds {

namespace {

// top rounded up to a multiple of alignment (a power of two), when alignment is over 1. The guest rounds the guest
// address; the native arena and the host heap place blocks at least as aligned, so rounding the host address agrees.
uint8_t* Align(uint8_t* top, int32_t alignment) {
  if (alignment <= 1) {
    return top;
  }
  const uintptr_t mask = static_cast<uintptr_t>(static_cast<uint32_t>(alignment)) - 1;
  return top + (mask - ((mask + reinterpret_cast<uintptr_t>(top)) & mask));
}

}  // namespace

// dsMemoryContainerConstruct(container, initialSize): an empty container whose first unit gets initialSize bytes (none
// for 0, and then later units at least 1 byte).
void dsMemoryContainerConstruct(dsMemoryContainer_s* container, uint32_t initialSize) {
  std::memset(container, 0, sizeof(dsMemoryContainer_s));
  container->firstUnit.sizeAllocated = initialSize;
  container->firstUnit.node.prevPtr = nullptr;
  container->firstUnit.node.nextPtr = nullptr;
  if (initialSize != 0) {
    uint8_t* const base = static_cast<uint8_t*>(gl::glMemAlloc(initialSize));
    container->allocSize = initialSize;
    container->firstUnit.base = base;
    container->firstUnit.top = base;
  } else {
    container->firstUnit.base = nullptr;
    container->firstUnit.top = nullptr;
    container->allocSize = 1;
  }
  container->lastUnit = &container->firstUnit;
  container->alwaysClear = 0;
}
DETIP_NATIVE(sub_8220CA68, dsMemoryContainerConstruct);

// dsMemoryContainerConstructCustomMemoryX(container, initialSize, memory, memorySize, alwaysClear): a container that
// always clears, its first unit the caller's memory (cleared, up to initialSize bytes of it) and a unit allocated for
// the rest of initialSize. Returns the bytes of memory used. The retail code ignores alwaysClear. (The guest clears 1,
// 2 and 4 bytes with one store and anything else with its memset; both are a memset here.)
// Stage 1 not verified yet.
uint32_t dsMemoryContainerConstructCustomMemoryX(dsMemoryContainer_s* container, uint32_t initialSize, void* memory, int32_t memorySize, int32_t alwaysClear) {
  std::memset(container, 0, sizeof(dsMemoryContainer_s));
  container->lastUnit = &container->firstUnit;
  container->firstUnit.node.prevPtr = nullptr;
  container->firstUnit.node.nextPtr = nullptr;
  container->firstUnit.sizeAllocated = 0;
  container->firstUnit.base = nullptr;
  container->firstUnit.top = nullptr;
  container->allocSize = 1;
  container->alwaysClear = 1;
  uint32_t used = 0;
  const uint32_t size = static_cast<uint32_t>(memorySize);
  std::memset(memory, 0, size);
  if (memorySize <= 0) {
    if (initialSize != 0) {
      meAllocNewUnit(container, initialSize);
    }
    return used;
  }
  if (initialSize == 0) {
    return used;
  }
  used = memorySize < static_cast<int32_t>(initialSize) ? size : initialSize;
  container->firstUnit.base = static_cast<uint8_t*>(memory);
  initialSize -= used;
  container->firstUnit.top = static_cast<uint8_t*>(memory);
  container->firstUnit.sizeAllocated = used;
  if (initialSize != 0) {
    meAllocNewUnit(container, initialSize);
  }
  return used;
}
DETIP_NATIVE(sub_8220CAE8, dsMemoryContainerConstructCustomMemoryX);

// dsMemoryContainerDestruct(container): everything freed, the first unit's allocation too. IDA names it
// dsBinaryTreeDestruct (from the beta PDB, probably an identical function folded into it), but it takes the container.
void dsMemoryContainerDestruct(dsMemoryContainer_s* container) {
  dsMemoryContainerFreeAll(container, 1);
  uint8_t* const base = container->firstUnit.base;
  container->lastUnit = &container->firstUnit;
  if (base != nullptr) {
    gl::glMemFree(base);
  }
  container->firstUnit.base = nullptr;
  container->firstUnit.top = nullptr;
  container->firstUnit.sizeAllocated = 0;
}
DETIP_NATIVE(sub_8220CBC8, dsMemoryContainerDestruct);

// dsMemoryContainerFreeAll(container, releaseExtraContainerUnits): the first unit emptied and every later unit freed.
// The retail code always frees them, whatever the flag says.
void dsMemoryContainerFreeAll(dsMemoryContainer_s* container, int32_t releaseExtraContainerUnits) {
  container->firstUnit.top = container->firstUnit.base;
  dsLinkedListNode_s* unit = container->firstUnit.node.nextPtr;
  while (unit != nullptr) {
    dsLinkedListNode_s* const next = unit->nextPtr;
    if (dsLinkedListNode_s* const prev = unit->prevPtr) {
      prev->nextPtr = next;
    }
    if (dsLinkedListNode_s* const following = unit->nextPtr) {
      following->prevPtr = unit->prevPtr;
    }
    unit->prevPtr = nullptr;
    unit->nextPtr = nullptr;
    gl::glMemFree(UnitOfNode(unit));
    unit = next;
  }
  container->lastUnit = &container->firstUnit;
}
DETIP_NATIVE(sub_8220CC20, dsMemoryContainerFreeAll);

// serialiseTreeNodeWriteString(container, size, alignment, source): size bytes from the container (not cleared), a copy
// of source. Returns them.
void* serialiseTreeNodeWriteString(dsMemoryContainer_s* container, uint32_t size, int32_t alignment, const void* source) {
  void* const copy = dsMemoryContainerAlloc(container, size, 0, alignment);
  if (size != 0 && copy != source) {
    std::memcpy(copy, source, size);
  }
  return copy;
}
DETIP_NATIVE(sub_8220CCA0, serialiseTreeNodeWriteString);

// dsMemoryContainerAlloc(container, size, clear, alignment): size bytes, aligned when alignment is over 1, from the
// newest unit with room (searching back from the last), else from a new unit of at least the container's allocSize.
// The first unit is allocated on first use. Cleared when asked, unless the container clears anyway.
void* dsMemoryContainerAlloc(dsMemoryContainer_s* container, uint32_t size, int32_t clear, int32_t alignment) {
  if (container->firstUnit.base == nullptr) {
    uint8_t* const base = static_cast<uint8_t*>(gl::glMemAlloc(container->allocSize));
    container->firstUnit.base = base;
    container->firstUnit.top = base;
    container->firstUnit.sizeAllocated = container->allocSize;
  }
  uint8_t* block = nullptr;
  Ptr<uint8_t>* topField = nullptr;
  for (dsMemoryContainerUnit_s* unit = container->lastUnit; unit != nullptr; unit = UnitOfNode(unit->node.prevPtr)) {
    block = Align(unit->top, alignment);
    const uint32_t used = static_cast<uint32_t>(block - unit->base);
    if (static_cast<int32_t>(unit->sizeAllocated - used) >= static_cast<int32_t>(size)) {
      unit->top = block + size;
      topField = &unit->top;
      break;
    }
  }
  if (topField == nullptr) {
    const int32_t needed = static_cast<int32_t>(static_cast<uint32_t>(alignment) * 2 + size);
    const uint32_t unitSize = static_cast<uint32_t>(std::max(needed, static_cast<int32_t>(container->allocSize)));
    dsMemoryContainerUnit_s* const unit = meAllocNewUnit(container, unitSize);
    topField = &unit->top;
    block = Align(unit->top, alignment);
    unit->top = block + size;
  }
  if (clear != 0 && container->alwaysClear == 0) {
    std::memset(block, 0, static_cast<uint32_t>(*topField - block));
  }
  return block;
}
DETIP_NATIVE(sub_8220CD10, dsMemoryContainerAlloc);

// meAllocNewUnit(container, minSize): a new unit of minSize bytes (cleared if the container always clears) linked in
// after the last unit and made the last. Its data follows its header in the same allocation. Returns it.
dsMemoryContainerUnit_s* meAllocNewUnit(dsMemoryContainer_s* container, uint32_t minSize) {
  const uint32_t bytes = minSize + static_cast<uint32_t>(sizeof(dsMemoryContainerUnit_s));
  void* const block = container->alwaysClear == 0 ? gl::glMemAlloc(bytes) : gl::glMemAllocCleared(bytes);
  dsMemoryContainerUnit_s* const unit = static_cast<dsMemoryContainerUnit_s*>(block);
  unit->node.prevPtr = nullptr;
  unit->node.nextPtr = nullptr;
  dsMemoryContainerUnit_s* const last = container->lastUnit;
  dsLinkedListNode_s* const next = last->node.nextPtr;
  last->node.nextPtr = &unit->node;
  unit->node.prevPtr = &last->node;
  unit->node.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = &unit->node;
  }
  uint8_t* const data = static_cast<uint8_t*>(block) + sizeof(dsMemoryContainerUnit_s);
  unit->sizeAllocated = minSize;
  unit->base = data;
  unit->top = data;
  container->lastUnit = unit;
  return unit;
}
DETIP_NATIVE(sub_8220CED0, meAllocNewUnit);

}  // namespace detip::native::ds
