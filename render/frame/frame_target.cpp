#include "render/frame/frame_target.h"

#include "render/frame/frame_context.h"

namespace detip::native::render::frame {

rhi::RenderPassDesc FrameTarget::Pass() const {
  rhi::RenderPassDesc pass;
  pass.colour_count = 1;
  pass.colours[0].texture = texture.get();
  return pass;
}

rhi::RenderPassDesc FrameTarget::WholePass() const {
  rhi::RenderPassDesc pass = Pass();
  pass.colours[0].load = rhi::LoadOp::kDontCare;
  return pass;
}

rhi::RenderPassDesc FrameTarget::ClearPass(const std::array<float, 4>& clear) const {
  rhi::RenderPassDesc pass = Pass();
  pass.colours[0].load = rhi::LoadOp::kClear;
  pass.colours[0].clear = clear;
  return pass;
}

FrameTarget* EnsureFrameTarget(const FrameContext& context, FrameTarget& target, uint32_t width, uint32_t height, rhi::Format format) {
  if (target.texture && target.width == width && target.height == height && target.format == format) {
    return &target;
  }
  target = {};
  rhi::TextureDesc desc;
  desc.width = width;
  desc.height = height;
  desc.format = format;
  desc.usage = rhi::kUsageSampled | rhi::kUsageColourTarget;
  desc.name = "pass target";
  target.texture = context.device->CreateTexture(desc);
  if (!target.texture) {
    return nullptr;
  }
  target.width = width;
  target.height = height;
  target.format = format;
  return &target;
}

}  // namespace detip::native::render::frame
