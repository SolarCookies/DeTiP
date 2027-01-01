#pragma once

// Render textures: textures the GPU draws into for the game, made when it asks and kept until it lets them go, unlike
// the frame's named targets, which are made again with the frame's size. The water's environment cube
// (supportGenCubeMapGenerate) is one: drawn once, read by every frame after. They have TextureIds of their own
// (render_types.h, RenderTexture) beside the installed, target and stream textures, so a TextureRef names one and any
// pass binds it; a frame's offscreen pass (render_frame.h, Offscreen) draws into one, or into one face of a cube.
//
// Each is RGBA8 (the game's A8R8G8B8 targets), 2D or a cube, one level, cleared to transparent black when it is made.
// A 2D one may instead be given its texels by the CPU (Write: a photo decoded for the album, game/render/render_photo.h).
// Every size has one depth texture of its own (D32S8, as the frame's depth targets), which the offscreen passes of that
// size share; each pass clears it as it begins.
//
// Threads: Create and Release from any thread. Attach, Run, Bind, Pass and Detach on the render thread.

#include <array>
#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render {

namespace frame {
class FrameBindings;
}

struct RenderTextureDesc {
  uint32_t width = 0;
  uint32_t height = 0;
  bool cube = false;  // six faces of width by height, read as a cube
};

class RenderTextures {
 public:
  static constexpr uint32_t kCapacity = 64;
  static constexpr uint32_t kCubeFaces = 6;

  // A texture made with the next frame the render thread records; none when every slot is taken.
  TextureId Create(const RenderTextureDesc& desc);
  // A 2D texture's texels, RGBA8 row after row with no padding (width * height * 4 bytes), uploaded with the next frame
  // the render thread records in place of its clear; a write of another size, or to a cube, is ignored.
  void Write(TextureId texture, std::vector<uint8_t> texels);
  // Let go once the frames that could read it are done.
  void Release(TextureId texture);
  // What a texture made and not released was made as; false for any other.
  bool Describe(TextureId texture, RenderTextureDesc* desc);

  void Attach(rhi::Device* device, frame::FrameBindings* bindings);
  void Detach();
  // The textures made and released since the last frame, recorded into `commands` ahead of the frame.
  void Run(rhi::CommandList* commands);
  TextureBinding Bind(const TextureRef& ref);

  // The texture's colour (null when it is not there), and a render pass on face `face` of it (0 for a 2D texture) with
  // the depth of its size, loading both; false when there is none.
  rhi::Texture* Texture(TextureId texture);
  bool Pass(TextureId texture, uint32_t face, rhi::RenderPassDesc* pass);
  // The texture's size in pixels, 0 when it is not there.
  uint32_t Width(TextureId texture);
  uint32_t Height(TextureId texture);

 private:
  // A slot as the game's threads see it (under the lock) and as the render thread does (the texture).
  struct Slot {
    bool live = false;      // made and not released
    bool released = false;  // released; the render thread lets the texture go
    RenderTextureDesc desc;
    std::vector<uint8_t> texels;  // a write not uploaded yet
    // The render thread's.
    rhi::TexturePtr texture;
  };

  Slot* Find(TextureId texture);
  rhi::Texture* DepthOf(uint32_t width, uint32_t height);
  bool Make(rhi::CommandList* commands, uint32_t slot, Slot& at);

  std::mutex mutex_;
  std::array<Slot, kCapacity> slots_;
  std::map<std::pair<uint32_t, uint32_t>, rhi::TexturePtr> depths_;  // by width and height
  rhi::Device* device_ = nullptr;
  frame::FrameBindings* bindings_ = nullptr;
};

}  // namespace detip::native::render
