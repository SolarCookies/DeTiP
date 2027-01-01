#pragma once

// The game's block compressed textures (BC1 to BC5) on a GPU that cannot read them, as many phones cannot: each 4 x 4
// block turned into one of a format the GPU has, when the texture is uploaded (docs/native_android.md, Textures).
//
// BC1, BC2 and BC3 become ASTC 4x4, whose blocks hold two end colours and a weight a texel as theirs do: the colours
// carry over, and a block's alpha is only rounded where both it and the colour change inside the block. BC4 and BC5
// become plain R8 and RG8, exactly the values a GPU decodes.

#include <cstdint>
#include <span>
#include <vector>

#include "render/rhi/rhi.h"

namespace detip::native::render::rhi {

// The format a block compressed format is turned into; the format itself where there is nothing to turn.
Format TranscodedFormat(Format format);

// The same region's texels in TranscodedFormat(format): `data` holds the rows of blocks of `width` x `height` texels.
std::vector<uint8_t> Transcode(Format format, uint32_t width, uint32_t height, std::span<const uint8_t> data);

}  // namespace detip::native::render::rhi
