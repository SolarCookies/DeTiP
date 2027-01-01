#pragma once

// ds_memorycontainer, native: memory handed out in order from a chain of allocations (units), freed all at once. The
// container's first unit is the container itself, so its lastUnit points into it: in 32 bit pointer mode a container
// lives in the native arena, like every struct a Ptr points at.

#include <cstdint>

#include "game/ds/ds_types.h"

namespace detip::native::ds {

void dsMemoryContainerConstruct(dsMemoryContainer_s* container, uint32_t initialSize);
uint32_t dsMemoryContainerConstructCustomMemoryX(dsMemoryContainer_s* container, uint32_t initialSize, void* memory, int32_t memorySize, int32_t alwaysClear);
void dsMemoryContainerDestruct(dsMemoryContainer_s* container);
void dsMemoryContainerFreeAll(dsMemoryContainer_s* container, int32_t releaseExtraContainerUnits);
void* serialiseTreeNodeWriteString(dsMemoryContainer_s* container, uint32_t size, int32_t alignment, const void* source);
void* dsMemoryContainerAlloc(dsMemoryContainer_s* container, uint32_t size, int32_t clear, int32_t alignment);
dsMemoryContainerUnit_s* meAllocNewUnit(dsMemoryContainer_s* container, uint32_t minSize);

}  // namespace detip::native::ds
