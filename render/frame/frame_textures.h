#pragma once

// Binding any texture a TextureRef names (docs/native_renderer.md 2.2, FrameTextures::Bind(TextureRef)): an installed
// texture, loaded at its first bind, one of the frame's targets, a stream texture the CPU writes (a movie's planes) or a
// render texture the GPU draws into for the game (the water's environment cube), or a mod's pattern's picture. Render thread.

#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render {
class InstalledTextures;
class PatternTextures;
class RenderTextures;
class StreamTextures;
}

namespace detip::native::render::frame {

class FrameTargets;

class FrameTextures {
 public:
  void Init(InstalledTextures* installed, FrameTargets* targets, StreamTextures* streams, RenderTextures* renders, PatternTextures* patterns);
  void Shutdown();

  TextureBinding Bind(rhi::CommandList* commands, const TextureRef& ref);

  InstalledTextures* installed() const { return installed_; }
  // The average colour of an installed texture the frame has uploaded (InstalledTextures::Average) or of a pattern's
  // colours (PatternTextures::Average); false for any other.
  bool Average(const TextureRef& ref, float out[3]) const;
  // An installed texture's colour at a UV in the ref's frame (InstalledTextures::Sample); false for any other.
  bool Sample(const TextureRef& ref, float u, float v, float out[3]) const;
  // An installed texture's flipbook frames (1 for a still one and for any other texture).
  uint32_t Frames(const TextureRef& ref) const;

 private:
  InstalledTextures* installed_ = nullptr;
  FrameTargets* targets_ = nullptr;
  StreamTextures* streams_ = nullptr;
  RenderTextures* renders_ = nullptr;
  PatternTextures* patterns_ = nullptr;
};

}  // namespace detip::native::render::frame
