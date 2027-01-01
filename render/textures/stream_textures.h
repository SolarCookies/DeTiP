#pragma once

// Stream textures: textures the CPU writes again while they are shown, a new picture every few frames (a movie's three
// planes, game/render/render_movie.cpp). They have TextureIds of their own (render_types.h, StreamTexture) beside the
// installed textures and the targets, so a TextureRef names one and any pass binds it.
//
// Each is one 8 bit channel (a plane of samples, read as .x), made at a fixed size. Writes are kept until the render
// thread records its next frame: the last one given before then is uploaded ahead of the frame's records, an earlier one
// it replaced is dropped. A texture written a rectangle at a time (the font cache's glyph pages, fontcache_atlas.h) has
// every rectangle given since uploaded, in order, after the whole write if there is one. A texture released is let go
// once the frames that could read it are done.
//
// Threads: Create, Update and Release from any thread. Attach, Upload, Bind and Detach on the render thread.

#include <array>
#include <cstdint>
#include <mutex>
#include <vector>

#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render {

namespace frame {
class FrameBindings;
}

class StreamTextures {
 public:
  static constexpr uint32_t kCapacity = 48;  // sixteen movies' planes at once

  // A texture of width by height samples, its texels zero until written; none when every slot is taken.
  TextureId Create(uint32_t width, uint32_t height);
  // Its texels, row after row with no padding (width * height bytes); a write of another size is ignored.
  void Update(TextureId texture, std::vector<uint8_t> texels);
  // A rectangle of its texels, row after row with no padding (width * height bytes); one that does not fit is ignored.
  void UpdateRegion(TextureId texture, uint32_t x, uint32_t y, uint32_t width, uint32_t height, std::vector<uint8_t> texels);
  void Release(TextureId texture);

  void Attach(rhi::Device* device, frame::FrameBindings* bindings);
  void Detach();
  // The textures made, written and released since the last frame, recorded into `commands` ahead of the frame.
  void Upload(rhi::CommandList* commands);
  TextureBinding Bind(const TextureRef& ref);

 private:
  struct Region {
    uint32_t x = 0, y = 0, width = 0, height = 0;
    std::vector<uint8_t> texels;
  };

  // A slot as the game's threads see it (under the lock) and as the render thread does (the texture).
  struct Slot {
    bool live = false;        // made and not released
    bool released = false;    // released; the render thread lets the texture go
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pending;  // the latest write, not uploaded yet
    bool written = false;
    std::vector<Region> regions;   // the rectangles written since, not uploaded yet
    // The render thread's.
    rhi::TexturePtr texture;
  };

  std::mutex mutex_;
  std::array<Slot, kCapacity> slots_;
  rhi::Device* device_ = nullptr;
  frame::FrameBindings* bindings_ = nullptr;
};

}  // namespace detip::native::render
