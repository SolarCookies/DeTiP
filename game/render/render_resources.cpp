// render resources, native: the GPU layer's buffers and textures as host memory (render_resources.h).

#include "game/render/render_resources.h"

#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_pending.h"
#include "game/render/render_device.h"
#include "game/weather/weather_pending.h"
#include "render/renderer.h"
#include "render/textures/render_textures.h"

namespace detip::native::render {

namespace {

// A texture's rows in the console's tiled layout: 32 bit texels, the width and height folded up to whole 32 texel tiles.
constexpr uint32_t kTileTexels = 32;
constexpr uint32_t kTexelBytes = 4;

uint32_t FoldToTiles(uint32_t texels) {
  return (texels + kTileTexels - 1) / kTileTexels * kTileTexels;
}

uint64_t NextSerial() {
  static std::atomic<uint64_t> serial{0};
  return serial.fetch_add(1, std::memory_order_relaxed) + 1;
}

// The locked texel handles: a texture by the handle its lock hands out.
struct Handles {
  std::mutex mutex;
  std::unordered_map<uint32_t, gpu::D3DTexture*> textures;
  uint32_t next = 1;
};

Handles& TextureHandles() {
  static Handles* const handles = new Handles();
  return *handles;
}

// The vertex buffers made here. Other modules' buffers still come from link stubs, so a release of one this module did
// not make is ignored.
struct Made {
  std::mutex mutex;
  std::unordered_set<const gpu::D3DVertexBuffer*> vertexBuffers;
};

Made& MadeVertexBuffers() {
  static Made* const made = new Made();
  return *made;
}

}  // namespace

gpu::D3DVertexBuffer* renderCreateVertexBuffer(uint32_t bytes, [[maybe_unused]] uint32_t common, [[maybe_unused]] uint32_t sizeWord) {
  auto* buffer = new gpu::D3DVertexBuffer();
  buffer->bytes.assign(bytes, 0);
  Made& made = MadeVertexBuffers();
  const std::lock_guard lock(made.mutex);
  made.vertexBuffers.insert(buffer);
  return buffer;
}

gpu::D3DIndexBuffer* renderCreateIndexBuffer(uint32_t bytes) {
  auto* buffer = new gpu::D3DIndexBuffer();
  buffer->bytes.assign(bytes, 0);
  return buffer;
}

// D3DDevice_CreateTexture(width, height, levels, usage, format, pool): the top level of 32 bit texels, cleared.
gpu::D3DTexture* renderCreateTexture(uint32_t width, uint32_t height, [[maybe_unused]] uint32_t levels, [[maybe_unused]] uint32_t usage, [[maybe_unused]] uint32_t format, [[maybe_unused]] uint32_t pool) {
  auto* texture = new gpu::D3DTexture();
  texture->width = width;
  texture->height = height;
  texture->pitch = FoldToTiles(width) * kTexelBytes;
  texture->bytes.assign(size_t(texture->pitch) * FoldToTiles(height), 0);
  Handles& handles = TextureHandles();
  const std::lock_guard lock(handles.mutex);
  texture->handle = handles.next++;
  handles.textures[texture->handle] = texture;
  return texture;
}

void renderReleaseVertexBuffer(gpu::D3DVertexBuffer* buffer) {
  Made& made = MadeVertexBuffers();
  {
    const std::lock_guard lock(made.mutex);
    if (made.vertexBuffers.erase(buffer) == 0) {
      return;
    }
  }
  if (buffer->gpu) {
    if (Renderer* const renderer = renderDeviceRenderer(); renderer != nullptr) {
      renderer->buffers().Release(buffer->gpu);
    }
  }
  delete buffer;
}

void renderReleaseIndexBuffer(gpu::D3DIndexBuffer* buffer) {
  delete buffer;
}

void renderReleaseTexture(gpu::D3DTexture* texture) {
  if (texture == nullptr) {
    return;
  }
  Handles& handles = TextureHandles();
  {
    const std::lock_guard lock(handles.mutex);
    const auto it = handles.textures.find(texture->handle);
    if (it == handles.textures.end() || it->second != texture) {
      return;  // not made here (render_resources.h: release of other modules' resources)
    }
    handles.textures.erase(it);
  }
  if (texture->gpu) {
    renderDeviceReleaseRenderTexture(texture->gpu);
  }
  delete texture;
}

TextureId renderTextureGetDrawTarget(gpu::D3DTexture* texture) {
  if (texture == nullptr) {
    return {};
  }
  if (!texture->gpu) {
    texture->gpu = renderDeviceCreateRenderTexture({texture->width, texture->height, false});
  }
  return texture->gpu;
}

gpu::D3DIndexBuffer* renderCreateIndexBufferOver(gpu::D3DVertexBuffer* buffer, [[maybe_unused]] uint32_t bytes, [[maybe_unused]] uint32_t usage, [[maybe_unused]] uint32_t format) {
  auto* header = new gpu::D3DIndexBuffer();
  header->over = buffer;
  return header;
}

void renderFreeIndexBufferOver(gpu::D3DIndexBuffer* buffer) {
  delete buffer;
}

void* renderLockVertexBuffer(gpu::D3DVertexBuffer* buffer) {
  return buffer != nullptr ? buffer->bytes.data() : nullptr;
}

void renderUnlockVertexBuffer(gpu::D3DVertexBuffer* buffer) {
  if (buffer != nullptr) {
    buffer->serial = NextSerial();
  }
}

uint16_t* renderLockIndexBuffer(gpu::D3DIndexBuffer* buffer) {
  return buffer != nullptr ? reinterpret_cast<uint16_t*>(buffer->bytes.data()) : nullptr;
}

void renderUnlockIndexBuffer(gpu::D3DIndexBuffer* buffer) {
  if (buffer != nullptr) {
    buffer->serial = NextSerial();
  }
}

// An index buffer's GPU address: natively nothing reads through it (the tessellation factor pass it served is not drawn),
// so a header over a buffer has none.
uint32_t renderIndexBufferGetGpuAddress([[maybe_unused]] gpu::D3DIndexBuffer* buffer) {
  return 0;
}

void renderLockTextureSurface(gpu::D3DTexture* texture, int32_t* pitch, uint32_t* bits) {
  *pitch = texture != nullptr ? static_cast<int32_t>(texture->pitch) : 0;
  *bits = texture != nullptr ? texture->handle : 0;
}

void renderUnlockTexture(gpu::D3DTexture* texture) {
  if (texture != nullptr) {
    texture->serial = NextSerial();
  }
}

uint8_t* renderLockedTexels(uint32_t bits) {
  Handles& handles = TextureHandles();
  const std::lock_guard lock(handles.mutex);
  const auto it = handles.textures.find(bits);
  return it != handles.textures.end() ? it->second->bytes.data() : nullptr;
}

}  // namespace detip::native::render

namespace detip::native::gpu {

// D3DDevice_CreateVertexBuffer(length, usage, pool): a weather component's mesh.
D3DVertexBuffer* D3DDevice_CreateVertexBuffer(uint32_t length, uint32_t usage, [[maybe_unused]] uint32_t pool) {
  return render::renderCreateVertexBuffer(length, usage, 0);
}

// D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, type): a 2D texture's top level as host
// memory, as renderCreateTexture makes it (the luminance readback textures of appMainBoot, the disintegrate effect's).
D3DTexture* D3DDevice_CreateTexture(uint32_t width, uint32_t height, [[maybe_unused]] uint32_t depth, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool, [[maybe_unused]] uint32_t type) {
  return render::renderCreateTexture(width, height, levels, usage, format, pool);
}

// D3DResource_Release(resource): a vertex buffer or texture given back; one this module did not make is ignored.
void D3DResource_Release(D3DVertexBuffer* resource) {
  render::renderReleaseVertexBuffer(resource);
}

void D3DResource_Release(D3DTexture* resource) {
  render::renderReleaseTexture(resource);
}

}  // namespace detip::native::gpu
