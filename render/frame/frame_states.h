#pragma once

// The draw state records carry (render_types.h: BlendState, DepthState, StencilState) as the interface's pipeline state
// (rhi.h). The game's state structs are named after the Direct3D 9 render states; these are the API neutral ones a
// pipeline is made of.

#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

rhi::BlendFactor BlendFactorOf(Blend blend);
rhi::BlendOp BlendOpOf(BlendOp op);
rhi::Compare CompareOf(Compare compare);
rhi::StencilOp StencilOpOf(StencilOp op);

// A colour target's blend, write mask included.
rhi::BlendTarget BlendTargetOf(const BlendState& blend);
// Depth test, write, compare and the stencil test on both faces. Depth bias goes in the raster state (RasterOf).
rhi::DepthStencilState DepthStencilOf(const DepthState& depth, const StencilState& stencil);
// The raster state a depth state's bias asks for, on top of `raster`.
rhi::RasterState RasterOf(const DepthState& depth, rhi::RasterState raster);

// The commonest blends: alpha over (SRCALPHA, INVSRCALPHA) with the alpha channel ONE, ONE as the game's transparent
// passes set it, and additive (ONE, ONE).
rhi::BlendTarget AlphaBlendTarget();
rhi::BlendTarget AdditiveBlendTarget();

}  // namespace detip::native::render::frame
