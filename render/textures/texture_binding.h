#pragma once

// A texture as a pass hands it to a shader slot (rhi.h, TextureBinding): the texture and the sampler its Sampling asks
// for, from whichever texture a TextureRef names (an installed texture, a target), or the kind's null texture.

#include <cstdint>

#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render {

struct TextureBinding {
  const rhi::Texture* texture = nullptr;  // the kind's null texture when there is none
  const rhi::Sampler* sampler = nullptr;
  TextureKind kind = TextureKind::k2D;
  uint32_t width = 0, height = 0;  // the texture's true size in texels
  uint8_t lowest_alpha = 0;        // no texel's alpha is less (texture_alpha.h); 0 where that is not known
  uint32_t revision = 0;           // counts what the texture was made of, for one that changes under its id (a pattern's picture)
  bool found = false;              // false when the null texture stands in

  // The pair a slot takes.
  rhi::TextureBinding slot() const { return {texture, sampler}; }
};

}  // namespace detip::native::render
