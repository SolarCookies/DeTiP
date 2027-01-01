#pragma once

// render resources, native: the GPU layer's vertex buffers, index buffers and textures the game makes and fills itself
// (the diggable surface's fin and patch buffers and field textures, the weather components' meshes), as host memory.
// On the console each was a Direct3D resource the game locked and wrote; natively a resource is the bytes the game
// writes, and a serial that changes with every unlock, so the code that turns them into records (the ground's draws,
// diggablesurface_render.cpp) sees when its contents changed and makes the renderer's buffers again. The renderer itself
// never sees these: records carry what they draw (docs/native_renderer.md 3.3, 3.8, 3.14).
//
// The calls are draw_device_pending.h's and weather_pending.h's, with their signatures. Any thread; a resource is used
// by one thread at a time, as on the console.

#include <cstdint>
#include <vector>

#include "render/render_types.h"

namespace detip::native::gpu {

// A buffer or a texture's top level: its bytes, and the serial of its last unlock (0 before the first).
struct D3DResource {
  std::vector<uint8_t> bytes;
  uint64_t serial = 0;
};

// A vertex buffer the GPU itself writes on the console (a model instance's fur tips, written by memexport) has its copy
// in the renderer instead: `gpu`, made at its first use (scenegraph_render.cpp) and let go with the buffer.
struct D3DVertexBuffer : D3DResource {
  render::BufferId gpu;
};
struct D3DIndexBuffer : D3DResource {
  D3DVertexBuffer* over = nullptr;  // an index buffer header over a vertex buffer's memory (renderCreateIndexBufferOver)
};
// A texture the GPU draws into on the console (the disintegrate effect's snapshot of its avatar) has its copy in the
// renderer instead: `gpu`, a render texture of its size made at its first draw (renderTextureGetDrawTarget) and let go
// with the texture.
struct D3DTexture : D3DResource {
  uint32_t width = 0, height = 0;
  uint32_t pitch = 0;   // bytes a row of the tiled layout
  uint32_t handle = 0;  // what its lock hands out (renderLockedTexels)
  render::TextureId gpu;
};

}  // namespace detip::native::gpu
