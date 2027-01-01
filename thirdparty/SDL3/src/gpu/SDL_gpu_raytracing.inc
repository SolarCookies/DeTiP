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

/* DeTiP local change (local_changes.patch): the public entry points of ray queries (SDL_gpu.h) and their validation.
 * Included at the end of SDL_gpu.c, whose checks it uses; not built on its own. */

#define ASPASS_COMMAND_BUFFER ((Pass *)pass)->command_buffer
#define ASPASS_DEVICE         ((CommandBufferCommonHeader *)ASPASS_COMMAND_BUFFER)->device

#define CHECK_ACCELERATION_STRUCTURE_PASS                                      \
    if (!((Pass *)pass)->in_progress) {                                        \
        SDL_assert_release(!"Acceleration structure pass not in progress!"); \
        return;                                                                \
    }

static Uint32 SDL_GPU_TrianglesOf(const SDL_GPUAccelerationStructureTriangles *geometry)
{
    return (geometry->index_buffer != NULL ? geometry->index_count : geometry->vertex_count) / 3;
}

SDL_GPUAccelerationStructure *SDL_CreateGPUAccelerationStructure(SDL_GPUDevice *device, const SDL_GPUAccelerationStructureCreateInfo *createinfo)
{
    CHECK_DEVICE_MAGIC(device, NULL);
    CHECK_PARAM(createinfo == NULL) {
        SDL_InvalidParamError("createinfo");
        return NULL;
    }
    if (!device->CreateAccelerationStructure) {
        SDL_SetError("Ray queries are not on for this GPU device");
        return NULL;
    }

    const bool sized = SDL_GetNumberProperty(createinfo->props, SDL_PROP_GPU_ACCELERATIONSTRUCTURE_CREATE_SIZE_NUMBER, 0) > 0;
    if (createinfo->type == SDL_GPU_ACCELERATIONSTRUCTURETYPE_BOTTOM_LEVEL) {
        if (!sized && (createinfo->max_geometries == 0 || createinfo->max_primitive_counts == NULL)) {
            SDL_SetError("A bottom level acceleration structure needs max_geometries and max_primitive_counts");
            return NULL;
        }
    } else if (createinfo->type == SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL) {
        if (!sized && createinfo->max_instances == 0) {
            SDL_SetError("A top level acceleration structure needs max_instances");
            return NULL;
        }
    } else {
        SDL_InvalidParamError("createinfo->type");
        return NULL;
    }

    return device->CreateAccelerationStructure(device->driverData, createinfo);
}

void SDL_ReleaseGPUAccelerationStructure(SDL_GPUDevice *device, SDL_GPUAccelerationStructure *structure)
{
    CHECK_DEVICE_MAGIC(device, );
    if (structure == NULL || !device->ReleaseAccelerationStructure) {
        return;
    }
    device->ReleaseAccelerationStructure(device->driverData, structure);
}

SDL_GPUAccelerationStructurePass *SDL_BeginGPUAccelerationStructurePass(SDL_GPUCommandBuffer *command_buffer)
{
    CHECK_PARAM(command_buffer == NULL) {
        SDL_InvalidParamError("command_buffer");
        return NULL;
    }
    if (!COMMAND_BUFFER_DEVICE->BeginAccelerationStructurePass) {
        SDL_SetError("Ray queries are not on for this GPU device");
        return NULL;
    }

    if (COMMAND_BUFFER_DEVICE->debug_mode) {
        CHECK_COMMAND_BUFFER_RETURN_NULL
        CHECK_ANY_PASS_IN_PROGRESS("Cannot begin an acceleration structure pass during another pass!", NULL)
    }

    CommandBufferCommonHeader *commandBufferHeader = (CommandBufferCommonHeader *)command_buffer;
    commandBufferHeader->acceleration_structure_pass.command_buffer = command_buffer;

    COMMAND_BUFFER_DEVICE->BeginAccelerationStructurePass(command_buffer);

    if (COMMAND_BUFFER_DEVICE->debug_mode) {
        commandBufferHeader->acceleration_structure_pass.in_progress = true;
    }

    return (SDL_GPUAccelerationStructurePass *)&commandBufferHeader->acceleration_structure_pass;
}

void SDL_BuildGPUBottomLevelAccelerationStructure(SDL_GPUAccelerationStructurePass *pass, SDL_GPUAccelerationStructure *structure, const SDL_GPUAccelerationStructureTriangles *geometries, Uint32 num_geometries, bool update)
{
    CHECK_PARAM(pass == NULL) {
        SDL_InvalidParamError("pass");
        return;
    }
    CHECK_PARAM(structure == NULL) {
        SDL_InvalidParamError("structure");
        return;
    }
    CHECK_PARAM(geometries == NULL || num_geometries == 0) {
        SDL_InvalidParamError("geometries");
        return;
    }

    AccelerationStructureCommonHeader *header = (AccelerationStructureCommonHeader *)structure;
    if (header->type != SDL_GPU_ACCELERATIONSTRUCTURETYPE_BOTTOM_LEVEL) {
        SDL_SetError("Not a bottom level acceleration structure");
        return;
    }
    if (num_geometries > header->max_geometries) {
        SDL_SetError("More geometries than the acceleration structure was created for");
        return;
    }
    if (update && (!(header->flags & SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_UPDATE) || !header->built)) {
        SDL_SetError("Only a built acceleration structure created with SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_UPDATE can be updated");
        return;
    }
    for (Uint32 i = 0; i < num_geometries; i += 1) {
        const SDL_GPUAccelerationStructureTriangles *geometry = &geometries[i];
        if (geometry->vertex_buffer == NULL || geometry->vertex_format != SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3 || geometry->vertex_stride < 12) {
            SDL_SetError("Geometry %u needs a vertex buffer of FLOAT3 positions", (unsigned)i);
            return;
        }
        if (SDL_GPU_TrianglesOf(geometry) > header->max_primitive_counts[i]) {
            SDL_SetError("Geometry %u has more triangles than the acceleration structure was created for", (unsigned)i);
            return;
        }
    }

    if (ASPASS_DEVICE->debug_mode) {
        CHECK_ACCELERATION_STRUCTURE_PASS
    }

    ASPASS_DEVICE->BuildBottomLevelAccelerationStructure(ASPASS_COMMAND_BUFFER, structure, geometries, num_geometries, update);
    header->built = true;
}

void SDL_BuildGPUTopLevelAccelerationStructure(SDL_GPUAccelerationStructurePass *pass, SDL_GPUAccelerationStructure *structure, const SDL_GPUAccelerationStructureInstance *instances, Uint32 num_instances, bool update)
{
    CHECK_PARAM(pass == NULL) {
        SDL_InvalidParamError("pass");
        return;
    }
    CHECK_PARAM(structure == NULL) {
        SDL_InvalidParamError("structure");
        return;
    }
    CHECK_PARAM(instances == NULL && num_instances > 0) {
        SDL_InvalidParamError("instances");
        return;
    }

    AccelerationStructureCommonHeader *header = (AccelerationStructureCommonHeader *)structure;
    if (header->type != SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL) {
        SDL_SetError("Not a top level acceleration structure");
        return;
    }
    if (num_instances > header->max_instances) {
        SDL_SetError("More instances than the acceleration structure was created for");
        return;
    }
    if (update && (!(header->flags & SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_UPDATE) || !header->built)) {
        SDL_SetError("Only a built acceleration structure created with SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_UPDATE can be updated");
        return;
    }
    for (Uint32 i = 0; i < num_instances; i += 1) {
        const AccelerationStructureCommonHeader *bottom = (const AccelerationStructureCommonHeader *)instances[i].bottom_level;
        if (bottom == NULL || bottom->type != SDL_GPU_ACCELERATIONSTRUCTURETYPE_BOTTOM_LEVEL) {
            SDL_SetError("Instance %u needs a bottom level acceleration structure", (unsigned)i);
            return;
        }
    }

    if (ASPASS_DEVICE->debug_mode) {
        CHECK_ACCELERATION_STRUCTURE_PASS
        for (Uint32 i = 0; i < num_instances; i += 1) {
            if (!((const AccelerationStructureCommonHeader *)instances[i].bottom_level)->built) {
                SDL_assert_release(!"An instance's bottom level acceleration structure has not been built!");
            }
        }
    }

    ASPASS_DEVICE->BuildTopLevelAccelerationStructure(ASPASS_COMMAND_BUFFER, structure, instances, num_instances, update);
    header->built = true;
}

void SDL_CompactGPUAccelerationStructure(SDL_GPUAccelerationStructurePass *pass, SDL_GPUAccelerationStructure *source, SDL_GPUAccelerationStructure *destination)
{
    CHECK_PARAM(pass == NULL) {
        SDL_InvalidParamError("pass");
        return;
    }
    CHECK_PARAM(source == NULL || destination == NULL) {
        SDL_InvalidParamError("source");
        return;
    }

    AccelerationStructureCommonHeader *sourceHeader = (AccelerationStructureCommonHeader *)source;
    AccelerationStructureCommonHeader *destinationHeader = (AccelerationStructureCommonHeader *)destination;
    if (!(sourceHeader->flags & SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION) || !sourceHeader->built || sourceHeader->type != destinationHeader->type) {
        SDL_SetError("Only a built acceleration structure created with SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION can be compacted, into one of its type");
        return;
    }

    if (ASPASS_DEVICE->debug_mode) {
        CHECK_ACCELERATION_STRUCTURE_PASS
    }

    ASPASS_DEVICE->CompactAccelerationStructure(ASPASS_COMMAND_BUFFER, source, destination);
    destinationHeader->built = true;
}

void SDL_EndGPUAccelerationStructurePass(SDL_GPUAccelerationStructurePass *pass)
{
    CHECK_PARAM(pass == NULL) {
        SDL_InvalidParamError("pass");
        return;
    }

    if (ASPASS_DEVICE->debug_mode) {
        CHECK_ACCELERATION_STRUCTURE_PASS
    }

    ASPASS_DEVICE->EndAccelerationStructurePass(ASPASS_COMMAND_BUFFER);

    if (ASPASS_DEVICE->debug_mode) {
        ((Pass *)pass)->in_progress = false;
    }
}

bool SDL_GetGPUAccelerationStructureCompactedSize(SDL_GPUDevice *device, SDL_GPUAccelerationStructure *structure, Uint64 *size)
{
    CHECK_DEVICE_MAGIC(device, false);
    CHECK_PARAM(structure == NULL || size == NULL) {
        SDL_InvalidParamError("structure");
        return false;
    }
    if (!device->GetAccelerationStructureCompactedSize) {
        SDL_SetError("Ray queries are not on for this GPU device");
        return false;
    }
    if (!(((AccelerationStructureCommonHeader *)structure)->flags & SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION)) {
        SDL_SetError("The acceleration structure was not created with SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION");
        return false;
    }
    return device->GetAccelerationStructureCompactedSize(device->driverData, structure, size);
}

static bool SDL_GPU_CheckAccelerationStructureBindings(Uint32 first_slot, SDL_GPUAccelerationStructure *const *structures, Uint32 num_structures)
{
    CHECK_PARAM(structures == NULL && num_structures > 0) {
        SDL_InvalidParamError("structures");
        return false;
    }
    CHECK_PARAM(first_slot + num_structures > SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE) {
        SDL_SetError("first_slot + num_structures exceeds SDL_GPU_MAX_ACCELERATION_STRUCTURES_PER_STAGE");
        return false;
    }
    for (Uint32 i = 0; i < num_structures; i += 1) {
        const AccelerationStructureCommonHeader *header = (const AccelerationStructureCommonHeader *)structures[i];
        if (header == NULL || header->type != SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL) {
            SDL_SetError("Only top level acceleration structures can be bound");
            return false;
        }
    }
    return true;
}

void SDL_BindGPUComputeAccelerationStructures(SDL_GPUComputePass *compute_pass, Uint32 first_slot, SDL_GPUAccelerationStructure *const *structures, Uint32 num_structures)
{
    CHECK_PARAM(compute_pass == NULL) {
        SDL_InvalidParamError("compute_pass");
        return;
    }
    if (!SDL_GPU_CheckAccelerationStructureBindings(first_slot, structures, num_structures)) {
        return;
    }
    if (!COMPUTEPASS_DEVICE->BindComputeAccelerationStructures) {
        SDL_SetError("Ray queries are not on for this GPU device");
        return;
    }

    if (COMPUTEPASS_DEVICE->debug_mode) {
        CHECK_COMPUTEPASS
    }

    COMPUTEPASS_DEVICE->BindComputeAccelerationStructures(COMPUTEPASS_COMMAND_BUFFER, first_slot, structures, num_structures);
}

void SDL_BindGPUFragmentAccelerationStructures(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUAccelerationStructure *const *structures, Uint32 num_structures)
{
    CHECK_PARAM(render_pass == NULL) {
        SDL_InvalidParamError("render_pass");
        return;
    }
    if (!SDL_GPU_CheckAccelerationStructureBindings(first_slot, structures, num_structures)) {
        return;
    }
    if (!RENDERPASS_DEVICE->BindFragmentAccelerationStructures) {
        SDL_SetError("Ray queries are not on for this GPU device");
        return;
    }

    if (RENDERPASS_DEVICE->debug_mode) {
        CHECK_RENDERPASS
    }

    RENDERPASS_DEVICE->BindFragmentAccelerationStructures(RENDERPASS_COMMAND_BUFFER, first_slot, structures, num_structures);
}
