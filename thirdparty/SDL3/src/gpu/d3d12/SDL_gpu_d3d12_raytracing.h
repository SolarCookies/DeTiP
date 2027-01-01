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

/* DeTiP local change (local_changes.patch): ray queries for the Direct3D 12 driver (SDL_gpu.h). The types the driver's
 * structures hold and the functions its marked hooks call; the code is in SDL_gpu_d3d12_raytracing.inc. Included by
 * SDL_gpu_d3d12.c after its structure typedefs, never on its own. */

#ifndef SDL_GPU_D3D12_RAYTRACING_H
#define SDL_GPU_D3D12_RAYTRACING_H

static const IID D3D_IID_ID3D12Device5 = { 0x8b4f173b, 0x2fea, 0x4b80, { 0x8f, 0x58, 0x43, 0x07, 0x19, 0x1a, 0xb9, 0x5d } };
static const IID D3D_IID_ID3D12GraphicsCommandList4 = { 0x8754318e, 0xd3a9, 0x4541, { 0x98, 0xcf, 0x64, 0x5b, 0x50, 0xdc, 0x48, 0x74 } };

// A buffer the renderer keeps for builds (scratch memory or instance uploads), free for another command buffer once no
// command buffer in flight uses it (its reference count is 0).
typedef struct D3D12RayQueryPooledBuffer
{
    D3D12Buffer *buffer;
    UINT64 size;
} D3D12RayQueryPooledBuffer;

// The compacted sizes builds write: a default heap buffer the builds write into, one 8 byte slot a compactable
// structure, and the readback buffer each slot is copied into for the CPU.
#define D3D12_RAY_QUERY_COMPACT_SLOTS 256
typedef struct D3D12RayQueryCompactPage
{
    D3D12Buffer *postbuild;
    D3D12Buffer *readback;
    Uint32 used;
    bool taken[D3D12_RAY_QUERY_COMPACT_SLOTS];
} D3D12RayQueryCompactPage;

// A large buffer in the acceleration structure state that structures are placed in (256 byte aligned ranges), so making
// a structure makes no committed resource of its own. Its free ranges are kept in order of offset.
typedef struct D3D12RayQueryRange
{
    UINT64 offset;
    UINT64 size;
} D3D12RayQueryRange;

typedef struct D3D12RayQueryArena
{
    D3D12Buffer *buffer;
    UINT64 size;
    D3D12RayQueryRange *free;
    Uint32 freeCount;
    Uint32 freeCapacity;
} D3D12RayQueryArena;

// A released structure's range, given back once no command buffer in flight uses the structure (its stand in buffer's
// reference count is 0).
typedef struct D3D12RayQueryPendingRange
{
    D3D12RayQueryArena *arena;
    D3D12RayQueryRange range;
    D3D12Buffer *standIn;
} D3D12RayQueryPendingRange;

// The renderer's part: the device's ray tracing interface, held only while ray queries are on, and the pools that keep
// structures and builds from making committed resources of their own (the structures' arenas, scratch memory, instance
// uploads, compacted size slots).
typedef struct D3D12RayQueryRenderer
{
    ID3D12Device5 *device5;
    bool enabled;

    SDL_Mutex *poolLock;
    D3D12RayQueryPooledBuffer *scratchPool;
    Uint32 scratchPoolCount;
    Uint32 scratchPoolCapacity;
    D3D12RayQueryPooledBuffer *uploadPool;
    Uint32 uploadPoolCount;
    Uint32 uploadPoolCapacity;
    D3D12RayQueryCompactPage **compactPages;
    Uint32 compactPageCount;
    D3D12RayQueryArena **arenas;
    Uint32 arenaCount;
    D3D12RayQueryPendingRange *pendingRanges;
    Uint32 pendingRangeCount;
    Uint32 pendingRangeCapacity;
} D3D12RayQueryRenderer;

// A command buffer's part: the acceleration structures bound to each stage, written into the GPU heap at the next
// dispatch or draw, and the scratch memory its builds use. Zeroed when the command buffer is acquired.
typedef struct D3D12RayQueryCommandBuffer
{
    D3D12_CPU_DESCRIPTOR_HANDLE computeHandles[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE];
    D3D12_CPU_DESCRIPTOR_HANDLE fragmentHandles[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE];
    bool needComputeBind;
    bool needFragmentBind;
    D3D12Buffer *scratch; // the pooled scratch buffer this command buffer's builds share (a barrier follows each build)
    UINT64 scratchSize;
} D3D12RayQueryCommandBuffer;

static void D3D12_INTERNAL_InitRayQueries(D3D12Renderer *renderer, SDL_PropertiesID createProps);
static void D3D12_INTERNAL_AssignRayQueryDriver(SDL_GPUDevice *device, D3D12Renderer *renderer);
static void D3D12_INTERNAL_DestroyRayQueries(D3D12Renderer *renderer);
static void D3D12_INTERNAL_AddComputeAccelerationStructureRange(const SDL_GPUComputePipelineCreateInfo *createInfo, D3D12_ROOT_PARAMETER *rootParameters, D3D12_DESCRIPTOR_RANGE *descriptorRanges, Uint32 *parameterCount, Uint32 *rangeCount, Sint32 *rootIndex, Uint32 *count);
static void D3D12_INTERNAL_AddFragmentAccelerationStructureRange(D3D12Shader *fragmentShader, D3D12_ROOT_PARAMETER *rootParameters, D3D12_DESCRIPTOR_RANGE *descriptorRanges, Uint32 *parameterCount, Uint32 *rangeCount, Sint32 *rootIndex, Uint32 *count);
static void D3D12_INTERNAL_BindComputeAccelerationStructureTable(D3D12CommandBuffer *commandBuffer);
static void D3D12_INTERNAL_BindFragmentAccelerationStructureTable(D3D12CommandBuffer *commandBuffer);

#endif // SDL_GPU_D3D12_RAYTRACING_H
