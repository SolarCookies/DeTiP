#include "render/frame/frame_states.h"

namespace detip::native::render::frame {

rhi::BlendFactor BlendFactorOf(Blend blend) {
  switch (blend) {
    case Blend::kZero: return rhi::BlendFactor::kZero;
    case Blend::kOne: return rhi::BlendFactor::kOne;
    case Blend::kSrcColor: return rhi::BlendFactor::kSrcColour;
    case Blend::kInvSrcColor: return rhi::BlendFactor::kInvSrcColour;
    case Blend::kSrcAlpha: return rhi::BlendFactor::kSrcAlpha;
    case Blend::kInvSrcAlpha: return rhi::BlendFactor::kInvSrcAlpha;
    case Blend::kDestAlpha: return rhi::BlendFactor::kDstAlpha;
    case Blend::kInvDestAlpha: return rhi::BlendFactor::kInvDstAlpha;
    case Blend::kDestColor: return rhi::BlendFactor::kDstColour;
    case Blend::kInvDestColor: return rhi::BlendFactor::kInvDstColour;
    case Blend::kSrcAlphaSat: return rhi::BlendFactor::kSrcAlphaSaturate;
    case Blend::kBlendFactor: return rhi::BlendFactor::kConstant;
    case Blend::kInvBlendFactor: return rhi::BlendFactor::kInvConstant;
  }
  return rhi::BlendFactor::kOne;
}

rhi::BlendOp BlendOpOf(BlendOp op) {
  switch (op) {
    case BlendOp::kAdd: return rhi::BlendOp::kAdd;
    case BlendOp::kSubtract: return rhi::BlendOp::kSubtract;
    case BlendOp::kRevSubtract: return rhi::BlendOp::kReverseSubtract;
    case BlendOp::kMin: return rhi::BlendOp::kMin;
    case BlendOp::kMax: return rhi::BlendOp::kMax;
  }
  return rhi::BlendOp::kAdd;
}

rhi::Compare CompareOf(Compare compare) {
  switch (compare) {
    case Compare::kNever: return rhi::Compare::kNever;
    case Compare::kLess: return rhi::Compare::kLess;
    case Compare::kEqual: return rhi::Compare::kEqual;
    case Compare::kLessEqual: return rhi::Compare::kLessEqual;
    case Compare::kGreater: return rhi::Compare::kGreater;
    case Compare::kNotEqual: return rhi::Compare::kNotEqual;
    case Compare::kGreaterEqual: return rhi::Compare::kGreaterEqual;
    case Compare::kAlways: return rhi::Compare::kAlways;
  }
  return rhi::Compare::kAlways;
}

rhi::StencilOp StencilOpOf(StencilOp op) {
  switch (op) {
    case StencilOp::kKeep: return rhi::StencilOp::kKeep;
    case StencilOp::kZero: return rhi::StencilOp::kZero;
    case StencilOp::kReplace: return rhi::StencilOp::kReplace;
    case StencilOp::kIncrSat: return rhi::StencilOp::kIncrementClamp;
    case StencilOp::kDecrSat: return rhi::StencilOp::kDecrementClamp;
    case StencilOp::kInvert: return rhi::StencilOp::kInvert;
    case StencilOp::kIncr: return rhi::StencilOp::kIncrementWrap;
    case StencilOp::kDecr: return rhi::StencilOp::kDecrementWrap;
  }
  return rhi::StencilOp::kKeep;
}

rhi::BlendTarget BlendTargetOf(const BlendState& blend) {
  rhi::BlendTarget target;
  target.enable = blend.enable;
  target.src = BlendFactorOf(blend.src);
  target.dst = BlendFactorOf(blend.dst);
  target.op = BlendOpOf(blend.op);
  target.src_alpha = BlendFactorOf(blend.separate_alpha ? blend.src_alpha : blend.src);
  target.dst_alpha = BlendFactorOf(blend.separate_alpha ? blend.dst_alpha : blend.dst);
  target.op_alpha = BlendOpOf(blend.separate_alpha ? blend.op_alpha : blend.op);
  target.write_mask = blend.write_mask & kWriteAll;
  return target;
}

rhi::DepthStencilState DepthStencilOf(const DepthState& depth, const StencilState& stencil) {
  rhi::DepthStencilState state;
  state.depth_test = depth.test;
  state.depth_write = depth.write;
  state.depth_compare = CompareOf(depth.func);
  state.stencil = stencil.enable;
  state.read_mask = stencil.read_mask;
  state.write_mask = stencil.write_mask;
  rhi::StencilFace face;
  face.fail = StencilOpOf(stencil.fail);
  face.depth_fail = StencilOpOf(stencil.depth_fail);
  face.pass = StencilOpOf(stencil.pass);
  face.compare = CompareOf(stencil.func);
  state.front = face;
  state.back = face;
  return state;
}

rhi::RasterState RasterOf(const DepthState& depth, rhi::RasterState raster) {
  raster.depth_bias = float(int(depth.bias));
  raster.slope_bias = depth.slope_bias;
  return raster;
}

rhi::BlendTarget AlphaBlendTarget() {
  rhi::BlendTarget target;
  target.enable = true;
  target.src = rhi::BlendFactor::kSrcAlpha;
  target.dst = rhi::BlendFactor::kInvSrcAlpha;
  target.src_alpha = rhi::BlendFactor::kOne;
  target.dst_alpha = rhi::BlendFactor::kOne;
  return target;
}

rhi::BlendTarget AdditiveBlendTarget() {
  rhi::BlendTarget target;
  target.enable = true;
  target.src = rhi::BlendFactor::kOne;
  target.dst = rhi::BlendFactor::kOne;
  target.src_alpha = rhi::BlendFactor::kOne;
  target.dst_alpha = rhi::BlendFactor::kOne;
  return target;
}

}  // namespace detip::native::render::frame
