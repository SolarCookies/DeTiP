/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/

/* DeTiP local change (local_changes.patch): ray queries for the Vulkan driver (SDL_gpu.h, design in DeTiP's
 * docs/native_sdl_raytracing.md 4.2). Included by SDL_gpu_vulkan.c before VULKAN_CreateDevice, so the driver's own
 * helpers are in scope; never built on its own.
 *
 * Asking for ray queries raises the instance to Vulkan 1.2 and, when the device has them, enables
 * VK_KHR_acceleration_structure, VK_KHR_ray_query and VK_KHR_deferred_host_operations with the bufferDeviceAddress,
 * accelerationStructure and rayQuery features; every memory allocation then carries VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT
 * (harmless for memory never used through an address), and SDL_GPU_BUFFERUSAGE_ACCELERATION_STRUCTURE_INPUT buffers get
 * device addresses. A structure's storage, scratch memory and instance uploads are VulkanBuffers without a container in
 * allocations of their own, which the allocator never moves; they are tracked by the command buffers that use them, and
 * a released structure waits in pendingDestroys until its buffer is no longer in flight. Scratch memory and instance
 * uploads come from pools the renderer keeps: a command buffer's builds share one scratch buffer, and an upload is one
 * no command buffer in flight uses. A global barrier before the
 * pass's builds and one after each build order builds against each other and against shader reads. */

#define VULKAN_SCRATCH_ALIGNMENT 256 // the largest minAccelerationStructureScratchOffsetAlignment the spec allows

struct VulkanAccelerationStructure
{
    AccelerationStructureCommonHeader header;
    VulkanBuffer *buffer;
    VkAccelerationStructureKHR handle;
    VkDeviceAddress address;
    VkDeviceSize scratchSize;
    VkDeviceSize updateScratchSize;
    VkQueryPool compactedSizeQuery; // compaction only
};

static VkDeviceAddress VULKAN_INTERNAL_BufferAddress(VulkanRenderer *renderer, VkBuffer buffer)
{
    VkBufferDeviceAddressInfo info;
    info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
    info.pNext = NULL;
    info.buffer = buffer;
    return renderer->rayQuery.vkGetBufferDeviceAddress(renderer->logicalDevice, &info);
}

static VulkanBuffer *VULKAN_INTERNAL_CreateRayQueryBuffer(VulkanRenderer *renderer, VkDeviceSize size, VkBufferUsageFlags usage, VulkanBufferType type)
{
    VulkanBuffer *buffer = (VulkanBuffer *)SDL_calloc(1, sizeof(VulkanBuffer));
    if (!buffer) {
        return NULL;
    }
    buffer->size = size;
    buffer->type = type;
    buffer->transitioned = true;

    VkBufferCreateInfo createinfo;
    createinfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    createinfo.pNext = NULL;
    createinfo.flags = 0;
    createinfo.size = size;
    createinfo.usage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    createinfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    createinfo.queueFamilyIndexCount = 1;
    createinfo.pQueueFamilyIndices = &renderer->queueFamilyIndex;
    VkResult result = renderer->vkCreateBuffer(renderer->logicalDevice, &createinfo, NULL, &buffer->buffer);
    if (result != VK_SUCCESS) {
        SDL_free(buffer);
        CHECK_VULKAN_ERROR_AND_RETURN(result, vkCreateBuffer, NULL);
    }

    // An allocation of its own, so defragmentation never moves a buffer a structure or a build refers to by address.
    if (VULKAN_INTERNAL_BindMemoryForBuffer(renderer, buffer->buffer, size, type, true, &buffer->usedRegion) != 1) {
        renderer->vkDestroyBuffer(renderer->logicalDevice, buffer->buffer, NULL);
        SDL_free(buffer);
        SET_STRING_ERROR_AND_RETURN("Failed to bind memory for an acceleration structure buffer!", NULL);
    }
    buffer->usedRegion->vulkanBuffer = buffer;
    SDL_SetAtomicInt(&buffer->referenceCount, 0);
    return buffer;
}

static Uint8 *VULKAN_INTERNAL_MappedPointer(VulkanBuffer *buffer)
{
    return buffer->usedRegion->allocation->mapPointer + buffer->usedRegion->resourceOffset;
}

// The smallest pooled scratch and upload buffers; larger ones are the next power of two of what a build asks for.
#define VULKAN_RAY_QUERY_SMALLEST_SCRATCH (4ull << 20)
#define VULKAN_RAY_QUERY_SMALLEST_UPLOAD (64ull << 10)

/* A pooled buffer of at least `size` bytes that no command buffer in flight uses (the smallest such), or a new one added
 * to the pool, tracked by `commandBuffer` before the pool's lock is let go so no other command buffer takes it too. */
static VulkanBuffer *VULKAN_INTERNAL_AcquirePooledBuffer(VulkanCommandBuffer *commandBuffer, VulkanBuffer ***pool, Uint32 *count, Uint32 *capacity, VkDeviceSize size, bool upload)
{
    VulkanRenderer *renderer = commandBuffer->renderer;
    VulkanRayQueryRenderer *rayQuery = &renderer->rayQuery;
    VulkanBuffer *found = NULL;
    SDL_LockMutex(rayQuery->poolLock);
    for (Uint32 i = 0; i < *count; i += 1) {
        VulkanBuffer *entry = (*pool)[i];
        if (entry->size >= size && SDL_GetAtomicInt(&entry->referenceCount) == 0 && (!found || entry->size < found->size)) {
            found = entry;
        }
    }
    if (!found) {
        VkDeviceSize newSize = upload ? VULKAN_RAY_QUERY_SMALLEST_UPLOAD : VULKAN_RAY_QUERY_SMALLEST_SCRATCH;
        while (newSize < size) {
            newSize *= 2;
        }
        if (upload) {
            found = VULKAN_INTERNAL_CreateRayQueryBuffer(renderer, newSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, VULKAN_BUFFER_TYPE_TRANSFER);
        } else {
            found = VULKAN_INTERNAL_CreateRayQueryBuffer(renderer, newSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VULKAN_BUFFER_TYPE_GPU);
        }
        if (found) {
            if (*count == *capacity) {
                const Uint32 newCapacity = SDL_max(*capacity * 2, 8);
                VulkanBuffer **grown = (VulkanBuffer **)SDL_realloc(*pool, newCapacity * sizeof(VulkanBuffer *));
                if (!grown) {
                    VULKAN_INTERNAL_DestroyBuffer(renderer, found);
                    SDL_UnlockMutex(rayQuery->poolLock);
                    return NULL;
                }
                *pool = grown;
                *capacity = newCapacity;
            }
            (*pool)[*count] = found;
            *count += 1;
        }
    }
    if (found) {
        VULKAN_INTERNAL_TrackBuffer(commandBuffer, found);
    }
    SDL_UnlockMutex(rayQuery->poolLock);
    return found;
}

// The scratch memory of a build: the command buffer's own while it is large enough, otherwise a larger one from the pool.
static VulkanBuffer *VULKAN_INTERNAL_Scratch(VulkanCommandBuffer *commandBuffer, VkDeviceSize size)
{
    VulkanBuffer *scratch = commandBuffer->rayQuery.scratch;
    if (scratch && scratch->size >= size) {
        return scratch;
    }
    VulkanRayQueryRenderer *pools = &commandBuffer->renderer->rayQuery;
    scratch = VULKAN_INTERNAL_AcquirePooledBuffer(commandBuffer, &pools->scratchPool, &pools->scratchPoolCount, &pools->scratchPoolCapacity, size, false);
    if (scratch) {
        commandBuffer->rayQuery.scratch = scratch;
    }
    return scratch;
}

static void VULKAN_INTERNAL_DestroyRayQueryPools(VulkanRenderer *renderer)
{
    VulkanRayQueryRenderer *rayQuery = &renderer->rayQuery;
    for (Uint32 i = 0; i < rayQuery->scratchPoolCount; i += 1) {
        VULKAN_INTERNAL_DestroyBuffer(renderer, rayQuery->scratchPool[i]);
    }
    for (Uint32 i = 0; i < rayQuery->uploadPoolCount; i += 1) {
        VULKAN_INTERNAL_DestroyBuffer(renderer, rayQuery->uploadPool[i]);
    }
    SDL_free(rayQuery->scratchPool);
    SDL_free(rayQuery->uploadPool);
    rayQuery->scratchPool = NULL;
    rayQuery->uploadPool = NULL;
    rayQuery->scratchPoolCount = rayQuery->uploadPoolCount = 0;
    rayQuery->scratchPoolCapacity = rayQuery->uploadPoolCapacity = 0;
    if (rayQuery->poolLock) {
        SDL_DestroyMutex(rayQuery->poolLock);
        rayQuery->poolLock = NULL;
    }
}

static void VULKAN_INTERNAL_FillTriangles(VulkanRenderer *renderer, VkAccelerationStructureGeometryKHR *geometry, VkIndexType indexType, VkFormat vertexFormat, Uint32 maxVertex, VkGeometryFlagsKHR flags)
{
    SDL_zerop(geometry);
    geometry->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry->geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
    geometry->flags = flags;
    geometry->geometry.triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
    geometry->geometry.triangles.vertexFormat = vertexFormat;
    geometry->geometry.triangles.vertexStride = 12;
    geometry->geometry.triangles.maxVertex = maxVertex;
    geometry->geometry.triangles.indexType = indexType;
    (void)renderer;
}

static void VULKAN_INTERNAL_FillInstances(VkAccelerationStructureGeometryKHR *geometry, VkDeviceAddress instances)
{
    SDL_zerop(geometry);
    geometry->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry->geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
    geometry->geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
    geometry->geometry.instances.arrayOfPointers = VK_FALSE;
    geometry->geometry.instances.data.deviceAddress = instances;
}

// The largest sizes a structure of these counts can need, indexed or not.
static bool VULKAN_INTERNAL_BuildSizes(VulkanRenderer *renderer, const SDL_GPUAccelerationStructureCreateInfo *createinfo, VkAccelerationStructureBuildSizesInfoKHR *sizes)
{
    VkAccelerationStructureBuildGeometryInfoKHR info;
    SDL_zero(info);
    SDL_zerop(sizes);
    info.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    info.flags = createinfo->flags & 0xF; // SDL's flags have the same bits as Vulkan's
    info.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;

    if (createinfo->type == SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL) {
        VkAccelerationStructureGeometryKHR geometry;
        VULKAN_INTERNAL_FillInstances(&geometry, 0);
        info.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
        info.geometryCount = 1;
        info.pGeometries = &geometry;
        sizes->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
        renderer->rayQuery.vkGetAccelerationStructureBuildSizesKHR(renderer->logicalDevice, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, &createinfo->max_instances, sizes);
        return sizes->accelerationStructureSize > 0;
    }

    VkAccelerationStructureGeometryKHR *geometries = (VkAccelerationStructureGeometryKHR *)SDL_calloc(createinfo->max_geometries, sizeof(VkAccelerationStructureGeometryKHR));
    if (!geometries) {
        return false;
    }
    info.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    info.geometryCount = createinfo->max_geometries;
    info.pGeometries = geometries;
    for (int indexed = 0; indexed < 2; indexed += 1) {
        for (Uint32 i = 0; i < createinfo->max_geometries; i += 1) {
            VULKAN_INTERNAL_FillTriangles(renderer, &geometries[i], indexed ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_NONE_KHR, VK_FORMAT_R32G32B32_SFLOAT, createinfo->max_primitive_counts[i] * 3, 0);
        }
        VkAccelerationStructureBuildSizesInfoKHR pass;
        SDL_zero(pass);
        pass.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
        renderer->rayQuery.vkGetAccelerationStructureBuildSizesKHR(renderer->logicalDevice, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &info, createinfo->max_primitive_counts, &pass);
        sizes->accelerationStructureSize = SDL_max(sizes->accelerationStructureSize, pass.accelerationStructureSize);
        sizes->buildScratchSize = SDL_max(sizes->buildScratchSize, pass.buildScratchSize);
        sizes->updateScratchSize = SDL_max(sizes->updateScratchSize, pass.updateScratchSize);
    }
    SDL_free(geometries);
    return sizes->accelerationStructureSize > 0;
}

static void VULKAN_INTERNAL_DestroyAccelerationStructure(VulkanRenderer *renderer, VulkanAccelerationStructure *structure)
{
    if (structure->handle != VK_NULL_HANDLE) {
        renderer->rayQuery.vkDestroyAccelerationStructureKHR(renderer->logicalDevice, structure->handle, NULL);
    }
    if (structure->compactedSizeQuery != VK_NULL_HANDLE) {
        renderer->vkDestroyQueryPool(renderer->logicalDevice, structure->compactedSizeQuery, NULL);
    }
    if (structure->buffer) {
        VULKAN_INTERNAL_ReleaseBuffer(renderer, structure->buffer);
    }
    SDL_GPU_FreeAccelerationStructureHeader(&structure->header);
    SDL_free(structure);
}

static void VULKAN_ReleaseAccelerationStructure(SDL_GPURenderer *driverData, SDL_GPUAccelerationStructure *accelerationStructure)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanAccelerationStructure *structure = (VulkanAccelerationStructure *)accelerationStructure;
    SDL_LockMutex(renderer->disposeLock);
    EXPAND_ARRAY_IF_NEEDED(renderer->rayQuery.pendingDestroys, VulkanAccelerationStructure *, renderer->rayQuery.pendingDestroyCount + 1, renderer->rayQuery.pendingDestroyCapacity, renderer->rayQuery.pendingDestroyCapacity * 2 + 1);
    renderer->rayQuery.pendingDestroys[renderer->rayQuery.pendingDestroyCount] = structure;
    renderer->rayQuery.pendingDestroyCount += 1;
    SDL_UnlockMutex(renderer->disposeLock);
}

static SDL_GPUAccelerationStructure *VULKAN_CreateAccelerationStructure(SDL_GPURenderer *driverData, const SDL_GPUAccelerationStructureCreateInfo *createinfo)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanAccelerationStructure *structure = (VulkanAccelerationStructure *)SDL_calloc(1, sizeof(VulkanAccelerationStructure));
    if (!structure) {
        return NULL;
    }
    if (!SDL_GPU_InitAccelerationStructureHeader(&structure->header, createinfo)) {
        SDL_free(structure);
        return NULL;
    }

    VkDeviceSize size = (VkDeviceSize)SDL_GetNumberProperty(createinfo->props, SDL_PROP_GPU_ACCELERATIONSTRUCTURE_CREATE_SIZE_NUMBER, 0);
    if (size == 0) {
        VkAccelerationStructureBuildSizesInfoKHR sizes;
        if (!VULKAN_INTERNAL_BuildSizes(renderer, createinfo, &sizes)) {
            VULKAN_INTERNAL_DestroyAccelerationStructure(renderer, structure);
            SDL_SetError("Could not size an acceleration structure");
            return NULL;
        }
        size = sizes.accelerationStructureSize;
        structure->scratchSize = sizes.buildScratchSize;
        structure->updateScratchSize = sizes.updateScratchSize;
    }

    structure->buffer = VULKAN_INTERNAL_CreateRayQueryBuffer(renderer, size, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, VULKAN_BUFFER_TYPE_GPU);
    if (!structure->buffer) {
        VULKAN_INTERNAL_DestroyAccelerationStructure(renderer, structure);
        return NULL;
    }

    VkAccelerationStructureCreateInfoKHR info;
    SDL_zero(info);
    info.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
    info.buffer = structure->buffer->buffer;
    info.offset = 0;
    info.size = size;
    info.type = createinfo->type == SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL ? VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR : VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    VkResult result = renderer->rayQuery.vkCreateAccelerationStructureKHR(renderer->logicalDevice, &info, NULL, &structure->handle);
    if (result != VK_SUCCESS) {
        VULKAN_INTERNAL_DestroyAccelerationStructure(renderer, structure);
        CHECK_VULKAN_ERROR_AND_RETURN(result, vkCreateAccelerationStructureKHR, NULL);
    }

    VkAccelerationStructureDeviceAddressInfoKHR addressInfo;
    addressInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR;
    addressInfo.pNext = NULL;
    addressInfo.accelerationStructure = structure->handle;
    structure->address = renderer->rayQuery.vkGetAccelerationStructureDeviceAddressKHR(renderer->logicalDevice, &addressInfo);

    if (createinfo->flags & SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION) {
        VkQueryPoolCreateInfo queryInfo;
        SDL_zero(queryInfo);
        queryInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        queryInfo.queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR;
        queryInfo.queryCount = 1;
        result = renderer->vkCreateQueryPool(renderer->logicalDevice, &queryInfo, NULL, &structure->compactedSizeQuery);
        if (result != VK_SUCCESS) {
            VULKAN_INTERNAL_DestroyAccelerationStructure(renderer, structure);
            CHECK_VULKAN_ERROR_AND_RETURN(result, vkCreateQueryPool, NULL);
        }
    }

    return (SDL_GPUAccelerationStructure *)structure;
}

static void VULKAN_INTERNAL_StructureBarrier(VulkanCommandBuffer *commandBuffer, VkPipelineStageFlags srcStages, VkAccessFlags srcAccess, VkPipelineStageFlags dstStages, VkAccessFlags dstAccess)
{
    VkMemoryBarrier barrier;
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    barrier.pNext = NULL;
    barrier.srcAccessMask = srcAccess;
    barrier.dstAccessMask = dstAccess;
    commandBuffer->renderer->vkCmdPipelineBarrier(commandBuffer->commandBuffer, srcStages, dstStages, 0, 1, &barrier, 0, NULL, 0, NULL);
}

static const VkPipelineStageFlags VULKAN_STRUCTURE_READ_STAGES = VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;

static void VULKAN_BeginAccelerationStructurePass(SDL_GPUCommandBuffer *commandBuffer)
{
    // Shader reads recorded before end before this pass's builds write.
    VULKAN_INTERNAL_StructureBarrier((VulkanCommandBuffer *)commandBuffer, VULKAN_STRUCTURE_READ_STAGES, VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR, VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR);
}

static void VULKAN_EndAccelerationStructurePass(SDL_GPUCommandBuffer *commandBuffer)
{
    (void)commandBuffer;
}

// Builds one structure with SDL owned scratch memory, then makes the build visible to later builds and shaders and,
// for a structure that may be compacted, writes its compacted size into its query.
static void VULKAN_INTERNAL_Build(VulkanCommandBuffer *commandBuffer, VulkanAccelerationStructure *structure, VkAccelerationStructureBuildGeometryInfoKHR *info, const VkAccelerationStructureBuildRangeInfoKHR *ranges, bool update)
{
    VulkanRenderer *renderer = commandBuffer->renderer;
    VkDeviceSize scratchSize = update ? structure->updateScratchSize : structure->scratchSize;
    VulkanBuffer *scratch = VULKAN_INTERNAL_Scratch(commandBuffer, SDL_max(scratchSize, 256) + VULKAN_SCRATCH_ALIGNMENT);
    if (!scratch) {
        return;
    }
    VULKAN_INTERNAL_TrackBuffer(commandBuffer, structure->buffer);

    info->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    info->flags = structure->header.flags & 0xF;
    info->mode = update ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    info->srcAccelerationStructure = update ? structure->handle : VK_NULL_HANDLE;
    info->dstAccelerationStructure = structure->handle;
    info->scratchData.deviceAddress = (VULKAN_INTERNAL_BufferAddress(renderer, scratch->buffer) + VULKAN_SCRATCH_ALIGNMENT - 1) & ~(VkDeviceAddress)(VULKAN_SCRATCH_ALIGNMENT - 1);

    renderer->rayQuery.vkCmdBuildAccelerationStructuresKHR(commandBuffer->commandBuffer, 1, info, &ranges);
    VULKAN_INTERNAL_StructureBarrier(commandBuffer, VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR, VULKAN_STRUCTURE_READ_STAGES, VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR);

    if (structure->compactedSizeQuery != VK_NULL_HANDLE) {
        renderer->vkCmdResetQueryPool(commandBuffer->commandBuffer, structure->compactedSizeQuery, 0, 1);
        renderer->rayQuery.vkCmdWriteAccelerationStructuresPropertiesKHR(commandBuffer->commandBuffer, 1, &structure->handle, VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR, structure->compactedSizeQuery, 0);
    }
}

static void VULKAN_BuildBottomLevelAccelerationStructure(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUAccelerationStructure *accelerationStructure, const SDL_GPUAccelerationStructureTriangles *geometries, Uint32 numGeometries, bool update)
{
    VulkanCommandBuffer *vulkanCommandBuffer = (VulkanCommandBuffer *)commandBuffer;
    VulkanRenderer *renderer = vulkanCommandBuffer->renderer;
    VulkanAccelerationStructure *structure = (VulkanAccelerationStructure *)accelerationStructure;

    VkAccelerationStructureGeometryKHR *descs = (VkAccelerationStructureGeometryKHR *)SDL_calloc(numGeometries, sizeof(VkAccelerationStructureGeometryKHR));
    VkAccelerationStructureBuildRangeInfoKHR *ranges = (VkAccelerationStructureBuildRangeInfoKHR *)SDL_calloc(numGeometries, sizeof(VkAccelerationStructureBuildRangeInfoKHR));
    if (!descs || !ranges) {
        SDL_free(descs);
        SDL_free(ranges);
        return;
    }

    for (Uint32 i = 0; i < numGeometries; i += 1) {
        const SDL_GPUAccelerationStructureTriangles *triangles = &geometries[i];
        const bool indexed = triangles->index_buffer != NULL;
        const VkIndexType indexType = !indexed ? VK_INDEX_TYPE_NONE_KHR : (triangles->index_size == SDL_GPU_INDEXELEMENTSIZE_16BIT ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
        const VkGeometryFlagsKHR flags = (triangles->flags & SDL_GPU_GEOMETRYFLAG_OPAQUE) ? VK_GEOMETRY_OPAQUE_BIT_KHR : 0;
        VULKAN_INTERNAL_FillTriangles(renderer, &descs[i], indexType, VK_FORMAT_R32G32B32_SFLOAT, triangles->vertex_count > 0 ? triangles->vertex_count - 1 : 0, flags);

        VulkanBuffer *vertices = ((VulkanBufferContainer *)triangles->vertex_buffer)->activeBuffer;
        VULKAN_INTERNAL_TrackBuffer(vulkanCommandBuffer, vertices);
        descs[i].geometry.triangles.vertexData.deviceAddress = VULKAN_INTERNAL_BufferAddress(renderer, vertices->buffer) + triangles->vertex_offset;
        descs[i].geometry.triangles.vertexStride = triangles->vertex_stride;
        if (indexed) {
            VulkanBuffer *indices = ((VulkanBufferContainer *)triangles->index_buffer)->activeBuffer;
            VULKAN_INTERNAL_TrackBuffer(vulkanCommandBuffer, indices);
            descs[i].geometry.triangles.indexData.deviceAddress = VULKAN_INTERNAL_BufferAddress(renderer, indices->buffer) + triangles->index_offset;
        }
        ranges[i].primitiveCount = (indexed ? triangles->index_count : triangles->vertex_count) / 3;
    }

    VkAccelerationStructureBuildGeometryInfoKHR info;
    SDL_zero(info);
    info.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    info.geometryCount = numGeometries;
    info.pGeometries = descs;
    VULKAN_INTERNAL_Build(vulkanCommandBuffer, structure, &info, ranges, update);
    SDL_free(descs);
    SDL_free(ranges);
}

static void VULKAN_BuildTopLevelAccelerationStructure(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUAccelerationStructure *accelerationStructure, const SDL_GPUAccelerationStructureInstance *instances, Uint32 numInstances, bool update)
{
    VulkanCommandBuffer *vulkanCommandBuffer = (VulkanCommandBuffer *)commandBuffer;
    VulkanRenderer *renderer = vulkanCommandBuffer->renderer;
    VulkanAccelerationStructure *structure = (VulkanAccelerationStructure *)accelerationStructure;

    VkDeviceAddress instanceAddress = 0;
    if (numInstances > 0) {
        VulkanRayQueryRenderer *pools = &renderer->rayQuery;
        VulkanBuffer *upload = VULKAN_INTERNAL_AcquirePooledBuffer(vulkanCommandBuffer, &pools->uploadPool, &pools->uploadPoolCount, &pools->uploadPoolCapacity, (VkDeviceSize)numInstances * sizeof(VkAccelerationStructureInstanceKHR), true);
        if (!upload) {
            return;
        }
        VkAccelerationStructureInstanceKHR *descs = (VkAccelerationStructureInstanceKHR *)VULKAN_INTERNAL_MappedPointer(upload);
        for (Uint32 i = 0; i < numInstances; i += 1) {
            const SDL_GPUAccelerationStructureInstance *instance = &instances[i];
            VulkanAccelerationStructure *bottom = (VulkanAccelerationStructure *)instance->bottom_level;
            SDL_memcpy(descs[i].transform.matrix, instance->transform, sizeof(descs[i].transform.matrix));
            descs[i].instanceCustomIndex = instance->instance_id & 0xFFFFFF;
            descs[i].mask = instance->mask;
            descs[i].instanceShaderBindingTableRecordOffset = 0;
            descs[i].flags = instance->flags & 0xF; // the same bits as VkGeometryInstanceFlagsKHR
            descs[i].accelerationStructureReference = bottom->address;
            VULKAN_INTERNAL_TrackBuffer(vulkanCommandBuffer, bottom->buffer);
        }
        instanceAddress = VULKAN_INTERNAL_BufferAddress(renderer, upload->buffer);
    }

    VkAccelerationStructureGeometryKHR geometry;
    VULKAN_INTERNAL_FillInstances(&geometry, instanceAddress);
    VkAccelerationStructureBuildRangeInfoKHR range;
    SDL_zero(range);
    range.primitiveCount = numInstances;

    VkAccelerationStructureBuildGeometryInfoKHR info;
    SDL_zero(info);
    info.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
    info.geometryCount = 1;
    info.pGeometries = &geometry;
    VULKAN_INTERNAL_Build(vulkanCommandBuffer, structure, &info, &range, update);
}

static void VULKAN_CompactAccelerationStructure(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUAccelerationStructure *source, SDL_GPUAccelerationStructure *destination)
{
    VulkanCommandBuffer *vulkanCommandBuffer = (VulkanCommandBuffer *)commandBuffer;
    VulkanAccelerationStructure *from = (VulkanAccelerationStructure *)source;
    VulkanAccelerationStructure *to = (VulkanAccelerationStructure *)destination;
    VULKAN_INTERNAL_TrackBuffer(vulkanCommandBuffer, from->buffer);
    VULKAN_INTERNAL_TrackBuffer(vulkanCommandBuffer, to->buffer);

    VkCopyAccelerationStructureInfoKHR info;
    info.sType = VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR;
    info.pNext = NULL;
    info.src = from->handle;
    info.dst = to->handle;
    info.mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR;
    vulkanCommandBuffer->renderer->rayQuery.vkCmdCopyAccelerationStructureKHR(vulkanCommandBuffer->commandBuffer, &info);
    VULKAN_INTERNAL_StructureBarrier(vulkanCommandBuffer, VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR, VULKAN_STRUCTURE_READ_STAGES, VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR);
}

static bool VULKAN_GetAccelerationStructureCompactedSize(SDL_GPURenderer *driverData, SDL_GPUAccelerationStructure *accelerationStructure, Uint64 *size)
{
    VulkanRenderer *renderer = (VulkanRenderer *)driverData;
    VulkanAccelerationStructure *structure = (VulkanAccelerationStructure *)accelerationStructure;
    if (structure->compactedSizeQuery == VK_NULL_HANDLE || !structure->header.built) {
        return false;
    }
    VkResult result = renderer->vkGetQueryPoolResults(renderer->logicalDevice, structure->compactedSizeQuery, 0, 1, sizeof(Uint64), size, sizeof(Uint64), VK_QUERY_RESULT_64_BIT);
    return result == VK_SUCCESS && *size > 0;
}

static void VULKAN_INTERNAL_BindAccelerationStructures(VulkanCommandBuffer *commandBuffer, VkAccelerationStructureKHR *handles, Uint32 firstSlot, SDL_GPUAccelerationStructure *const *structures, Uint32 numStructures)
{
    for (Uint32 i = 0; i < numStructures; i += 1) {
        VulkanAccelerationStructure *structure = (VulkanAccelerationStructure *)structures[i];
        VULKAN_INTERNAL_TrackBuffer(commandBuffer, structure->buffer);
        handles[firstSlot + i] = structure->handle;
    }
}

static void VULKAN_BindComputeAccelerationStructures(SDL_GPUCommandBuffer *commandBuffer, Uint32 firstSlot, SDL_GPUAccelerationStructure *const *structures, Uint32 numStructures)
{
    VulkanCommandBuffer *vulkanCommandBuffer = (VulkanCommandBuffer *)commandBuffer;
    VULKAN_INTERNAL_BindAccelerationStructures(vulkanCommandBuffer, vulkanCommandBuffer->rayQuery.compute, firstSlot, structures, numStructures);
    vulkanCommandBuffer->needNewComputeReadOnlyDescriptorSet = true;
}

static void VULKAN_BindFragmentAccelerationStructures(SDL_GPUCommandBuffer *commandBuffer, Uint32 firstSlot, SDL_GPUAccelerationStructure *const *structures, Uint32 numStructures)
{
    VulkanCommandBuffer *vulkanCommandBuffer = (VulkanCommandBuffer *)commandBuffer;
    VULKAN_INTERNAL_BindAccelerationStructures(vulkanCommandBuffer, vulkanCommandBuffer->rayQuery.fragment, firstSlot, structures, numStructures);
    vulkanCommandBuffer->needNewFragmentResourceDescriptorSet = true;
}

// Hooks

static Uint32 VULKAN_INTERNAL_RayQueryInstanceVersion(VulkanRenderer *renderer, struct VulkanFeatures *features, Uint32 apiVersion)
{
    // Only a device of SDL's own options is raised; one with the caller's options keeps the version they asked for.
    if (renderer->rayQuery.requested && !features->usesCustomVulkanOptions && apiVersion < VK_API_VERSION_1_2) {
        return VK_API_VERSION_1_2;
    }
    return apiVersion;
}

static bool VULKAN_INTERNAL_HasDeviceExtension(VkExtensionProperties *extensions, Uint32 count, const char *name)
{
    for (Uint32 i = 0; i < count; i += 1) {
        if (SDL_strcmp(extensions[i].extensionName, name) == 0) {
            return true;
        }
    }
    return false;
}

static const char *VULKAN_RAY_QUERY_EXTENSIONS[] = {
    VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
    VK_KHR_RAY_QUERY_EXTENSION_NAME,
    VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME
};

static void VULKAN_INTERNAL_RayQueryPrepareDevice(VulkanRenderer *renderer, struct VulkanFeatures *features, VkDeviceCreateInfo *createInfo)
{
    VulkanRayQueryRenderer *rayQuery = &renderer->rayQuery;
    rayQuery->willEnable = false;
    if (!rayQuery->requested) {
        return;
    }

    VkPhysicalDeviceProperties properties;
    renderer->vkGetPhysicalDeviceProperties(renderer->physicalDevice, &properties);
    const Uint32 instanceVersion = features->usesCustomVulkanOptions ? features->desiredApiVersion : VK_API_VERSION_1_2;
    bool supported = properties.apiVersion >= VK_API_VERSION_1_2 && instanceVersion >= VK_API_VERSION_1_2 && renderer->vkGetPhysicalDeviceFeatures2 != NULL;

    if (supported) {
        Uint32 count = 0;
        renderer->vkEnumerateDeviceExtensionProperties(renderer->physicalDevice, NULL, &count, NULL);
        VkExtensionProperties *extensions = (VkExtensionProperties *)SDL_malloc(count * sizeof(VkExtensionProperties));
        if (extensions) {
            renderer->vkEnumerateDeviceExtensionProperties(renderer->physicalDevice, NULL, &count, extensions);
            for (Uint32 i = 0; i < SDL_arraysize(VULKAN_RAY_QUERY_EXTENSIONS); i += 1) {
                supported = supported && VULKAN_INTERNAL_HasDeviceExtension(extensions, count, VULKAN_RAY_QUERY_EXTENSIONS[i]);
            }
            SDL_free(extensions);
        } else {
            supported = false;
        }
    }

    if (supported) {
        VkPhysicalDeviceAccelerationStructureFeaturesKHR accelerationStructure;
        VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures;
        VkPhysicalDeviceVulkan12Features vulkan12;
        VkPhysicalDeviceFeatures2 features2;
        SDL_zero(accelerationStructure);
        SDL_zero(rayQueryFeatures);
        SDL_zero(vulkan12);
        SDL_zero(features2);
        accelerationStructure.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
        rayQueryFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
        rayQueryFeatures.pNext = &accelerationStructure;
        vulkan12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        vulkan12.pNext = &rayQueryFeatures;
        features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        features2.pNext = &vulkan12;
        renderer->vkGetPhysicalDeviceFeatures2(renderer->physicalDevice, &features2);
        supported = accelerationStructure.accelerationStructure && rayQueryFeatures.rayQuery && vulkan12.bufferDeviceAddress;
    }

    if (!supported) {
        SDL_LogInfo(SDL_LOG_CATEGORY_GPU, "SDL GPU Vulkan: ray queries were asked for but the device does not have them");
        return;
    }

    // The extensions, after the ones SDL already enables.
    const Uint32 extensionCount = createInfo->enabledExtensionCount;
    rayQuery->extensionNames = (const char **)SDL_malloc((extensionCount + SDL_arraysize(VULKAN_RAY_QUERY_EXTENSIONS)) * sizeof(const char *));
    if (!rayQuery->extensionNames) {
        return;
    }
    for (Uint32 i = 0; i < extensionCount; i += 1) {
        rayQuery->extensionNames[i] = createInfo->ppEnabledExtensionNames[i];
    }
    for (Uint32 i = 0; i < SDL_arraysize(VULKAN_RAY_QUERY_EXTENSIONS); i += 1) {
        rayQuery->extensionNames[extensionCount + i] = VULKAN_RAY_QUERY_EXTENSIONS[i];
    }
    createInfo->ppEnabledExtensionNames = rayQuery->extensionNames;
    createInfo->enabledExtensionCount = extensionCount + SDL_arraysize(VULKAN_RAY_QUERY_EXTENSIONS);

    // The features, at the front of the chain. A chain that already holds the Vulkan 1.2 features (the caller's
    // options) gets bufferDeviceAddress set there instead of a second copy of the structure.
    SDL_zero(rayQuery->accelerationStructureFeatures);
    SDL_zero(rayQuery->rayQueryFeatures);
    SDL_zero(rayQuery->vulkan12Features);
    rayQuery->accelerationStructureFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
    rayQuery->accelerationStructureFeatures.accelerationStructure = VK_TRUE;
    rayQuery->accelerationStructureFeatures.pNext = (void *)createInfo->pNext;
    rayQuery->rayQueryFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
    rayQuery->rayQueryFeatures.rayQuery = VK_TRUE;
    rayQuery->rayQueryFeatures.pNext = &rayQuery->accelerationStructureFeatures;
    if (createInfo->pEnabledFeatures != NULL) {
        rayQuery->vulkan12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        rayQuery->vulkan12Features.bufferDeviceAddress = VK_TRUE;
        rayQuery->vulkan12Features.pNext = &rayQuery->rayQueryFeatures;
        createInfo->pNext = &rayQuery->vulkan12Features;
    } else {
        features->desiredVulkan12DeviceFeatures.bufferDeviceAddress = VK_TRUE;
        createInfo->pNext = &rayQuery->rayQueryFeatures;
    }
    rayQuery->willEnable = true;
}

#define VULKAN_RAY_QUERY_FUNCTION(name, type)                                                            \
    rayQuery->name = (type)renderer->vkGetDeviceProcAddr(renderer->logicalDevice, #name);              \
    loaded = loaded && rayQuery->name != NULL;

static void VULKAN_INTERNAL_RayQueryDeviceCreated(VulkanRenderer *renderer)
{
    VulkanRayQueryRenderer *rayQuery = &renderer->rayQuery;
    SDL_free((void *)rayQuery->extensionNames);
    rayQuery->extensionNames = NULL;
    rayQuery->enabled = false;
    rayQuery->poolLock = SDL_CreateMutex();

    if (rayQuery->willEnable) {
        bool loaded = true;
        VULKAN_RAY_QUERY_FUNCTION(vkCreateAccelerationStructureKHR, PFN_vkCreateAccelerationStructureKHR)
        VULKAN_RAY_QUERY_FUNCTION(vkDestroyAccelerationStructureKHR, PFN_vkDestroyAccelerationStructureKHR)
        VULKAN_RAY_QUERY_FUNCTION(vkGetAccelerationStructureBuildSizesKHR, PFN_vkGetAccelerationStructureBuildSizesKHR)
        VULKAN_RAY_QUERY_FUNCTION(vkGetAccelerationStructureDeviceAddressKHR, PFN_vkGetAccelerationStructureDeviceAddressKHR)
        VULKAN_RAY_QUERY_FUNCTION(vkCmdBuildAccelerationStructuresKHR, PFN_vkCmdBuildAccelerationStructuresKHR)
        VULKAN_RAY_QUERY_FUNCTION(vkCmdCopyAccelerationStructureKHR, PFN_vkCmdCopyAccelerationStructureKHR)
        VULKAN_RAY_QUERY_FUNCTION(vkCmdWriteAccelerationStructuresPropertiesKHR, PFN_vkCmdWriteAccelerationStructuresPropertiesKHR)
        VULKAN_RAY_QUERY_FUNCTION(vkGetBufferDeviceAddress, PFN_vkGetBufferDeviceAddress)
        rayQuery->enabled = loaded;
    }
    SDL_SetBooleanProperty(renderer->props, SDL_PROP_GPU_DEVICE_RAY_QUERY_BOOLEAN, rayQuery->enabled);
}

#undef VULKAN_RAY_QUERY_FUNCTION

static void VULKAN_INTERNAL_AssignRayQueryDriver(SDL_GPUDevice *device, VulkanRenderer *renderer)
{
    if (!renderer->rayQuery.enabled) {
        return;
    }
    device->CreateAccelerationStructure = VULKAN_CreateAccelerationStructure;
    device->ReleaseAccelerationStructure = VULKAN_ReleaseAccelerationStructure;
    device->BeginAccelerationStructurePass = VULKAN_BeginAccelerationStructurePass;
    device->BuildBottomLevelAccelerationStructure = VULKAN_BuildBottomLevelAccelerationStructure;
    device->BuildTopLevelAccelerationStructure = VULKAN_BuildTopLevelAccelerationStructure;
    device->CompactAccelerationStructure = VULKAN_CompactAccelerationStructure;
    device->EndAccelerationStructurePass = VULKAN_EndAccelerationStructurePass;
    device->GetAccelerationStructureCompactedSize = VULKAN_GetAccelerationStructureCompactedSize;
    device->BindComputeAccelerationStructures = VULKAN_BindComputeAccelerationStructures;
    device->BindFragmentAccelerationStructures = VULKAN_BindFragmentAccelerationStructures;
}

static void VULKAN_INTERNAL_RayQueryPerformPendingDestroys(VulkanRenderer *renderer, bool force)
{
    VulkanRayQueryRenderer *rayQuery = &renderer->rayQuery;
    for (Sint32 i = (Sint32)rayQuery->pendingDestroyCount - 1; i >= 0; i -= 1) {
        VulkanAccelerationStructure *structure = rayQuery->pendingDestroys[i];
        if (force || structure->buffer == NULL || SDL_GetAtomicInt(&structure->buffer->referenceCount) == 0) {
            VULKAN_INTERNAL_DestroyAccelerationStructure(renderer, structure);
            rayQuery->pendingDestroys[i] = rayQuery->pendingDestroys[rayQuery->pendingDestroyCount - 1];
            rayQuery->pendingDestroyCount -= 1;
        }
    }
    if (force) {
        VULKAN_INTERNAL_DestroyRayQueryPools(renderer);
        SDL_free(rayQuery->pendingDestroys);
        rayQuery->pendingDestroys = NULL;
        rayQuery->pendingDestroyCapacity = 0;
    }
}

static Uint32 VULKAN_INTERNAL_WriteAccelerationStructures(VkDescriptorSet set, Uint32 firstBinding, Uint32 count, VkAccelerationStructureKHR *structures, VkWriteDescriptorSetAccelerationStructureKHR *structureWrites, VkWriteDescriptorSet *writes)
{
    for (Uint32 i = 0; i < count; i += 1) {
        structureWrites[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
        structureWrites[i].pNext = NULL;
        structureWrites[i].accelerationStructureCount = 1;
        structureWrites[i].pAccelerationStructures = &structures[i];

        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].pNext = &structureWrites[i];
        writes[i].dstSet = set;
        writes[i].dstBinding = firstBinding + i;
        writes[i].dstArrayElement = 0;
        writes[i].descriptorCount = 1;
        writes[i].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
        writes[i].pImageInfo = NULL;
        writes[i].pBufferInfo = NULL;
        writes[i].pTexelBufferView = NULL;
    }
    return count;
}
