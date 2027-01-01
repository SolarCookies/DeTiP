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

/* DeTiP local change (local_changes.patch): ray queries for the Direct3D 12 driver (SDL_gpu.h, design in DeTiP's
 * docs/native_sdl_raytracing.md 4.1). Included by SDL_gpu_d3d12.c before D3D12_CreateDevice, so the driver's own
 * helpers are in scope; never built on its own.
 *
 * An acceleration structure is a default heap buffer created in D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE,
 * which it never leaves. Its buffers are D3D12Buffers without a container, tracked by the command buffers that use
 * them and destroyed through the driver's deferred release, so a structure released while in flight lives until its
 * command buffers complete. Scratch memory, instance uploads and the compacted sizes come from pools the renderer keeps
 * (the header's D3D12RayQueryRenderer), so a build makes no committed resource of its own: a command buffer's builds
 * share one scratch buffer, an instance upload is a pooled upload buffer no command buffer in flight uses, and a
 * compactable structure takes a slot of a compacted size page. A structure is placed in a range of a large arena buffer
 * (D3D12RayQueryArena) and its buffer is a stand in without a resource, tracked by the command buffers that use it; a
 * released structure's range goes back to its arena once the stand in is no longer in flight. Builds read their inputs in the buffers' default state, which includes
 * NON_PIXEL_SHADER_RESOURCE for SDL_GPU_BUFFERUSAGE_ACCELERATION_STRUCTURE_INPUT; a global UAV barrier after each build
 * orders it before later builds and shader reads. */

typedef struct D3D12AccelerationStructure
{
    AccelerationStructureCommonHeader header;
    D3D12Buffer *buffer;          // the structure; a top level one's SRV is in buffer->srvDescriptor
    D3D12RayQueryArena *arena;    // the arena the structure is placed in; buffer is then a stand in with no resource of its
    D3D12RayQueryRange range;     // own, its address the range's, tracked by command buffers like any buffer
    UINT64 scratchSize;           // for a build
    UINT64 updateScratchSize;     // for a refit
    D3D12RayQueryCompactPage *compactPage; // compaction only: the page whose slot the build writes its compacted size to
    Uint32 compactSlot;
} D3D12AccelerationStructure;

static D3D12Buffer *D3D12_INTERNAL_CreateRayQueryBuffer(D3D12Renderer *renderer, UINT64 size, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES initialState, D3D12_RESOURCE_FLAGS flags, bool map)
{
    D3D12Buffer *buffer = (D3D12Buffer *)SDL_calloc(1, sizeof(D3D12Buffer));
    if (!buffer) {
        return NULL;
    }

    D3D12_HEAP_PROPERTIES heapProperties;
    SDL_zero(heapProperties);
    heapProperties.Type = heapType;
    heapProperties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    heapProperties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;

    D3D12_RESOURCE_DESC desc;
    SDL_zero(desc);
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    desc.Width = SDL_max(size, 256);
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    desc.Flags = flags;

    HRESULT res = ID3D12Device_CreateCommittedResource(renderer->device, &heapProperties, D3D12_HEAP_FLAG_NONE, &desc, initialState, NULL, D3D_GUID(D3D_IID_ID3D12Resource), (void **)&buffer->handle);
    if (FAILED(res)) {
        SDL_free(buffer);
        D3D12_INTERNAL_SetError(renderer, "Could not create an acceleration structure buffer!", res);
        return NULL;
    }

    buffer->virtualAddress = ID3D12Resource_GetGPUVirtualAddress(buffer->handle);
    buffer->transitioned = true;
    SDL_SetAtomicInt(&buffer->referenceCount, 0);
    if (map) {
        D3D12_RANGE range;
        range.Begin = 0;
        range.End = 0;
        res = ID3D12Resource_Map(buffer->handle, 0, &range, (void **)&buffer->mapPointer);
        if (FAILED(res)) {
            D3D12_INTERNAL_DestroyBuffer(buffer);
            D3D12_INTERNAL_SetError(renderer, "Could not map an acceleration structure buffer!", res);
            return NULL;
        }
    }
    return buffer;
}

// The smallest pooled scratch and upload buffers; larger ones are the next power of two of what a build asks for.
#define D3D12_RAY_QUERY_SMALLEST_SCRATCH (4ull << 20)
#define D3D12_RAY_QUERY_SMALLEST_UPLOAD (64ull << 10)

static UINT64 D3D12_INTERNAL_PoolSize(UINT64 size, UINT64 smallest)
{
    UINT64 rounded = smallest;
    while (rounded < size) {
        rounded *= 2;
    }
    return rounded;
}

/* A pooled buffer of at least `size` bytes that no command buffer in flight uses (the smallest such), or a new one added
 * to the pool, tracked by `commandBuffer` before the pool's lock is let go so no other command buffer takes it too. */
static D3D12Buffer *D3D12_INTERNAL_AcquirePooledBuffer(D3D12CommandBuffer *commandBuffer, D3D12RayQueryPooledBuffer **pool, Uint32 *count, Uint32 *capacity, UINT64 size, bool upload, UINT64 *pooledSize)
{
    D3D12Renderer *renderer = commandBuffer->renderer;
    D3D12RayQueryRenderer *rayQuery = &renderer->rayQuery;
    D3D12Buffer *found = NULL;
    SDL_LockMutex(rayQuery->poolLock);
    Sint32 best = -1;
    for (Uint32 i = 0; i < *count; i += 1) {
        const D3D12RayQueryPooledBuffer *entry = &(*pool)[i];
        if (entry->size >= size && SDL_GetAtomicInt(&entry->buffer->referenceCount) == 0 && (best < 0 || entry->size < (*pool)[best].size)) {
            best = (Sint32)i;
        }
    }
    if (best >= 0) {
        found = (*pool)[best].buffer;
        *pooledSize = (*pool)[best].size;
    } else {
        const UINT64 newSize = D3D12_INTERNAL_PoolSize(size, upload ? D3D12_RAY_QUERY_SMALLEST_UPLOAD : D3D12_RAY_QUERY_SMALLEST_SCRATCH);
        if (upload) {
            found = D3D12_INTERNAL_CreateRayQueryBuffer(renderer, newSize, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_FLAG_NONE, true);
        } else {
            found = D3D12_INTERNAL_CreateRayQueryBuffer(renderer, newSize, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, false);
        }
        if (found) {
            if (*count == *capacity) {
                const Uint32 newCapacity = SDL_max(*capacity * 2, 8);
                D3D12RayQueryPooledBuffer *grown = (D3D12RayQueryPooledBuffer *)SDL_realloc(*pool, newCapacity * sizeof(D3D12RayQueryPooledBuffer));
                if (!grown) {
                    D3D12_INTERNAL_DestroyBuffer(found);
                    SDL_UnlockMutex(rayQuery->poolLock);
                    return NULL;
                }
                *pool = grown;
                *capacity = newCapacity;
            }
            (*pool)[*count].buffer = found;
            (*pool)[*count].size = newSize;
            *count += 1;
            *pooledSize = newSize;
        }
    }
    if (found) {
        D3D12_INTERNAL_TrackBuffer(commandBuffer, found);
    }
    SDL_UnlockMutex(rayQuery->poolLock);
    return found;
}

// The arenas structures are placed in: 32 MB each, or a structure's own size when larger.
#define D3D12_RAY_QUERY_ARENA_SIZE (32ull << 20)

// Ranges released structures held whose stand ins are no longer in flight, given back to their arenas (merged with the
// free ranges beside them). The pool lock is held.
static void D3D12_INTERNAL_ReturnPendingRanges(D3D12RayQueryRenderer *rayQuery)
{
    for (Sint32 i = (Sint32)rayQuery->pendingRangeCount - 1; i >= 0; i -= 1) {
        D3D12RayQueryPendingRange *pending = &rayQuery->pendingRanges[i];
        if (SDL_GetAtomicInt(&pending->standIn->referenceCount) != 0) {
            continue;
        }
        D3D12RayQueryArena *arena = pending->arena;
        Uint32 at = 0;
        while (at < arena->freeCount && arena->free[at].offset < pending->range.offset) {
            at += 1;
        }
        if (arena->freeCount == arena->freeCapacity) {
            const Uint32 newCapacity = SDL_max(arena->freeCapacity * 2, 16);
            D3D12RayQueryRange *grown = (D3D12RayQueryRange *)SDL_realloc(arena->free, newCapacity * sizeof(D3D12RayQueryRange));
            if (!grown) {
                continue; // tried again at the next release or make
            }
            arena->free = grown;
            arena->freeCapacity = newCapacity;
        }
        SDL_memmove(&arena->free[at + 1], &arena->free[at], (arena->freeCount - at) * sizeof(D3D12RayQueryRange));
        arena->free[at] = pending->range;
        arena->freeCount += 1;
        if (at + 1 < arena->freeCount && arena->free[at].offset + arena->free[at].size == arena->free[at + 1].offset) {
            arena->free[at].size += arena->free[at + 1].size;
            SDL_memmove(&arena->free[at + 1], &arena->free[at + 2], (arena->freeCount - at - 2) * sizeof(D3D12RayQueryRange));
            arena->freeCount -= 1;
        }
        if (at > 0 && arena->free[at - 1].offset + arena->free[at - 1].size == arena->free[at].offset) {
            arena->free[at - 1].size += arena->free[at].size;
            SDL_memmove(&arena->free[at], &arena->free[at + 1], (arena->freeCount - at - 1) * sizeof(D3D12RayQueryRange));
            arena->freeCount -= 1;
        }
        D3D12_INTERNAL_DestroyBuffer(pending->standIn);
        rayQuery->pendingRanges[i] = rayQuery->pendingRanges[rayQuery->pendingRangeCount - 1];
        rayQuery->pendingRangeCount -= 1;
    }
}

// Places a new structure of `size` bytes (256 byte aligned) in the first arena range that fits, or a new arena, and
// makes its stand in buffer.
static bool D3D12_INTERNAL_PlaceStructure(D3D12Renderer *renderer, D3D12AccelerationStructure *structure, UINT64 size)
{
    D3D12RayQueryRenderer *rayQuery = &renderer->rayQuery;
    D3D12Buffer *standIn = (D3D12Buffer *)SDL_calloc(1, sizeof(D3D12Buffer));
    if (!standIn) {
        return false;
    }
    SDL_LockMutex(rayQuery->poolLock);
    D3D12_INTERNAL_ReturnPendingRanges(rayQuery);
    D3D12RayQueryArena *arena = NULL;
    Uint32 at = 0;
    for (Uint32 a = 0; a < rayQuery->arenaCount && !arena; a += 1) {
        for (Uint32 f = 0; f < rayQuery->arenas[a]->freeCount; f += 1) {
            if (rayQuery->arenas[a]->free[f].size >= size) {
                arena = rayQuery->arenas[a];
                at = f;
                break;
            }
        }
    }
    if (!arena) {
        D3D12RayQueryArena **grown = (D3D12RayQueryArena **)SDL_realloc(rayQuery->arenas, (rayQuery->arenaCount + 1) * sizeof(D3D12RayQueryArena *));
        if (grown) {
            rayQuery->arenas = grown;
            arena = (D3D12RayQueryArena *)SDL_calloc(1, sizeof(D3D12RayQueryArena));
        }
        if (arena) {
            arena->size = SDL_max(size, D3D12_RAY_QUERY_ARENA_SIZE);
            arena->freeCapacity = 16;
            arena->free = (D3D12RayQueryRange *)SDL_calloc(arena->freeCapacity, sizeof(D3D12RayQueryRange));
            arena->buffer = arena->free ? D3D12_INTERNAL_CreateRayQueryBuffer(renderer, arena->size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, false) : NULL;
            if (!arena->buffer) {
                SDL_free(arena->free);
                SDL_free(arena);
                arena = NULL;
            }
        }
        if (!arena) {
            SDL_UnlockMutex(rayQuery->poolLock);
            SDL_free(standIn);
            return false;
        }
        arena->free[0].offset = 0;
        arena->free[0].size = arena->size;
        arena->freeCount = 1;
        rayQuery->arenas[rayQuery->arenaCount] = arena;
        rayQuery->arenaCount += 1;
        at = 0;
    }
    structure->arena = arena;
    structure->range.offset = arena->free[at].offset;
    structure->range.size = size;
    arena->free[at].offset += size;
    arena->free[at].size -= size;
    if (arena->free[at].size == 0) {
        SDL_memmove(&arena->free[at], &arena->free[at + 1], (arena->freeCount - at - 1) * sizeof(D3D12RayQueryRange));
        arena->freeCount -= 1;
    }
    SDL_UnlockMutex(rayQuery->poolLock);

    standIn->virtualAddress = arena->buffer->virtualAddress + structure->range.offset;
    standIn->transitioned = true;
    SDL_SetAtomicInt(&standIn->referenceCount, 0);
    structure->buffer = standIn;
    return true;
}

// A released structure's range, given back once its stand in is no longer in flight.
static void D3D12_INTERNAL_ReleasePlacedStructure(D3D12Renderer *renderer, D3D12AccelerationStructure *structure)
{
    D3D12RayQueryRenderer *rayQuery = &renderer->rayQuery;
    SDL_LockMutex(rayQuery->poolLock);
    if (rayQuery->pendingRangeCount == rayQuery->pendingRangeCapacity) {
        const Uint32 newCapacity = SDL_max(rayQuery->pendingRangeCapacity * 2, 64);
        D3D12RayQueryPendingRange *grown = (D3D12RayQueryPendingRange *)SDL_realloc(rayQuery->pendingRanges, newCapacity * sizeof(D3D12RayQueryPendingRange));
        if (!grown) {
            SDL_UnlockMutex(rayQuery->poolLock);
            return; // the range is lost to its arena, the stand in kept; never seen in practice
        }
        rayQuery->pendingRanges = grown;
        rayQuery->pendingRangeCapacity = newCapacity;
    }
    D3D12RayQueryPendingRange *pending = &rayQuery->pendingRanges[rayQuery->pendingRangeCount];
    pending->arena = structure->arena;
    pending->range = structure->range;
    pending->standIn = structure->buffer;
    rayQuery->pendingRangeCount += 1;
    D3D12_INTERNAL_ReturnPendingRanges(rayQuery);
    SDL_UnlockMutex(rayQuery->poolLock);
    structure->buffer = NULL;
    structure->arena = NULL;
}

// The scratch memory of a build: the command buffer's own while it is large enough (a barrier follows every build, so
// builds in a row can share it), otherwise a larger one from the pool.
static D3D12Buffer *D3D12_INTERNAL_Scratch(D3D12CommandBuffer *commandBuffer, UINT64 size)
{
    D3D12RayQueryCommandBuffer *rayQuery = &commandBuffer->rayQuery;
    if (rayQuery->scratch && rayQuery->scratchSize >= size) {
        return rayQuery->scratch;
    }
    D3D12RayQueryRenderer *pools = &commandBuffer->renderer->rayQuery;
    UINT64 pooledSize = 0;
    D3D12Buffer *scratch = D3D12_INTERNAL_AcquirePooledBuffer(commandBuffer, &pools->scratchPool, &pools->scratchPoolCount, &pools->scratchPoolCapacity, size, false, &pooledSize);
    if (scratch) {
        rayQuery->scratch = scratch;
        rayQuery->scratchSize = pooledSize;
    }
    return scratch;
}

/* A compacted size slot for a new compactable structure, its readback word set to 0 so the size reads as not written
 * until the structure's build has run (a slot let go keeps the size of the structure that had it). The readback heap is
 * CPU memory the GPU only copies into, so the word is written through the mapping and unmapped with an empty written
 * range, as the debug layer asks of readback heaps. */
static bool D3D12_INTERNAL_TakeCompactSlot(D3D12Renderer *renderer, D3D12AccelerationStructure *structure)
{
    D3D12RayQueryRenderer *rayQuery = &renderer->rayQuery;
    SDL_LockMutex(rayQuery->poolLock);
    D3D12RayQueryCompactPage *page = NULL;
    for (Uint32 i = 0; i < rayQuery->compactPageCount; i += 1) {
        if (rayQuery->compactPages[i]->used < D3D12_RAY_QUERY_COMPACT_SLOTS) {
            page = rayQuery->compactPages[i];
            break;
        }
    }
    if (!page) {
        D3D12RayQueryCompactPage **grown = (D3D12RayQueryCompactPage **)SDL_realloc(rayQuery->compactPages, (rayQuery->compactPageCount + 1) * sizeof(D3D12RayQueryCompactPage *));
        page = (D3D12RayQueryCompactPage *)SDL_calloc(1, sizeof(D3D12RayQueryCompactPage));
        if (grown) {
            rayQuery->compactPages = grown;
        }
        if (page && grown) {
            const UINT64 bytes = D3D12_RAY_QUERY_COMPACT_SLOTS * sizeof(UINT64);
            page->postbuild = D3D12_INTERNAL_CreateRayQueryBuffer(renderer, bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, false);
            page->readback = D3D12_INTERNAL_CreateRayQueryBuffer(renderer, bytes, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_FLAG_NONE, false);
        }
        if (!page || !grown || !page->postbuild || !page->readback) {
            if (page) {
                D3D12_INTERNAL_DestroyBuffer(page->postbuild);
                D3D12_INTERNAL_DestroyBuffer(page->readback);
                SDL_free(page);
            }
            SDL_UnlockMutex(rayQuery->poolLock);
            return false;
        }
        rayQuery->compactPages[rayQuery->compactPageCount] = page;
        rayQuery->compactPageCount += 1;
    }
    Uint32 slot = 0;
    while (page->taken[slot]) {
        slot += 1;
    }
    page->taken[slot] = true;
    page->used += 1;
    SDL_UnlockMutex(rayQuery->poolLock);

    D3D12_RANGE range;
    range.Begin = 0;
    range.End = 0;
    void *mapped = NULL;
    if (SUCCEEDED(ID3D12Resource_Map(page->readback->handle, 0, &range, &mapped)) && mapped) {
        SDL_memset((Uint8 *)mapped + slot * sizeof(UINT64), 0, sizeof(UINT64));
        ID3D12Resource_Unmap(page->readback->handle, 0, &range);
    }
    structure->compactPage = page;
    structure->compactSlot = slot;
    return true;
}

static void D3D12_INTERNAL_ReturnCompactSlot(D3D12Renderer *renderer, D3D12AccelerationStructure *structure)
{
    if (!structure->compactPage) {
        return;
    }
    SDL_LockMutex(renderer->rayQuery.poolLock);
    structure->compactPage->taken[structure->compactSlot] = false;
    structure->compactPage->used -= 1;
    SDL_UnlockMutex(renderer->rayQuery.poolLock);
    structure->compactPage = NULL;
}

static ID3D12GraphicsCommandList4 *D3D12_INTERNAL_CommandList4(D3D12CommandBuffer *commandBuffer)
{
    ID3D12GraphicsCommandList4 *list4 = NULL;
    if (FAILED(ID3D12GraphicsCommandList_QueryInterface(commandBuffer->graphicsCommandList, D3D_GUID(D3D_IID_ID3D12GraphicsCommandList4), (void **)&list4))) {
        return NULL;
    }
    return list4;
}

static D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS D3D12_INTERNAL_BuildFlags(SDL_GPUAccelerationStructureFlags flags)
{
    // SDL's flags have the same bits as Direct3D 12's.
    return (D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS)(flags & 0xF);
}

static void D3D12_INTERNAL_FillGeometry(D3D12CommandBuffer *commandBuffer, const SDL_GPUAccelerationStructureTriangles *triangles, D3D12_RAYTRACING_GEOMETRY_DESC *desc)
{
    SDL_zerop(desc);
    desc->Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
    desc->Flags = (triangles->flags & SDL_GPU_GEOMETRYFLAG_OPAQUE) ? D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE : D3D12_RAYTRACING_GEOMETRY_FLAG_NONE;

    D3D12Buffer *vertices = ((D3D12BufferContainer *)triangles->vertex_buffer)->activeBuffer;
    D3D12_INTERNAL_TrackBuffer(commandBuffer, vertices);
    desc->Triangles.VertexBuffer.StartAddress = vertices->virtualAddress + triangles->vertex_offset;
    desc->Triangles.VertexBuffer.StrideInBytes = triangles->vertex_stride;
    desc->Triangles.VertexCount = triangles->vertex_count;
    desc->Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;

    if (triangles->index_buffer != NULL) {
        D3D12Buffer *indices = ((D3D12BufferContainer *)triangles->index_buffer)->activeBuffer;
        D3D12_INTERNAL_TrackBuffer(commandBuffer, indices);
        desc->Triangles.IndexBuffer = indices->virtualAddress + triangles->index_offset;
        desc->Triangles.IndexCount = triangles->index_count;
        desc->Triangles.IndexFormat = triangles->index_size == SDL_GPU_INDEXELEMENTSIZE_16BIT ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
    } else {
        desc->Triangles.IndexFormat = DXGI_FORMAT_UNKNOWN;
    }
}

// The largest sizes a structure of these counts can need, indexed or not.
static bool D3D12_INTERNAL_PrebuildInfo(D3D12Renderer *renderer, const SDL_GPUAccelerationStructureCreateInfo *createinfo, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO *info)
{
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs;
    SDL_zero(inputs);
    SDL_zerop(info);
    inputs.Flags = D3D12_INTERNAL_BuildFlags(createinfo->flags);
    inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;

    if (createinfo->type == SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL) {
        inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
        inputs.NumDescs = createinfo->max_instances;
        ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(renderer->rayQuery.device5, &inputs, info);
        return info->ResultDataMaxSizeInBytes > 0;
    }

    D3D12_RAYTRACING_GEOMETRY_DESC *descs = (D3D12_RAYTRACING_GEOMETRY_DESC *)SDL_calloc(createinfo->max_geometries, sizeof(D3D12_RAYTRACING_GEOMETRY_DESC));
    if (!descs) {
        return false;
    }
    inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    inputs.NumDescs = createinfo->max_geometries;
    inputs.pGeometryDescs = descs;
    for (int indexed = 0; indexed < 2; indexed += 1) {
        for (Uint32 i = 0; i < createinfo->max_geometries; i += 1) {
            descs[i].Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
            descs[i].Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
            descs[i].Triangles.VertexCount = createinfo->max_primitive_counts[i] * 3;
            descs[i].Triangles.VertexBuffer.StrideInBytes = 12;
            descs[i].Triangles.IndexFormat = indexed ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_UNKNOWN;
            descs[i].Triangles.IndexCount = indexed ? createinfo->max_primitive_counts[i] * 3 : 0;
        }
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO pass;
        SDL_zero(pass);
        ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(renderer->rayQuery.device5, &inputs, &pass);
        info->ResultDataMaxSizeInBytes = SDL_max(info->ResultDataMaxSizeInBytes, pass.ResultDataMaxSizeInBytes);
        info->ScratchDataSizeInBytes = SDL_max(info->ScratchDataSizeInBytes, pass.ScratchDataSizeInBytes);
        info->UpdateScratchDataSizeInBytes = SDL_max(info->UpdateScratchDataSizeInBytes, pass.UpdateScratchDataSizeInBytes);
    }
    SDL_free(descs);
    return info->ResultDataMaxSizeInBytes > 0;
}

static void D3D12_ReleaseAccelerationStructure(SDL_GPURenderer *driverData, SDL_GPUAccelerationStructure *accelerationStructure)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    D3D12AccelerationStructure *structure = (D3D12AccelerationStructure *)accelerationStructure;
    if (structure->arena) {
        D3D12_INTERNAL_ReleasePlacedStructure(renderer, structure);
    } else if (structure->buffer) {
        D3D12_INTERNAL_ReleaseBuffer(renderer, structure->buffer);
    }
    D3D12_INTERNAL_ReturnCompactSlot(renderer, structure);
    SDL_GPU_FreeAccelerationStructureHeader(&structure->header);
    SDL_free(structure);
}

static SDL_GPUAccelerationStructure *D3D12_CreateAccelerationStructure(SDL_GPURenderer *driverData, const SDL_GPUAccelerationStructureCreateInfo *createinfo)
{
    D3D12Renderer *renderer = (D3D12Renderer *)driverData;
    D3D12AccelerationStructure *structure = (D3D12AccelerationStructure *)SDL_calloc(1, sizeof(D3D12AccelerationStructure));
    if (!structure) {
        return NULL;
    }
    if (!SDL_GPU_InitAccelerationStructureHeader(&structure->header, createinfo)) {
        SDL_free(structure);
        return NULL;
    }

    UINT64 size = (UINT64)SDL_GetNumberProperty(createinfo->props, SDL_PROP_GPU_ACCELERATIONSTRUCTURE_CREATE_SIZE_NUMBER, 0);
    if (size == 0) {
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info;
        if (!D3D12_INTERNAL_PrebuildInfo(renderer, createinfo, &info)) {
            D3D12_ReleaseAccelerationStructure(driverData, (SDL_GPUAccelerationStructure *)structure);
            SDL_SetError("Could not size an acceleration structure");
            return NULL;
        }
        size = info.ResultDataMaxSizeInBytes;
        structure->scratchSize = info.ScratchDataSizeInBytes;
        structure->updateScratchSize = info.UpdateScratchDataSizeInBytes;
    }
    size = (size + D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT - 1) & ~(UINT64)(D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT - 1);

    if (!D3D12_INTERNAL_PlaceStructure(renderer, structure, size)) {
        D3D12_ReleaseAccelerationStructure(driverData, (SDL_GPUAccelerationStructure *)structure);
        return NULL;
    }

    if (createinfo->type == SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL) {
        if (!D3D12_INTERNAL_AssignStagingDescriptorHandle(renderer, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, &structure->buffer->srvDescriptor)) {
            D3D12_ReleaseAccelerationStructure(driverData, (SDL_GPUAccelerationStructure *)structure);
            return NULL;
        }
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
        SDL_zero(srvDesc);
        srvDesc.Format = DXGI_FORMAT_UNKNOWN;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.RaytracingAccelerationStructure.Location = structure->buffer->virtualAddress;
        ID3D12Device_CreateShaderResourceView(renderer->device, NULL, &srvDesc, structure->buffer->srvDescriptor.cpuHandle);
    }

    if (createinfo->flags & SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION) {
        if (!D3D12_INTERNAL_TakeCompactSlot(renderer, structure)) {
            D3D12_ReleaseAccelerationStructure(driverData, (SDL_GPUAccelerationStructure *)structure);
            return NULL;
        }
    }

    return (SDL_GPUAccelerationStructure *)structure;
}

static void D3D12_BeginAccelerationStructurePass(SDL_GPUCommandBuffer *commandBuffer)
{
    // Builds record straight onto the command list; there is no encoder to open.
    (void)commandBuffer;
}

static void D3D12_EndAccelerationStructurePass(SDL_GPUCommandBuffer *commandBuffer)
{
    (void)commandBuffer;
}

static void D3D12_INTERNAL_StructureBarrier(D3D12CommandBuffer *commandBuffer)
{
    D3D12_RESOURCE_BARRIER barrier;
    SDL_zero(barrier);
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    barrier.UAV.pResource = NULL;
    ID3D12GraphicsCommandList_ResourceBarrier(commandBuffer->graphicsCommandList, 1, &barrier);
}

// Builds a structure from its inputs and, when it may be compacted, copies its compacted size back for the CPU.
static void D3D12_INTERNAL_Build(D3D12CommandBuffer *commandBuffer, D3D12AccelerationStructure *structure, D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS *inputs, bool update)
{
    ID3D12GraphicsCommandList4 *list4 = D3D12_INTERNAL_CommandList4(commandBuffer);
    if (!list4) {
        SDL_SetError("The command list has no ray tracing interface");
        return;
    }

    UINT64 scratchSize = update ? structure->updateScratchSize : structure->scratchSize;
    D3D12Buffer *scratch = D3D12_INTERNAL_Scratch(commandBuffer, SDL_max(scratchSize, 256));
    if (!scratch) {
        ID3D12GraphicsCommandList4_Release(list4);
        return;
    }
    D3D12_INTERNAL_TrackBuffer(commandBuffer, structure->buffer);

    inputs->Flags = D3D12_INTERNAL_BuildFlags(structure->header.flags);
    if (update) {
        inputs->Flags |= D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE;
    }

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC desc;
    SDL_zero(desc);
    desc.DestAccelerationStructureData = structure->buffer->virtualAddress;
    desc.Inputs = *inputs;
    desc.SourceAccelerationStructureData = update ? structure->buffer->virtualAddress : 0;
    desc.ScratchAccelerationStructureData = scratch->virtualAddress;

    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC postbuild;
    SDL_zero(postbuild);
    UINT numPostbuild = 0;
    D3D12RayQueryCompactPage *page = update ? NULL : structure->compactPage;
    const UINT64 slotOffset = structure->compactSlot * sizeof(UINT64);
    if (page) {
        D3D12_INTERNAL_TrackBuffer(commandBuffer, page->postbuild);
        D3D12_INTERNAL_TrackBuffer(commandBuffer, page->readback);
        postbuild.DestBuffer = page->postbuild->virtualAddress + slotOffset;
        postbuild.InfoType = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_COMPACTED_SIZE;
        numPostbuild = 1;
    }

    ID3D12GraphicsCommandList4_BuildRaytracingAccelerationStructure(list4, &desc, numPostbuild, numPostbuild ? &postbuild : NULL);
    ID3D12GraphicsCommandList4_Release(list4);
    D3D12_INTERNAL_StructureBarrier(commandBuffer);

    if (page) {
        D3D12_INTERNAL_ResourceBarrier(commandBuffer, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE, page->postbuild->handle, 0, false);
        ID3D12GraphicsCommandList_CopyBufferRegion(commandBuffer->graphicsCommandList, page->readback->handle, slotOffset, page->postbuild->handle, slotOffset, sizeof(UINT64));
        D3D12_INTERNAL_ResourceBarrier(commandBuffer, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, page->postbuild->handle, 0, false);
    }
}

static void D3D12_BuildBottomLevelAccelerationStructure(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUAccelerationStructure *accelerationStructure, const SDL_GPUAccelerationStructureTriangles *geometries, Uint32 numGeometries, bool update)
{
    D3D12CommandBuffer *d3d12CommandBuffer = (D3D12CommandBuffer *)commandBuffer;
    D3D12AccelerationStructure *structure = (D3D12AccelerationStructure *)accelerationStructure;

    D3D12_RAYTRACING_GEOMETRY_DESC *descs = (D3D12_RAYTRACING_GEOMETRY_DESC *)SDL_malloc(numGeometries * sizeof(D3D12_RAYTRACING_GEOMETRY_DESC));
    if (!descs) {
        return;
    }
    for (Uint32 i = 0; i < numGeometries; i += 1) {
        D3D12_INTERNAL_FillGeometry(d3d12CommandBuffer, &geometries[i], &descs[i]);
    }

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs;
    SDL_zero(inputs);
    inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    inputs.NumDescs = numGeometries;
    inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
    inputs.pGeometryDescs = descs;
    D3D12_INTERNAL_Build(d3d12CommandBuffer, structure, &inputs, update);
    SDL_free(descs);
}

static void D3D12_BuildTopLevelAccelerationStructure(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUAccelerationStructure *accelerationStructure, const SDL_GPUAccelerationStructureInstance *instances, Uint32 numInstances, bool update)
{
    D3D12CommandBuffer *d3d12CommandBuffer = (D3D12CommandBuffer *)commandBuffer;
    D3D12AccelerationStructure *structure = (D3D12AccelerationStructure *)accelerationStructure;

    D3D12Buffer *upload = NULL;
    if (numInstances > 0) {
        D3D12RayQueryRenderer *pools = &d3d12CommandBuffer->renderer->rayQuery;
        UINT64 pooledSize = 0;
        upload = D3D12_INTERNAL_AcquirePooledBuffer(d3d12CommandBuffer, &pools->uploadPool, &pools->uploadPoolCount, &pools->uploadPoolCapacity, (UINT64)numInstances * sizeof(D3D12_RAYTRACING_INSTANCE_DESC), true, &pooledSize);
        if (!upload) {
            return;
        }
        D3D12_RAYTRACING_INSTANCE_DESC *descs = (D3D12_RAYTRACING_INSTANCE_DESC *)upload->mapPointer;
        for (Uint32 i = 0; i < numInstances; i += 1) {
            const SDL_GPUAccelerationStructureInstance *instance = &instances[i];
            D3D12AccelerationStructure *bottom = (D3D12AccelerationStructure *)instance->bottom_level;
            SDL_memcpy(descs[i].Transform, instance->transform, sizeof(descs[i].Transform));
            descs[i].InstanceID = instance->instance_id & 0xFFFFFF;
            descs[i].InstanceMask = instance->mask;
            descs[i].InstanceContributionToHitGroupIndex = 0;
            descs[i].Flags = instance->flags & 0xF; // the same bits as D3D12_RAYTRACING_INSTANCE_FLAGS
            descs[i].AccelerationStructure = bottom->buffer->virtualAddress;
            D3D12_INTERNAL_TrackBuffer(d3d12CommandBuffer, bottom->buffer);
        }
    }

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs;
    SDL_zero(inputs);
    inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
    inputs.NumDescs = numInstances;
    inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
    inputs.InstanceDescs = upload ? upload->virtualAddress : 0;
    D3D12_INTERNAL_Build(d3d12CommandBuffer, structure, &inputs, update);
}

static void D3D12_CompactAccelerationStructure(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUAccelerationStructure *source, SDL_GPUAccelerationStructure *destination)
{
    D3D12CommandBuffer *d3d12CommandBuffer = (D3D12CommandBuffer *)commandBuffer;
    D3D12AccelerationStructure *from = (D3D12AccelerationStructure *)source;
    D3D12AccelerationStructure *to = (D3D12AccelerationStructure *)destination;
    ID3D12GraphicsCommandList4 *list4 = D3D12_INTERNAL_CommandList4(d3d12CommandBuffer);
    if (!list4) {
        SDL_SetError("The command list has no ray tracing interface");
        return;
    }
    D3D12_INTERNAL_TrackBuffer(d3d12CommandBuffer, from->buffer);
    D3D12_INTERNAL_TrackBuffer(d3d12CommandBuffer, to->buffer);
    ID3D12GraphicsCommandList4_CopyRaytracingAccelerationStructure(list4, to->buffer->virtualAddress, from->buffer->virtualAddress, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT);
    ID3D12GraphicsCommandList4_Release(list4);
    D3D12_INTERNAL_StructureBarrier(d3d12CommandBuffer);
}

static bool D3D12_GetAccelerationStructureCompactedSize(SDL_GPURenderer *driverData, SDL_GPUAccelerationStructure *accelerationStructure, Uint64 *size)
{
    (void)driverData;
    D3D12AccelerationStructure *structure = (D3D12AccelerationStructure *)accelerationStructure;
    if (!structure->compactPage || !structure->header.built) {
        return false;
    }
    D3D12_RANGE range;
    range.Begin = structure->compactSlot * sizeof(UINT64);
    range.End = range.Begin + sizeof(UINT64);
    void *mapped = NULL;
    if (FAILED(ID3D12Resource_Map(structure->compactPage->readback->handle, 0, &range, &mapped)) || !mapped) {
        return false;
    }
    SDL_memcpy(size, (Uint8 *)mapped + range.Begin, sizeof(UINT64));
    range.Begin = 0;
    range.End = 0;
    ID3D12Resource_Unmap(structure->compactPage->readback->handle, 0, &range);
    return *size > 0;
}

static void D3D12_INTERNAL_BindAccelerationStructures(D3D12CommandBuffer *commandBuffer, D3D12_CPU_DESCRIPTOR_HANDLE *handles, Uint32 firstSlot, SDL_GPUAccelerationStructure *const *structures, Uint32 numStructures)
{
    for (Uint32 i = 0; i < numStructures; i += 1) {
        D3D12AccelerationStructure *structure = (D3D12AccelerationStructure *)structures[i];
        D3D12_INTERNAL_TrackBuffer(commandBuffer, structure->buffer);
        handles[firstSlot + i] = structure->buffer->srvDescriptor.cpuHandle;
    }
}

static void D3D12_BindComputeAccelerationStructures(SDL_GPUCommandBuffer *commandBuffer, Uint32 firstSlot, SDL_GPUAccelerationStructure *const *structures, Uint32 numStructures)
{
    D3D12CommandBuffer *d3d12CommandBuffer = (D3D12CommandBuffer *)commandBuffer;
    D3D12_INTERNAL_BindAccelerationStructures(d3d12CommandBuffer, d3d12CommandBuffer->rayQuery.computeHandles, firstSlot, structures, numStructures);
    d3d12CommandBuffer->rayQuery.needComputeBind = true;
}

static void D3D12_BindFragmentAccelerationStructures(SDL_GPUCommandBuffer *commandBuffer, Uint32 firstSlot, SDL_GPUAccelerationStructure *const *structures, Uint32 numStructures)
{
    D3D12CommandBuffer *d3d12CommandBuffer = (D3D12CommandBuffer *)commandBuffer;
    D3D12_INTERNAL_BindAccelerationStructures(d3d12CommandBuffer, d3d12CommandBuffer->rayQuery.fragmentHandles, firstSlot, structures, numStructures);
    d3d12CommandBuffer->rayQuery.needFragmentBind = true;
}

/* Done once as the device is made, so the first frame that builds structures does not pay for it: the driver's first
 * size query (which loads its ray tracing code) and the first arena. */
static void D3D12_INTERNAL_WarmRayQueries(D3D12Renderer *renderer)
{
    Uint32 triangles = 1;
    SDL_GPUAccelerationStructureCreateInfo createinfo;
    SDL_zero(createinfo);
    createinfo.type = SDL_GPU_ACCELERATIONSTRUCTURETYPE_BOTTOM_LEVEL;
    createinfo.max_geometries = 1;
    createinfo.max_primitive_counts = &triangles;
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info;
    D3D12_INTERNAL_PrebuildInfo(renderer, &createinfo, &info);
    createinfo.type = SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL;
    createinfo.max_instances = 1;
    D3D12_INTERNAL_PrebuildInfo(renderer, &createinfo, &info);

    D3D12AccelerationStructure placed;
    SDL_zero(placed);
    if (D3D12_INTERNAL_PlaceStructure(renderer, &placed, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT)) {
        SDL_SetAtomicInt(&placed.buffer->referenceCount, 0);
        D3D12_INTERNAL_ReleasePlacedStructure(renderer, &placed);
    }
}

// Hooks

static void D3D12_INTERNAL_InitRayQueries(D3D12Renderer *renderer, SDL_PropertiesID createProps)
{
    SDL_zero(renderer->rayQuery);
    renderer->rayQuery.poolLock = SDL_CreateMutex();
    if (SDL_GetBooleanProperty(createProps, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_RAY_QUERY_BOOLEAN, false)) {
        D3D12_FEATURE_DATA_D3D12_OPTIONS5 options5;
        SDL_zero(options5);
        HRESULT res = ID3D12Device_CheckFeatureSupport(renderer->device, D3D12_FEATURE_D3D12_OPTIONS5, &options5, sizeof(options5));
        if (SUCCEEDED(res) && options5.RaytracingTier >= D3D12_RAYTRACING_TIER_1_1) {
            res = ID3D12Device_QueryInterface(renderer->device, D3D_GUID(D3D_IID_ID3D12Device5), (void **)&renderer->rayQuery.device5);
            renderer->rayQuery.enabled = SUCCEEDED(res) && renderer->rayQuery.device5 != NULL;
        }
        if (!renderer->rayQuery.enabled) {
            SDL_LogInfo(SDL_LOG_CATEGORY_GPU, "SDL GPU D3D12: ray queries were asked for but the device has no ray tracing tier 1.1");
        } else {
            D3D12_INTERNAL_WarmRayQueries(renderer);
        }
    }
    SDL_SetBooleanProperty(renderer->props, SDL_PROP_GPU_DEVICE_RAY_QUERY_BOOLEAN, renderer->rayQuery.enabled);
}

static void D3D12_INTERNAL_AssignRayQueryDriver(SDL_GPUDevice *device, D3D12Renderer *renderer)
{
    if (!renderer->rayQuery.enabled) {
        return;
    }
    device->CreateAccelerationStructure = D3D12_CreateAccelerationStructure;
    device->ReleaseAccelerationStructure = D3D12_ReleaseAccelerationStructure;
    device->BeginAccelerationStructurePass = D3D12_BeginAccelerationStructurePass;
    device->BuildBottomLevelAccelerationStructure = D3D12_BuildBottomLevelAccelerationStructure;
    device->BuildTopLevelAccelerationStructure = D3D12_BuildTopLevelAccelerationStructure;
    device->CompactAccelerationStructure = D3D12_CompactAccelerationStructure;
    device->EndAccelerationStructurePass = D3D12_EndAccelerationStructurePass;
    device->GetAccelerationStructureCompactedSize = D3D12_GetAccelerationStructureCompactedSize;
    device->BindComputeAccelerationStructures = D3D12_BindComputeAccelerationStructures;
    device->BindFragmentAccelerationStructures = D3D12_BindFragmentAccelerationStructures;
}

static void D3D12_INTERNAL_DestroyRayQueries(D3D12Renderer *renderer)
{
    // The device is idle by now: the pools go straight away.
    D3D12RayQueryRenderer *rayQuery = &renderer->rayQuery;
    for (Uint32 i = 0; i < rayQuery->scratchPoolCount; i += 1) {
        D3D12_INTERNAL_DestroyBuffer(rayQuery->scratchPool[i].buffer);
    }
    for (Uint32 i = 0; i < rayQuery->uploadPoolCount; i += 1) {
        D3D12_INTERNAL_DestroyBuffer(rayQuery->uploadPool[i].buffer);
    }
    for (Uint32 i = 0; i < rayQuery->pendingRangeCount; i += 1) {
        D3D12_INTERNAL_DestroyBuffer(rayQuery->pendingRanges[i].standIn);
    }
    for (Uint32 i = 0; i < rayQuery->arenaCount; i += 1) {
        D3D12_INTERNAL_DestroyBuffer(rayQuery->arenas[i]->buffer);
        SDL_free(rayQuery->arenas[i]->free);
        SDL_free(rayQuery->arenas[i]);
    }
    SDL_free(rayQuery->pendingRanges);
    SDL_free(rayQuery->arenas);
    rayQuery->pendingRanges = NULL;
    rayQuery->arenas = NULL;
    rayQuery->pendingRangeCount = rayQuery->pendingRangeCapacity = rayQuery->arenaCount = 0;
    for (Uint32 i = 0; i < rayQuery->compactPageCount; i += 1) {
        D3D12_INTERNAL_DestroyBuffer(rayQuery->compactPages[i]->postbuild);
        D3D12_INTERNAL_DestroyBuffer(rayQuery->compactPages[i]->readback);
        SDL_free(rayQuery->compactPages[i]);
    }
    SDL_free(rayQuery->scratchPool);
    SDL_free(rayQuery->uploadPool);
    SDL_free(rayQuery->compactPages);
    rayQuery->scratchPool = NULL;
    rayQuery->uploadPool = NULL;
    rayQuery->compactPages = NULL;
    rayQuery->scratchPoolCount = rayQuery->uploadPoolCount = rayQuery->compactPageCount = 0;
    rayQuery->scratchPoolCapacity = rayQuery->uploadPoolCapacity = 0;
    if (rayQuery->poolLock) {
        SDL_DestroyMutex(rayQuery->poolLock);
        rayQuery->poolLock = NULL;
    }
    if (renderer->rayQuery.device5) {
        ID3D12Device5_Release(renderer->rayQuery.device5);
        renderer->rayQuery.device5 = NULL;
    }
    renderer->rayQuery.enabled = false;
}

static void D3D12_INTERNAL_AddAccelerationStructureRange(Uint32 count, Uint32 baseRegister, Uint32 space, D3D12_SHADER_VISIBILITY visibility, D3D12_ROOT_PARAMETER *rootParameters, D3D12_DESCRIPTOR_RANGE *descriptorRanges, Uint32 *parameterCount, Uint32 *rangeCount, Sint32 *rootIndex, Uint32 *countOut)
{
    *rootIndex = -1;
    *countOut = count;
    if (count == 0) {
        return;
    }
    D3D12_DESCRIPTOR_RANGE *range = &descriptorRanges[*rangeCount];
    range->RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range->NumDescriptors = count;
    range->BaseShaderRegister = baseRegister;
    range->RegisterSpace = space;
    range->OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER *parameter = &rootParameters[*parameterCount];
    SDL_zerop(parameter);
    parameter->ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameter->DescriptorTable.NumDescriptorRanges = 1;
    parameter->DescriptorTable.pDescriptorRanges = range;
    parameter->ShaderVisibility = visibility;
    *rootIndex = (Sint32)*parameterCount;
    *rangeCount += 1;
    *parameterCount += 1;
}

static void D3D12_INTERNAL_AddComputeAccelerationStructureRange(const SDL_GPUComputePipelineCreateInfo *createInfo, D3D12_ROOT_PARAMETER *rootParameters, D3D12_DESCRIPTOR_RANGE *descriptorRanges, Uint32 *parameterCount, Uint32 *rangeCount, Sint32 *rootIndex, Uint32 *count)
{
    // After the read only storage buffers, t registers in space0.
    const Uint32 structures = (Uint32)SDL_GetNumberProperty(createInfo->props, SDL_PROP_GPU_COMPUTEPIPELINE_CREATE_NUM_ACCELERATION_STRUCTURES_NUMBER, 0);
    const Uint32 baseRegister = createInfo->num_samplers + createInfo->num_readonly_storage_textures + createInfo->num_readonly_storage_buffers;
    D3D12_INTERNAL_AddAccelerationStructureRange(structures, baseRegister, 0, D3D12_SHADER_VISIBILITY_ALL, rootParameters, descriptorRanges, parameterCount, rangeCount, rootIndex, count);
}

static void D3D12_INTERNAL_AddFragmentAccelerationStructureRange(D3D12Shader *fragmentShader, D3D12_ROOT_PARAMETER *rootParameters, D3D12_DESCRIPTOR_RANGE *descriptorRanges, Uint32 *parameterCount, Uint32 *rangeCount, Sint32 *rootIndex, Uint32 *count)
{
    // After the fragment stage's storage buffers, t registers in space2.
    const Uint32 baseRegister = fragmentShader->num_samplers + fragmentShader->numStorageTextures + fragmentShader->numStorageBuffers;
    D3D12_INTERNAL_AddAccelerationStructureRange(fragmentShader->numAccelerationStructures, baseRegister, 2, D3D12_SHADER_VISIBILITY_PIXEL, rootParameters, descriptorRanges, parameterCount, rangeCount, rootIndex, count);
}

static void D3D12_INTERNAL_BindComputeAccelerationStructureTable(D3D12CommandBuffer *commandBuffer)
{
    D3D12ComputeRootSignature *rootSignature = commandBuffer->currentComputePipeline->rootSignature;
    if (!commandBuffer->rayQuery.needComputeBind) {
        return;
    }
    if (rootSignature->numAccelerationStructures > 0) {
        D3D12_GPU_DESCRIPTOR_HANDLE gpuDescriptorHandle;
        D3D12_INTERNAL_WriteGPUDescriptors(commandBuffer, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, commandBuffer->rayQuery.computeHandles, rootSignature->numAccelerationStructures, &gpuDescriptorHandle);
        ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(commandBuffer->graphicsCommandList, rootSignature->accelerationStructureRootIndex, gpuDescriptorHandle);
    }
    commandBuffer->rayQuery.needComputeBind = false;
}

static void D3D12_INTERNAL_BindFragmentAccelerationStructureTable(D3D12CommandBuffer *commandBuffer)
{
    D3D12GraphicsRootSignature *rootSignature = commandBuffer->currentGraphicsPipeline->rootSignature;
    if (!commandBuffer->rayQuery.needFragmentBind) {
        return;
    }
    if (rootSignature->numFragmentAccelerationStructures > 0) {
        D3D12_GPU_DESCRIPTOR_HANDLE gpuDescriptorHandle;
        D3D12_INTERNAL_WriteGPUDescriptors(commandBuffer, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, commandBuffer->rayQuery.fragmentHandles, rootSignature->numFragmentAccelerationStructures, &gpuDescriptorHandle);
        ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(commandBuffer->graphicsCommandList, rootSignature->fragmentAccelerationStructureRootIndex, gpuDescriptorHandle);
    }
    commandBuffer->rayQuery.needFragmentBind = false;
}
