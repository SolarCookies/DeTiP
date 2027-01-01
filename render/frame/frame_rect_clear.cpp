#include "render/frame/frame_rect_clear.h"

#include "render/frame/frame_context.h"
#include "render/render_log.h"

namespace detip::native::render::frame {

namespace {

// shaders/frame_rect_clear.hlsl's constants.
struct Constants {
  std::array<float, 4> colour;
  float depth = 0.0f;
  float unused[3] = {};
};

}  // namespace

bool FrameRectClear::Init(rhi::Device* device) {
  device_ = device;
  vs_ = device->GetShader(rhi::Stage::kVertex, "FrameRectClearVS");
  ps_ = device->GetShader(rhi::Stage::kFragment, "FrameRectClearPS");
  if (!vs_ || !ps_) {
    LogError("frame: could not create the rectangle clear");
    return false;
  }
  return true;
}

void FrameRectClear::Shutdown() {
  ps_ = nullptr;
  vs_ = nullptr;
  device_ = nullptr;
}

void FrameRectClear::Draw(FrameContext& context, int32_t x, int32_t y, int32_t width, int32_t height, const std::array<float, 4>& colour) {
  if (!device_ || !context.ColourTexture() || width <= 0 || height <= 0) {
    return;
  }
  // The first colour target written, any other and the depth left alone.
  rhi::GraphicsPipelineDesc desc;
  desc.vertex = vs_;
  desc.fragment = ps_;
  context.TargetFormats(desc);
  for (uint32_t i = 1; i < desc.colour_count; ++i) {
    desc.blend[i].write_mask = 0;
  }
  const rhi::GraphicsPipeline* pipeline = device_->GetPipeline(desc);
  if (!pipeline) {
    return;
  }
  Constants constants;
  constants.colour = colour;
  context.Resume();
  rhi::CommandList* commands = context.commands;
  commands->SetPipeline(pipeline);
  commands->SetViewport(context.FullViewport());
  commands->SetScissor({x, y, width, height});
  commands->PushUniformsBoth(0, constants);
  commands->Draw(3);
}

}  // namespace detip::native::render::frame
