#include "render/frame/frame_fade_smooth.h"

#include <array>

#include "render/frame/frame_context.h"
#include "render/render_log.h"

namespace detip::native::render::frame {

bool FrameFadeSmooth::Init(rhi::Device* device) {
  rhi::GraphicsPipelineDesc desc;
  desc.vertex = device->GetShader(rhi::Stage::kVertex, "FrameFadeSmoothVS");
  desc.fragment = device->GetShader(rhi::Stage::kFragment, "FrameFadeSmoothPS");
  desc.colour_count = 1;
  desc.colour_formats[0] = kFormat;
  pipeline_ = desc.vertex && desc.fragment ? device->GetPipeline(desc) : nullptr;
  point_ = device->GetSampler({rhi::Filter::kPoint, rhi::Filter::kPoint, rhi::Filter::kPoint, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge});
  if (!pipeline_ || !point_) {
    LogError("frame: could not create the fade's smoothing, so faded models show their checker");
    return false;
  }
  return true;
}

void FrameFadeSmooth::Shutdown() {
  *this = {};
}

FrameTarget* FrameFadeSmooth::Marks(const FrameContext& context, uint32_t width, uint32_t height) {
  return pipeline_ ? EnsureFrameTarget(context, marks_, width, height, kFormat) : nullptr;
}

void FrameFadeSmooth::Apply(const FrameContext& context, rhi::Texture* picture) {
  if (!pipeline_ || !picture || !marks_.texture) {
    return;
  }
  const uint32_t width = picture->desc.width;
  const uint32_t height = picture->desc.height;
  if (!EnsureFrameTarget(context, copy_, width, height, kFormat)) {
    return;
  }
  rhi::CommandList* commands = context.commands;
  if (commands->in_render_pass()) {
    commands->EndRenderPass();
  }
  commands->CopyTexture({copy_.texture.get()}, {picture});
  rhi::RenderPassDesc pass;
  pass.colour_count = 1;
  pass.colours[0].texture = picture;
  commands->BeginRenderPass(pass);
  const std::array<rhi::TextureBinding, 2> sources = {rhi::TextureBinding{copy_.texture.get(), point_}, rhi::TextureBinding{marks_.texture.get(), point_}};
  commands->SetPipeline(pipeline_);
  commands->SetViewport({0.0f, 0.0f, float(width), float(height)});
  commands->SetScissor({0, 0, int32_t(width), int32_t(height)});
  commands->SetTextures(rhi::Stage::kFragment, 0, sources);
  commands->Draw(3);
  commands->EndRenderPass();
}

}  // namespace detip::native::render::frame
