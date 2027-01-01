#pragma once

// The interface's descriptions as deko3d's (rhi.h to deko3d.h), one function a kind.

#include <cstdint>
#include <span>
#include <vector>

#include <deko3d.h>

#include "render/rhi/rhi.h"

namespace detip::native::render::rhi::deko3d {

// ---- Images ----

DkImageFormat ToDk(Format format);
DkImageType ToDk(TextureType type);
// Whether a texture of the format and type can be made for these uses (TextureDesc::usage bits).
bool FormatSupports(Format format, TextureType type, uint8_t usage);
// DkImageFlags for a texture with these uses: its uses, and the 2D engine (blits) wherever the format allows it.
uint32_t ImageFlagsOf(Format format, TextureType type, uint8_t usage);
// Whether BlitTexture can scale between textures of these formats.
bool CanBlit(Format to, Format from);
// The order of a format's channels as the shaders sample them, where deko3d's format has another.
void SetSwizzle(DkImageView& view, Format format);

// ---- State ----

DkStage ToDk(Stage stage);
DkCompareOp ToDk(Compare compare);
DkStencilOp ToDk(StencilOp op);
DkBlendFactor ToDk(BlendFactor factor);
DkBlendOp ToDk(BlendOp op);
DkPrimitive ToDk(Primitive primitive);
DkWrapMode ToDk(Address address);
DkSampler ToDk(const SamplerDesc& desc);
DkVtxAttribState ToDk(const VertexAttribute& attribute);
DkVtxBufferState ToDk(const VertexBufferLayout& layout);
DkRasterizerState ToDk(const RasterState& raster);
DkDepthStencilState ToDk(const DepthStencilState& state);
DkBlendState ToDk(const BlendTarget& blend);

// The commands (for dkCmdBufReplayCmds) to follow dkCmdBufBindBlendStates with these states: deko3d 0.5.0 sets a
// target's alpha destination factor to its colour destination factor. One register each, where the two differ.
std::vector<uint32_t> AlphaBlendCommands(std::span<const DkBlendState> states);

}  // namespace detip::native::render::rhi::deko3d
