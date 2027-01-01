#pragma once

// The present pass (ported from the old game's native frame, frame_present.h, with gpu/present_fit.h's fit): the frame's
// front image drawn onto the swapchain image, fitted to the window at its aspect with black around it, through the
// game's gamma ramp (D3DDevice_SetGammaRamp, 256 entries per channel).

#include <array>
#include <cstdint>

#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

constexpr uint32_t kGammaRampEntries = 256;
// Red, green and blue ramps one after another, 0 to 65535 each.
using GammaRamp = std::array<uint16_t, 3 * kGammaRampEntries>;

GammaRamp IdentityGammaRamp();

// The front image's size as a fraction of the target's on each axis: it keeps `aspect` (width over height; the
// image's own when 0) and fills the target on the other axis.
std::array<float, 2> PresentFitScale(uint32_t source_width, uint32_t source_height, uint32_t target_width, uint32_t target_height, float aspect = 0.0f);

class FramePresent {
 public:
  bool Init(rhi::Device* device);
  void Shutdown();

  // A new ramp is uploaded with the next UploadRamp.
  void SetGammaRamp(const GammaRamp& ramp);
  // Outside the present's render pass: the ramp uploaded when it changed.
  void UploadRamp(rhi::CommandList* commands);

  // Draws the front image in the render pass on `target` (the swapchain image, already cleared to black).
  void Draw(rhi::CommandList* commands, const rhi::RenderPassDesc& target, rhi::Texture* front, uint32_t front_width, uint32_t front_height, uint32_t target_width, uint32_t target_height, float aspect);

 private:
  rhi::Device* device_ = nullptr;
  rhi::TexturePtr gamma_ramp_;
  std::array<uint16_t, 4 * kGammaRampEntries> gamma_texels_{};  // RGBA16 per entry
  bool gamma_changed_ = true;
};

}  // namespace detip::native::render::frame
