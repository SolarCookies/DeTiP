#pragma once

// The Anti-aliasing option's SMAA (render_quality.h, shaders/render_smaa.hlsl): Subpixel Morphological Anti-Aliasing,
// the reference implementation in thirdparty/smaa at its High preset, run by the renderer over the post surface
// once the 3D view and its post effects are drawn and before the UI draws over them. An image is smoothed in place: it
// is copied, its colour edges found, each edge's blending weights worked out from SMAA's area and search textures, and
// the copy blended back into the image by the weights. Render thread only.

#include <cstdint>
#include <span>

#include "render/rhi/rhi.h"

namespace detip::native::render::post {

class PostSmaa {
 public:
  bool Init(rhi::Device* device);
  void Shutdown();

  // `image` (an RGBA8 colour target, sampled) smoothed in place. Ends any render pass open before.
  void Apply(rhi::CommandList* commands, rhi::Texture* image);

 private:
  // The textures kept at the image's size: its copy, the edges and the weights; made again when the size changes.
  bool Ensure(uint32_t width, uint32_t height);
  // SMAA's area and search textures, uploaded once.
  bool EnsureLookups(rhi::CommandList* commands);
  void Pass(rhi::CommandList* commands, const rhi::GraphicsPipeline* pipeline, rhi::Texture* target, std::span<const rhi::TextureBinding> sources, const float (&metrics)[4]);

  rhi::Device* device_ = nullptr;
  const rhi::GraphicsPipeline* edge_ = nullptr;
  const rhi::GraphicsPipeline* weight_ = nullptr;
  const rhi::GraphicsPipeline* blend_ = nullptr;
  const rhi::Sampler* point_ = nullptr;
  const rhi::Sampler* linear_ = nullptr;
  rhi::TexturePtr copy_, edges_, weights_, area_, search_;
  uint32_t width_ = 0, height_ = 0;
  bool lookups_ = false;
};

}  // namespace detip::native::render::post
