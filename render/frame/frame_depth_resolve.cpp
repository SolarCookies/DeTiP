#include "render/frame/frame_depth_resolve.h"

#include "render/render_log.h"

namespace detip::native::render::frame {

namespace {

// shaders/frame_depth_resolve.hlsl's constants.
struct DepthResolveConstants {
  int32_t source_offset[2];
};

}  // namespace

bool FrameDepthResolve::Init(rhi::Device* device) {
  device_ = device;
  rhi::GraphicsPipelineDesc desc;
  desc.vertex = device->GetShader(rhi::Stage::kVertex, "FrameDepthResolveVS");
  desc.fragment = device->GetShader(rhi::Stage::kFragment, "FrameDepthResolvePS");
  desc.colour_count = 1;
  desc.colour_formats[0] = kFormat;
  pipeline_ = device->GetPipeline(desc);
  if (!pipeline_) {
    LogError("frame: could not create the depth resolve");
    return false;
  }
  return true;
}

void FrameDepthResolve::Shutdown() {
  pipeline_ = nullptr;
  device_ = nullptr;
}

void FrameDepthResolve::Draw(rhi::CommandList* commands, rhi::Texture* depth, rhi::Texture* target, int32_t x, int32_t y, int32_t width, int32_t height, int32_t source_x, int32_t source_y) {
  if (!pipeline_ || !depth || !target || width <= 0 || height <= 0) {
    return;
  }
  rhi::RenderPassDesc pass;
  pass.colour_count = 1;
  pass.colours[0].texture = target;
  commands->BeginRenderPass(pass);
  const DepthResolveConstants constants = {{source_x, source_y}};
  const rhi::TextureBinding source = {depth, device_->GetSampler({rhi::Filter::kPoint, rhi::Filter::kPoint, rhi::Filter::kPoint, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge})};
  commands->SetPipeline(pipeline_);
  commands->SetViewport({float(x), float(y), float(width), float(height)});
  commands->SetScissor({x, y, width, height});
  commands->SetTextures(rhi::Stage::kFragment, 0, std::span(&source, 1));
  commands->PushUniforms(rhi::Stage::kFragment, 0, constants);
  commands->Draw(3);
  commands->EndRenderPass();
}

}  // namespace detip::native::render::frame
