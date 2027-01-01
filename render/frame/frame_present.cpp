#include "render/frame/frame_present.h"

#include <algorithm>

#include "render/render_log.h"

namespace detip::native::render::frame {

namespace {

// shaders/frame_present.hlsl's constants.
struct PresentConstants {
  float scale[2];
  float offset[2];
};

}  // namespace

GammaRamp IdentityGammaRamp() {
  GammaRamp ramp{};
  for (uint32_t channel = 0; channel < 3; ++channel) {
    for (uint32_t i = 0; i < kGammaRampEntries; ++i) {
      ramp[channel * kGammaRampEntries + i] = uint16_t(i * 257);
    }
  }
  return ramp;
}

std::array<float, 2> PresentFitScale(uint32_t source_width, uint32_t source_height, uint32_t target_width, uint32_t target_height, float aspect) {
  std::array<float, 2> scale = {1.0f, 1.0f};
  if (!source_width || !source_height || !target_width || !target_height) {
    return scale;
  }
  const float source_aspect = aspect > 0.0f ? aspect : float(source_width) / float(source_height);
  const float target_aspect = float(target_width) / float(target_height);
  if (target_aspect > source_aspect) {
    scale[0] = source_aspect / target_aspect;
  } else {
    scale[1] = target_aspect / source_aspect;
  }
  return scale;
}

bool FramePresent::Init(rhi::Device* device) {
  device_ = device;
  rhi::TextureDesc ramp;
  ramp.width = kGammaRampEntries;
  ramp.height = 1;
  ramp.format = rhi::Format::kRGBA16;
  ramp.name = "gamma ramp";
  gamma_ramp_ = device->CreateTexture(ramp);
  SetGammaRamp(IdentityGammaRamp());
  if (!gamma_ramp_ || !device->GetShader(rhi::Stage::kVertex, "FramePresentVS") || !device->GetShader(rhi::Stage::kFragment, "FramePresentPS") || !device->GetShader(rhi::Stage::kFragment, "FramePresentSamePS")) {
    LogError("frame: could not create the present pass");
    return false;
  }
  return true;
}

void FramePresent::Shutdown() {
  gamma_ramp_ = nullptr;
  device_ = nullptr;
}

void FramePresent::SetGammaRamp(const GammaRamp& ramp) {
  for (uint32_t i = 0; i < kGammaRampEntries; ++i) {
    for (uint32_t channel = 0; channel < 3; ++channel) {
      gamma_texels_[i * 4 + channel] = ramp[channel * kGammaRampEntries + i];
    }
    gamma_texels_[i * 4 + 3] = 0xFFFF;
  }
  gamma_changed_ = true;
}

void FramePresent::UploadRamp(rhi::CommandList* commands) {
  if (gamma_changed_ && gamma_ramp_) {
    commands->UploadTexture({gamma_ramp_.get()}, rhi::BytesOf(gamma_texels_));
    gamma_changed_ = false;
  }
}

void FramePresent::Draw(rhi::CommandList* commands, const rhi::RenderPassDesc& target, rhi::Texture* front, uint32_t front_width, uint32_t front_height, uint32_t target_width, uint32_t target_height, float aspect) {
  if (!device_ || !front) {
    return;
  }
  const std::array<float, 2> scale = PresentFitScale(front_width, front_height, target_width, target_height, aspect);
  const bool same = front->desc.format == rhi::Format::kRGBA8 && front_width == target_width && front_height == target_height && front->desc.width == front_width && front->desc.height == front_height && scale[0] == 1.0f && scale[1] == 1.0f;
  rhi::GraphicsPipelineDesc desc;
  desc.vertex = device_->GetShader(rhi::Stage::kVertex, "FramePresentVS");
  desc.fragment = device_->GetShader(rhi::Stage::kFragment, same ? "FramePresentSamePS" : "FramePresentPS");
  target.TargetFormats(desc);
  const rhi::GraphicsPipeline* pipeline = device_->GetPipeline(desc);
  if (!pipeline) {
    return;
  }
  const PresentConstants constants = {{scale[0], scale[1]}, {0.0f, 0.0f}};
  const rhi::SamplerDesc filter{rhi::Filter::kLinear, rhi::Filter::kLinear, rhi::Filter::kPoint, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge};
  const rhi::Sampler* sampler = device_->GetSampler(filter);
  const rhi::TextureBinding textures[] = {{front, sampler}, {gamma_ramp_.get(), sampler}};

  commands->SetPipeline(pipeline);
  commands->SetViewport({0.0f, 0.0f, float(target_width), float(target_height)});
  commands->SetScissor({0, 0, int32_t(target_width), int32_t(target_height)});
  commands->SetTextures(rhi::Stage::kFragment, 0, textures);
  commands->PushUniforms(rhi::Stage::kVertex, 0, constants);
  commands->Draw(3);
}

}  // namespace detip::native::render::frame
