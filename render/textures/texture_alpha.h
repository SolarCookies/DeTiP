#pragma once

// How see through a texture can be: the lowest alpha its texels hold, read from the installed data as it is uploaded. A
// draw whose textures cannot take it under its alpha test needs no test (models/model_constants.h DrawsPlain).

#include <cstdint>
#include <span>

#include "render/rhi/rhi.h"

namespace detip::native::render {

// The lowest alpha a level's texels can have, 0 to 255, never more than the true one: a block's own bounds stand for its
// texels. 255 for a format without alpha, 0 for one this does not read.
uint8_t LowestAlpha(std::span<const uint8_t> data, rhi::Format format);

}  // namespace detip::native::render
