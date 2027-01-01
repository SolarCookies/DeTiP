#include "render/frame/frame_bindings.h"

#include <array>

#include "render/render_log.h"

namespace detip::native::render::frame {

namespace {

rhi::Address AddressOf(Address address) {
  switch (address) {
    case Address::kWrap: return rhi::Address::kWrap;
    case Address::kMirror: return rhi::Address::kMirror;
    case Address::kClampToEdge: return rhi::Address::kClampToEdge;
    case Address::kClampToBorder: return rhi::Address::kClampToBorder;
  }
  return rhi::Address::kWrap;
}

rhi::Filter FilterOf(Filter filter) {
  return filter == Filter::kLinear ? rhi::Filter::kLinear : rhi::Filter::kPoint;
}

// A sampling state in eight bits: two for each address, one for each filter and the border's colour.
uint32_t SamplingBits(const Sampling& s) {
  return (uint32_t(s.u) & 3) | (uint32_t(s.v) & 3) << 2 | (uint32_t(s.mag) & 1) << 4 | (uint32_t(s.min) & 1) << 5 | (uint32_t(s.mip) & 1) << 6 | uint32_t(s.white_border) << 7;
}

}  // namespace

rhi::SamplerDesc SamplerOf(const Sampling& sampling) {
  rhi::SamplerDesc desc;
  desc.mag = FilterOf(sampling.mag);
  desc.min = FilterOf(sampling.min);
  desc.mip = FilterOf(sampling.mip);
  desc.u = AddressOf(sampling.u);
  desc.v = AddressOf(sampling.v);
  desc.w = AddressOf(sampling.u);
  desc.white_border = sampling.white_border;
  return desc;
}

uint32_t BorderMode(const Sampling& sampling) {
  const uint32_t u = sampling.u == Address::kClampToBorder ? 1 : 0;
  const uint32_t v = sampling.v == Address::kClampToBorder ? 2 : 0;
  return u | v ? u | v | (sampling.white_border ? 4 : 0) : 0;
}

bool FrameBindings::Init(rhi::Device* device, rhi::CommandList* commands) {
  device_ = device;
  rhi::TextureDesc desc;
  desc.format = rhi::Format::kRGBA8;
  desc.name = "null texture";
  null_2d_ = device->CreateTexture(desc);
  desc.type = rhi::TextureType::kCube;
  desc.name = "null cube";
  null_cube_ = device->CreateTexture(desc);
  if (!null_2d_ || !null_cube_) {
    LogError("frame: could not make the null textures");
    return false;
  }
  constexpr std::array<uint8_t, 4> kOpaqueBlack = {0, 0, 0, 255};
  commands->UploadTexture({null_2d_.get()}, kOpaqueBlack);
  for (uint32_t face = 0; face < 6; ++face) {
    commands->UploadTexture({null_cube_.get(), face}, kOpaqueBlack);
  }
  return true;
}

const rhi::Sampler* FrameBindings::Sampler(const Sampling& sampling) const {
  const rhi::Sampler*& sampler = samplers_[SamplingBits(sampling)];
  if (!sampler) {
    sampler = device_->GetSampler(SamplerOf(sampling));
  }
  return sampler;
}

void FrameBindings::Shutdown() {
  samplers_ = {};
  null_cube_ = nullptr;
  null_2d_ = nullptr;
  device_ = nullptr;
}

rhi::TextureBinding FrameBindings::Slot(const TextureBinding& binding, TextureKind kind) const {
  if (binding.found && binding.kind == kind && binding.texture) {
    return {binding.texture, binding.sampler ? binding.sampler : Sampler(kLinearWrap)};
  }
  return {null_texture(kind), binding.sampler ? binding.sampler : Sampler(kLinearWrap)};
}

}  // namespace detip::native::render::frame
