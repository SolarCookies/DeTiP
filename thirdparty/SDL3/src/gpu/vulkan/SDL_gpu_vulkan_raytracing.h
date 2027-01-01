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

/* DeTiP local change (local_changes.patch): ray queries for the Vulkan driver (SDL_gpu.h). The types the driver's
 * structures hold and the functions its marked hooks call; the code is in SDL_gpu_vulkan_raytracing.inc. Included by
 * SDL_gpu_vulkan.c after its structure typedefs, never on its own. */

#ifndef SDL_GPU_VULKAN_RAYTRACING_H
#define SDL_GPU_VULKAN_RAYTRACING_H

// A buffer usage mode beside the driver's own (VULKAN_BUFFER_USAGE_MODE_*): read by an acceleration structure build.
#define VULKAN_BUFFER_USAGE_MODE_ACCELERATION_STRUCTURE_BUILD_INPUT (1u << 8)

typedef struct VulkanAccelerationStructure VulkanAccelerationStructure;
struct VulkanFeatures;

// The renderer's part: whether ray queries were asked for and are on, the entry points of the extensions, the
// structures released but maybe still in flight, and what device creation needs kept alive until vkCreateDevice.
typedef struct VulkanRayQueryRenderer
{
    bool requested;
    bool willEnable;
    bool enabled;

    PFN_vkCreateAccelerationStructureKHR vkCreateAccelerationStructureKHR;
    PFN_vkDestroyAccelerationStructureKHR vkDestroyAccelerationStructureKHR;
    PFN_vkGetAccelerationStructureBuildSizesKHR vkGetAccelerationStructureBuildSizesKHR;
    PFN_vkGetAccelerationStructureDeviceAddressKHR vkGetAccelerationStructureDeviceAddressKHR;
    PFN_vkCmdBuildAccelerationStructuresKHR vkCmdBuildAccelerationStructuresKHR;
    PFN_vkCmdCopyAccelerationStructureKHR vkCmdCopyAccelerationStructureKHR;
    PFN_vkCmdWriteAccelerationStructuresPropertiesKHR vkCmdWriteAccelerationStructuresPropertiesKHR;
    PFN_vkGetBufferDeviceAddress vkGetBufferDeviceAddress;

    VulkanAccelerationStructure **pendingDestroys;
    Uint32 pendingDestroyCount;
    Uint32 pendingDestroyCapacity;

    // Buffers kept for builds (scratch memory, instance uploads), free for another command buffer once no command buffer
    // in flight uses them (their reference count is 0), so a build allocates nothing of its own.
    SDL_Mutex *poolLock;
    VulkanBuffer **scratchPool;
    Uint32 scratchPoolCount;
    Uint32 scratchPoolCapacity;
    VulkanBuffer **uploadPool;
    Uint32 uploadPoolCount;
    Uint32 uploadPoolCapacity;

    const char **extensionNames;
    VkPhysicalDeviceVulkan12Features vulkan12Features;
    VkPhysicalDeviceRayQueryFeaturesKHR rayQueryFeatures;
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accelerationStructureFeatures;
} VulkanRayQueryRenderer;

// A command buffer's part: the structures bound to each stage, the descriptor writes that point at them, and the pooled
// scratch buffer its builds share (a barrier follows every build). Zeroed when the command buffer is acquired.
typedef struct VulkanRayQueryCommandBuffer
{
    VulkanBuffer *scratch;
    VkAccelerationStructureKHR compute[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE];
    VkAccelerationStructureKHR fragment[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE];
    VkWriteDescriptorSetAccelerationStructureKHR computeWrites[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE];
    VkWriteDescriptorSetAccelerationStructureKHR fragmentWrites[SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE];
} VulkanRayQueryCommandBuffer;

static Uint32 VULKAN_INTERNAL_RayQueryInstanceVersion(VulkanRenderer *renderer, struct VulkanFeatures *features, Uint32 apiVersion);
static void VULKAN_INTERNAL_RayQueryPrepareDevice(VulkanRenderer *renderer, struct VulkanFeatures *features, VkDeviceCreateInfo *createInfo);
static void VULKAN_INTERNAL_RayQueryDeviceCreated(VulkanRenderer *renderer);
static void VULKAN_INTERNAL_AssignRayQueryDriver(SDL_GPUDevice *device, VulkanRenderer *renderer);
static void VULKAN_INTERNAL_RayQueryPerformPendingDestroys(VulkanRenderer *renderer, bool force);
static Uint32 VULKAN_INTERNAL_WriteAccelerationStructures(VkDescriptorSet set, Uint32 firstBinding, Uint32 count, VkAccelerationStructureKHR *structures, VkWriteDescriptorSetAccelerationStructureKHR *structureWrites, VkWriteDescriptorSet *writes);

#endif // SDL_GPU_VULKAN_RAYTRACING_H
