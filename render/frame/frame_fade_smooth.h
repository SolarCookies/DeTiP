#pragma once

// The checker of the frame's faded models smoothed (docs/native_deferred.md 11.25, shaders/frame_fade_smooth.hlsl). The
// game fades a model that stands between the camera and the cursor by drawing every other pixel of it in the opaque pass,
// so what is behind it, the fog and the lights are right at every pixel, and leaves the pattern to the console's
// multisampling. Here the renderer draws the faded models once more into a target of their own, which marks their pixels,
// and the picture's pixels there are mixed with the ones beside them. Nothing is done in a frame without one.

#include <cstdint>

#include "render/frame/frame_target.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

class FrameFadeSmooth {
 public:
  bool Init(rhi::Device* device);
  void Shutdown();

  // The target the faded models are drawn into, cleared to 0, at the size of the picture; null when it cannot be made.
  FrameTarget* Marks(const FrameContext& context, uint32_t width, uint32_t height);

  // `picture` (an RGBA8 colour target, sampled) smoothed in place where the marks are. Ends the render pass open before.
  void Apply(const FrameContext& context, rhi::Texture* picture);

 private:
  static constexpr rhi::Format kFormat = rhi::Format::kRGBA8;

  const rhi::GraphicsPipeline* pipeline_ = nullptr;
  const rhi::Sampler* point_ = nullptr;
  FrameTarget marks_;
  FrameTarget copy_;  // the picture as it was, read while it is written
};

}  // namespace detip::native::render::frame
