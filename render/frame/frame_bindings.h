#pragma once

// What every pass binds besides its own textures (docs/native_rhi.md, Binding model): the null textures that fill a
// slot whose texture is missing (opaque black, a 2D one and a cube), and the samplers of the draws' Sampling states.
// It replaces the old bindless tables: textures are bound to shader slots per draw, so nothing needs an index.

#include <array>

#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render::frame {

// The interface's sampler description of a draw's sampling state.
rhi::SamplerDesc SamplerOf(const Sampling& sampling);

// What a shader does itself for a sampling that clamps to the border, which not every backend's samplers can
// (shaders/render_slots.hlsli, Bordered): bit 0 u clamps to the border, bit 1 v does, bit 2 the border is opaque
// white. 0 for a sampling with no border.
uint32_t BorderMode(const Sampling& sampling);

class FrameBindings {
 public:
  // The null textures made and their texels uploaded with the frame `commands` records.
  bool Init(rhi::Device* device, rhi::CommandList* commands);
  void Shutdown();

  const rhi::Texture* null_texture(TextureKind kind) const { return kind == TextureKind::kCube ? null_cube_.get() : null_2d_.get(); }
  // The sampler of a sampling state, looked up by its few bits.
  const rhi::Sampler* Sampler(const Sampling& sampling) const;
  // A slot with no texture: the kind's null texture, sampled linearly and wrapped.
  rhi::TextureBinding Empty(TextureKind kind = TextureKind::k2D) const { return {null_texture(kind), Sampler(kLinearWrap)}; }
  // A slot's binding of a texture, or of the kind's null texture when it was not found.
  rhi::TextureBinding Slot(const TextureBinding& binding, TextureKind kind = TextureKind::k2D) const;

 private:
  rhi::Device* device_ = nullptr;
  mutable std::array<const rhi::Sampler*, 256> samplers_{};  // by SamplingBits
  rhi::TexturePtr null_2d_;
  rhi::TexturePtr null_cube_;
};

}  // namespace detip::native::render::frame
