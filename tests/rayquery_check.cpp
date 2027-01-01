// rayquery_check: SDL GPU's ray queries (the local SDL change of docs/native_sdl_raytracing.md) on one backend, given
// as the argument (direct3d12 or vulkan). It creates a device asking for ray queries with SDL's debug mode on (the
// Direct3D 12 debug layer, or the Vulkan validation layer when installed), builds an updatable indexed quad and a
// compactable triangle as bottom level structures, compacts the triangle into a structure of its compacted size, builds a
// top level structure of three instances, traces four rays from a compute shader and reads the hits back; then moves the
// quad's vertices, refits the quad and the top level structure and traces again. Exits 0 when every hit is right and no
// validation error was logged, 1 when not, and 77 (skipped) when the device has no hardware ray queries.

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int gFailures = 0;
int gValidationErrors = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAILED: %s (%s)\n", what, SDL_GetError());
        gFailures += 1;
    }
}

// SDL logs the Direct3D 12 debug layer's messages; an error or corruption among them fails the run.
void SDLCALL LogOutput(void* userdata, int category, SDL_LogPriority priority, const char* message) {
    (void)userdata;
    (void)category;
    std::printf("%s\n", message);
    const std::string text = message;
    if (priority >= SDL_LOG_PRIORITY_ERROR || text.find("D3D12 ERROR") != std::string::npos || text.find("CORRUPTION") != std::string::npos) {
        gValidationErrors += 1;
    }
}

struct Hit {
    uint32_t hit;
    uint32_t instance;
    float t;
    uint32_t primitive;
};

struct Ray {
    bool hit;
    uint32_t instance;
    float t;
};

void Translation(SDL_GPUAccelerationStructureInstance& instance, float x, float z) {
    std::memset(instance.transform, 0, sizeof(instance.transform));
    instance.transform[0][0] = 1.0f;
    instance.transform[1][1] = 1.0f;
    instance.transform[2][2] = 1.0f;
    instance.transform[0][3] = x;
    instance.transform[2][3] = z;
}

void Upload(SDL_GPUDevice* device, SDL_GPUBuffer* buffer, const void* data, uint32_t size) {
    SDL_GPUTransferBufferCreateInfo info = {};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = size;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(device, &info);
    std::memcpy(SDL_MapGPUTransferBuffer(device, transfer, false), data, size);
    SDL_UnmapGPUTransferBuffer(device, transfer);
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
    SDL_GPUTransferBufferLocation from = {transfer, 0};
    SDL_GPUBufferRegion to = {buffer, 0, size};
    SDL_UploadToGPUBuffer(copy, &from, &to, false);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    SDL_ReleaseGPUTransferBuffer(device, transfer);
}

// Traces the four rays through `scene` and returns their hits.
std::vector<Hit> Trace(SDL_GPUDevice* device, SDL_GPUComputePipeline* pipeline, SDL_GPUAccelerationStructure* scene, SDL_GPUBuffer* hits, SDL_GPUTransferBuffer* readback) {
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUStorageBufferReadWriteBinding binding = {};
    binding.buffer = hits;
    SDL_GPUComputePass* compute = SDL_BeginGPUComputePass(commands, nullptr, 0, &binding, 1);
    SDL_BindGPUComputePipeline(compute, pipeline);
    SDL_BindGPUComputeAccelerationStructures(compute, 0, &scene, 1);
    SDL_DispatchGPUCompute(compute, 1, 1, 1);
    SDL_EndGPUComputePass(compute);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
    SDL_GPUBufferRegion from = {hits, 0, 4 * sizeof(Hit)};
    SDL_GPUTransferBufferLocation to = {readback, 0};
    SDL_DownloadFromGPUBuffer(copy, &from, &to);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    std::vector<Hit> result(4);
    std::memcpy(result.data(), SDL_MapGPUTransferBuffer(device, readback, false), 4 * sizeof(Hit));
    SDL_UnmapGPUTransferBuffer(device, readback);
    return result;
}

void CheckHits(const std::vector<Hit>& hits, const Ray (&expected)[4], const char* round) {
    for (int i = 0; i < 4; i += 1) {
        const Hit& hit = hits[i];
        const Ray& ray = expected[i];
        const bool ok = (hit.hit != 0) == ray.hit && (!ray.hit || (hit.instance == ray.instance && std::fabs(hit.t - ray.t) < 1e-4f));
        std::printf("%s ray %d: hit %u instance %u t %.4f primitive %u%s\n", round, i, hit.hit, hit.instance, hit.t, hit.primitive, ok ? "" : "  <- wrong");
        if (!ok) {
            gFailures += 1;
        }
    }
}

std::vector<uint8_t> LoadShader(const char* name) {
    std::string path = std::string(SDL_GetBasePath()) + "data/" + name;
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    std::vector<uint8_t> bytes;
    if (data) {
        bytes.assign(static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + size);
        SDL_free(data);
    }
    return bytes;
}

}  // namespace

int main(int argc, char** argv) {
    const char* driver = argc > 1 ? argv[1] : "vulkan";
    const bool d3d12 = std::strcmp(driver, "direct3d12") == 0;
    SDL_SetLogOutputFunction(LogOutput, nullptr);
    SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driver);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, true);
    SDL_SetBooleanProperty(props, d3d12 ? SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN : SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_RAY_QUERY_BOOLEAN, true);
    SDL_GPUDevice* device = SDL_CreateGPUDeviceWithProperties(props);
    SDL_DestroyProperties(props);
    if (!device) {
        std::printf("No %s device: %s\n", driver, SDL_GetError());
        return 77;
    }
    if (!SDL_GetBooleanProperty(SDL_GetGPUDeviceProperties(device), SDL_PROP_GPU_DEVICE_RAY_QUERY_BOOLEAN, false)) {
        std::printf("The %s device has no ray queries\n", driver);
        SDL_DestroyGPUDevice(device);
        return 77;
    }
    std::printf("%s device with ray queries: %s\n", driver, SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device), SDL_PROP_GPU_DEVICE_NAME_STRING, "?"));

    // Vertices: a quad of two triangles (0 to 3, indexed) and a lone triangle (4 to 6), all in the plane z = 0.
    float vertices[7][3] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}, {-2, -2, 0}, {2, -2, 0}, {0, 2, 0}};
    const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_GPUBufferCreateInfo bufferInfo = {};
    bufferInfo.usage = SDL_GPU_BUFFERUSAGE_ACCELERATION_STRUCTURE_INPUT;
    bufferInfo.size = sizeof(vertices);
    SDL_GPUBuffer* vertexBuffer = SDL_CreateGPUBuffer(device, &bufferInfo);
    bufferInfo.size = 16;
    SDL_GPUBuffer* indexBuffer = SDL_CreateGPUBuffer(device, &bufferInfo);
    bufferInfo.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE;
    bufferInfo.size = 4 * sizeof(Hit);
    SDL_GPUBuffer* hits = SDL_CreateGPUBuffer(device, &bufferInfo);
    Check(vertexBuffer && indexBuffer && hits, "buffers");
    Upload(device, vertexBuffer, vertices, sizeof(vertices));
    Upload(device, indexBuffer, indices, sizeof(indices));

    SDL_GPUTransferBufferCreateInfo readbackInfo = {};
    readbackInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    readbackInfo.size = 4 * sizeof(Hit);
    SDL_GPUTransferBuffer* readback = SDL_CreateGPUTransferBuffer(device, &readbackInfo);

    const std::vector<uint8_t> code = LoadShader(d3d12 ? "rayquery_check.dxil" : "rayquery_check.spv");
    Check(!code.empty(), "the compute shader");
    SDL_GPUComputePipelineCreateInfo pipelineInfo = {};
    pipelineInfo.code = code.data();
    pipelineInfo.code_size = code.size();
    pipelineInfo.entrypoint = "main";
    pipelineInfo.format = d3d12 ? SDL_GPU_SHADERFORMAT_DXIL : SDL_GPU_SHADERFORMAT_SPIRV;
    pipelineInfo.num_readwrite_storage_buffers = 1;
    pipelineInfo.threadcount_x = 4;
    pipelineInfo.threadcount_y = 1;
    pipelineInfo.threadcount_z = 1;
    pipelineInfo.props = SDL_CreateProperties();
    SDL_SetNumberProperty(pipelineInfo.props, SDL_PROP_GPU_COMPUTEPIPELINE_CREATE_NUM_ACCELERATION_STRUCTURES_NUMBER, 1);
    SDL_GPUComputePipeline* pipeline = SDL_CreateGPUComputePipeline(device, &pipelineInfo);
    SDL_DestroyProperties(pipelineInfo.props);
    Check(pipeline != nullptr, "the compute pipeline");

    // The structures: the quad (updatable), the lone triangle (compactable), and the scene.
    const uint32_t quadTriangles = 2;
    const uint32_t loneTriangles = 1;
    SDL_GPUAccelerationStructureCreateInfo structureInfo = {};
    structureInfo.type = SDL_GPU_ACCELERATIONSTRUCTURETYPE_BOTTOM_LEVEL;
    structureInfo.flags = SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_UPDATE | SDL_GPU_ACCELERATIONSTRUCTUREFLAG_PREFER_FAST_TRACE;
    structureInfo.max_geometries = 1;
    structureInfo.max_primitive_counts = &quadTriangles;
    SDL_GPUAccelerationStructure* quad = SDL_CreateGPUAccelerationStructure(device, &structureInfo);
    structureInfo.flags = SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_COMPACTION | SDL_GPU_ACCELERATIONSTRUCTUREFLAG_PREFER_FAST_TRACE;
    structureInfo.max_primitive_counts = &loneTriangles;
    SDL_GPUAccelerationStructure* lone = SDL_CreateGPUAccelerationStructure(device, &structureInfo);
    SDL_GPUAccelerationStructureCreateInfo sceneInfo = {};
    sceneInfo.type = SDL_GPU_ACCELERATIONSTRUCTURETYPE_TOP_LEVEL;
    sceneInfo.flags = SDL_GPU_ACCELERATIONSTRUCTUREFLAG_ALLOW_UPDATE;
    sceneInfo.max_instances = 4;
    SDL_GPUAccelerationStructure* scene = SDL_CreateGPUAccelerationStructure(device, &sceneInfo);
    Check(quad && lone && scene, "the acceleration structures");

    SDL_GPUAccelerationStructureTriangles quadGeometry = {};
    quadGeometry.vertex_buffer = vertexBuffer;
    quadGeometry.vertex_stride = 12;
    quadGeometry.vertex_count = 4;
    quadGeometry.vertex_format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    quadGeometry.index_buffer = indexBuffer;
    quadGeometry.index_size = SDL_GPU_INDEXELEMENTSIZE_16BIT;
    quadGeometry.index_count = 6;
    quadGeometry.flags = SDL_GPU_GEOMETRYFLAG_OPAQUE;
    SDL_GPUAccelerationStructureTriangles loneGeometry = {};
    loneGeometry.vertex_buffer = vertexBuffer;
    loneGeometry.vertex_offset = 4 * 12;
    loneGeometry.vertex_stride = 12;
    loneGeometry.vertex_count = 3;
    loneGeometry.vertex_format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    loneGeometry.flags = SDL_GPU_GEOMETRYFLAG_OPAQUE;

    // Round 1: build both bottom levels, then read the triangle's compacted size.
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUAccelerationStructurePass* pass = SDL_BeginGPUAccelerationStructurePass(commands);
    SDL_BuildGPUBottomLevelAccelerationStructure(pass, quad, &quadGeometry, 1, false);
    SDL_BuildGPUBottomLevelAccelerationStructure(pass, lone, &loneGeometry, 1, false);
    SDL_EndGPUAccelerationStructurePass(pass);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);

    Uint64 compactedSize = 0;
    Check(SDL_GetGPUAccelerationStructureCompactedSize(device, lone, &compactedSize), "the compacted size");
    std::printf("compacted size of the lone triangle: %llu bytes\n", static_cast<unsigned long long>(compactedSize));
    SDL_GPUAccelerationStructureCreateInfo compactInfo = {};
    compactInfo.type = SDL_GPU_ACCELERATIONSTRUCTURETYPE_BOTTOM_LEVEL;
    compactInfo.props = SDL_CreateProperties();
    SDL_SetNumberProperty(compactInfo.props, SDL_PROP_GPU_ACCELERATIONSTRUCTURE_CREATE_SIZE_NUMBER, static_cast<Sint64>(compactedSize));
    SDL_GPUAccelerationStructure* compact = SDL_CreateGPUAccelerationStructure(device, &compactInfo);
    SDL_DestroyProperties(compactInfo.props);
    Check(compact != nullptr, "the compacted structure");

    // Round 2: compact, build the scene, trace.
    SDL_GPUAccelerationStructureInstance instances[3] = {};
    Translation(instances[0], 0.0f, 5.0f);
    instances[0].instance_id = 10;
    instances[0].mask = 0xFF;
    instances[0].bottom_level = quad;
    Translation(instances[1], 3.0f, 5.0f);
    instances[1].instance_id = 20;
    instances[1].mask = 0xFF;
    instances[1].bottom_level = quad;
    Translation(instances[2], 9.0f, 5.0f);
    instances[2].instance_id = 30;
    instances[2].mask = 0xFF;
    instances[2].bottom_level = compact;

    commands = SDL_AcquireGPUCommandBuffer(device);
    pass = SDL_BeginGPUAccelerationStructurePass(commands);
    SDL_CompactGPUAccelerationStructure(pass, lone, compact);
    SDL_BuildGPUTopLevelAccelerationStructure(pass, scene, instances, 3, false);
    SDL_EndGPUAccelerationStructurePass(pass);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    SDL_ReleaseGPUAccelerationStructure(device, lone);

    const Ray built[4] = {{true, 10, 5.0f}, {true, 20, 5.0f}, {false, 0, 0.0f}, {true, 30, 5.0f}};
    CheckHits(Trace(device, pipeline, scene, hits, readback), built, "built");

    // Round 3: move the quad one unit further along z, refit it and the scene, trace again.
    for (int i = 0; i < 4; i += 1) {
        vertices[i][2] = 1.0f;
    }
    Upload(device, vertexBuffer, vertices, sizeof(vertices));
    commands = SDL_AcquireGPUCommandBuffer(device);
    pass = SDL_BeginGPUAccelerationStructurePass(commands);
    SDL_BuildGPUBottomLevelAccelerationStructure(pass, quad, &quadGeometry, 1, true);
    SDL_BuildGPUTopLevelAccelerationStructure(pass, scene, instances, 3, true);
    SDL_EndGPUAccelerationStructurePass(pass);
    SDL_SubmitGPUCommandBuffer(commands);

    const Ray refitted[4] = {{true, 10, 6.0f}, {true, 20, 6.0f}, {false, 0, 0.0f}, {true, 30, 5.0f}};
    CheckHits(Trace(device, pipeline, scene, hits, readback), refitted, "refitted");

    SDL_ReleaseGPUAccelerationStructure(device, scene);
    SDL_ReleaseGPUAccelerationStructure(device, compact);
    SDL_ReleaseGPUAccelerationStructure(device, quad);
    SDL_ReleaseGPUComputePipeline(device, pipeline);
    SDL_ReleaseGPUTransferBuffer(device, readback);
    SDL_ReleaseGPUBuffer(device, hits);
    SDL_ReleaseGPUBuffer(device, indexBuffer);
    SDL_ReleaseGPUBuffer(device, vertexBuffer);
    SDL_DestroyGPUDevice(device);
    SDL_Quit();

    std::printf("%s: %d failed checks, %d validation errors logged\n", driver, gFailures, gValidationErrors);
    return gFailures == 0 && gValidationErrors == 0 ? 0 : 1;
}
