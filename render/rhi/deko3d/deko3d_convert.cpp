// The interface's descriptions as deko3d's (deko3d_convert.h).

#include "render/rhi/deko3d/deko3d_convert.h"

namespace detip::native::render::rhi::deko3d {

namespace {

// What a format can be used for besides sampling: deko3d's own table of the image formats, which its library checks
// images against in debug builds only and has no function to ask.
constexpr uint8_t kRender = 1;     // a render target
constexpr uint8_t kLoadStore = 2;  // a storage image
constexpr uint8_t kEngine2D = 4;   // copies that scale

struct FormatRow {
  DkImageFormat format = DkImageFormat_None;
  uint8_t uses = 0;
};

FormatRow RowOf(Format format) {
  constexpr uint8_t kAll = kRender | kLoadStore | kEngine2D;
  switch (format) {
    case Format::kRGBA8: return {DkImageFormat_RGBA8_Unorm, kAll};
    case Format::kBGRA8: return {DkImageFormat_BGRA8_Unorm, kAll};
    case Format::kR8: return {DkImageFormat_R8_Unorm, kAll};
    case Format::kRG8: return {DkImageFormat_RG8_Unorm, kAll};
    case Format::kRG8Snorm: return {DkImageFormat_RG8_Snorm, kAll};
    case Format::kBGRA4: return {DkImageFormat_RGBA4_Unorm, 0};  // blue in the red channel's place (SetSwizzle)
    case Format::kB5G6R5: return {DkImageFormat_BGR565_Unorm, kRender | kEngine2D};
    case Format::kRGBA16: return {DkImageFormat_RGBA16_Unorm, kAll};
    case Format::kR32Float: return {DkImageFormat_R32_Float, kAll};
    case Format::kBC1: return {DkImageFormat_RGBA_BC1, 0};
    case Format::kBC2: return {DkImageFormat_RGBA_BC2, 0};
    case Format::kBC3: return {DkImageFormat_RGBA_BC3, 0};
    case Format::kBC4: return {DkImageFormat_R_BC4_Unorm, 0};
    case Format::kBC5: return {DkImageFormat_RG_BC5_Unorm, 0};
    case Format::kD32: return {DkImageFormat_ZF32, kRender};
    case Format::kD32S8: return {DkImageFormat_ZF32_X24S8, kRender};
    case Format::kR16Float: return {DkImageFormat_R16_Float, kAll};
    case Format::kRG16Float: return {DkImageFormat_RG16_Float, kAll};
    case Format::kRGBA16Float: return {DkImageFormat_RGBA16_Float, kAll};
    case Format::kRGB10A2: return {DkImageFormat_RGB10A2_Unorm, kAll};
    case Format::kRG11B10Float: return {DkImageFormat_RG11B10_Float, kAll};
    case Format::kRG32Float: return {DkImageFormat_RG32_Float, kAll};
    case Format::kRGBA32Float: return {DkImageFormat_RGBA32_Float, kAll};
    case Format::kBC7: return {DkImageFormat_RGBA_BC7_Unorm, 0};
    case Format::kASTC4x4: return {DkImageFormat_RGBA_ASTC_4x4, 0};
    case Format::kUnknown:
    case Format::kCount: break;
  }
  return {};
}

}  // namespace

DkImageFormat ToDk(Format format) { return RowOf(format).format; }

DkImageType ToDk(TextureType type) {
  switch (type) {
    case TextureType::kCube: return DkImageType_Cubemap;
    case TextureType::k2DArray: return DkImageType_2DArray;
    case TextureType::k3D: return DkImageType_3D;
    case TextureType::k2D: break;
  }
  return DkImageType_2D;
}

bool FormatSupports(Format format, TextureType type, uint8_t usage) {
  const FormatRow row = RowOf(format);
  if (row.format == DkImageFormat_None) {
    return false;
  }
  const FormatInfo& info = InfoOf(format);
  if (type == TextureType::k3D && (info.depth || info.block_edge != 1 || (usage & (kUsageColourTarget | kUsageDepthTarget)))) {
    return false;
  }
  if ((usage & kUsageColourTarget) && (info.depth || !(row.uses & kRender))) {
    return false;
  }
  if ((usage & kUsageDepthTarget) && !info.depth) {
    return false;
  }
  return !(usage & (kUsageStorageRead | kUsageStorageWrite)) || (row.uses & kLoadStore);
}

uint32_t ImageFlagsOf(Format format, TextureType type, uint8_t usage) {
  uint32_t flags = 0;
  flags |= usage & (kUsageColourTarget | kUsageDepthTarget) ? DkImageFlags_UsageRender : 0;
  flags |= usage & (kUsageStorageRead | kUsageStorageWrite) ? DkImageFlags_UsageLoadStore : 0;
  flags |= type != TextureType::k3D && (RowOf(format).uses & kEngine2D) ? DkImageFlags_Usage2DEngine : 0;
  return flags;
}

bool CanBlit(Format to, Format from) { return (RowOf(to).uses & RowOf(from).uses & kEngine2D) != 0; }

void SetSwizzle(DkImageView& view, Format format) {
  if (format == Format::kBGRA4) {
    view.swizzle[0] = DkImageSwizzle_Blue;
    view.swizzle[2] = DkImageSwizzle_Red;
  }
}

DkStage ToDk(Stage stage) {
  switch (stage) {
    case Stage::kVertex: return DkStage_Vertex;
    case Stage::kCompute: return DkStage_Compute;
    case Stage::kFragment: break;
  }
  return DkStage_Fragment;
}

DkCompareOp ToDk(Compare compare) {
  switch (compare) {
    case Compare::kNever: return DkCompareOp_Never;
    case Compare::kLess: return DkCompareOp_Less;
    case Compare::kEqual: return DkCompareOp_Equal;
    case Compare::kLessEqual: return DkCompareOp_Lequal;
    case Compare::kGreater: return DkCompareOp_Greater;
    case Compare::kNotEqual: return DkCompareOp_NotEqual;
    case Compare::kGreaterEqual: return DkCompareOp_Gequal;
    case Compare::kAlways: break;
  }
  return DkCompareOp_Always;
}

DkStencilOp ToDk(StencilOp op) {
  switch (op) {
    case StencilOp::kZero: return DkStencilOp_Zero;
    case StencilOp::kReplace: return DkStencilOp_Replace;
    case StencilOp::kIncrementClamp: return DkStencilOp_Incr;
    case StencilOp::kDecrementClamp: return DkStencilOp_Decr;
    case StencilOp::kInvert: return DkStencilOp_Invert;
    case StencilOp::kIncrementWrap: return DkStencilOp_IncrWrap;
    case StencilOp::kDecrementWrap: return DkStencilOp_DecrWrap;
    case StencilOp::kKeep: break;
  }
  return DkStencilOp_Keep;
}

DkBlendFactor ToDk(BlendFactor factor) {
  switch (factor) {
    case BlendFactor::kZero: return DkBlendFactor_Zero;
    case BlendFactor::kOne: return DkBlendFactor_One;
    case BlendFactor::kSrcColour: return DkBlendFactor_SrcColor;
    case BlendFactor::kInvSrcColour: return DkBlendFactor_InvSrcColor;
    case BlendFactor::kDstColour: return DkBlendFactor_DstColor;
    case BlendFactor::kInvDstColour: return DkBlendFactor_InvDstColor;
    case BlendFactor::kSrcAlpha: return DkBlendFactor_SrcAlpha;
    case BlendFactor::kInvSrcAlpha: return DkBlendFactor_InvSrcAlpha;
    case BlendFactor::kDstAlpha: return DkBlendFactor_DstAlpha;
    case BlendFactor::kInvDstAlpha: return DkBlendFactor_InvDstAlpha;
    case BlendFactor::kConstant: return DkBlendFactor_ConstColor;
    case BlendFactor::kInvConstant: return DkBlendFactor_InvConstColor;
    case BlendFactor::kSrcAlphaSaturate: return DkBlendFactor_SrcAlphaSaturate;
  }
  return DkBlendFactor_One;
}

DkBlendOp ToDk(BlendOp op) {
  switch (op) {
    case BlendOp::kSubtract: return DkBlendOp_Sub;
    case BlendOp::kReverseSubtract: return DkBlendOp_RevSub;
    case BlendOp::kMin: return DkBlendOp_Min;
    case BlendOp::kMax: return DkBlendOp_Max;
    case BlendOp::kAdd: break;
  }
  return DkBlendOp_Add;
}

DkPrimitive ToDk(Primitive primitive) {
  switch (primitive) {
    case Primitive::kTriangleStrip: return DkPrimitive_TriangleStrip;
    case Primitive::kLineList: return DkPrimitive_Lines;
    case Primitive::kLineStrip: return DkPrimitive_LineStrip;
    case Primitive::kPointList: return DkPrimitive_Points;
    case Primitive::kTriangleList: break;
  }
  return DkPrimitive_Triangles;
}

DkWrapMode ToDk(Address address) {
  switch (address) {
    case Address::kMirror: return DkWrapMode_MirroredRepeat;
    case Address::kClampToEdge: return DkWrapMode_ClampToEdge;
    case Address::kClampToBorder: return DkWrapMode_ClampToBorder;  // the shaders' own border agrees with it (rhi.h)
    case Address::kWrap: break;
  }
  return DkWrapMode_Repeat;
}

DkSampler ToDk(const SamplerDesc& desc) {
  DkSampler sampler;
  dkSamplerDefaults(&sampler);
  sampler.minFilter = desc.min == Filter::kLinear ? DkFilter_Linear : DkFilter_Nearest;
  sampler.magFilter = desc.mag == Filter::kLinear ? DkFilter_Linear : DkFilter_Nearest;
  sampler.mipFilter = desc.mip == Filter::kLinear ? DkMipFilter_Linear : DkMipFilter_Nearest;
  sampler.wrapMode[0] = ToDk(desc.u);
  sampler.wrapMode[1] = ToDk(desc.v);
  sampler.wrapMode[2] = ToDk(desc.w);
  for (auto& channel : sampler.borderColor) {
    channel.value_f = desc.white_border ? 1.0f : 0.0f;
  }
  return sampler;
}

DkVtxAttribState ToDk(const VertexAttribute& attribute) {
  DkVtxAttribState state = {};
  state.bufferId = attribute.buffer;
  state.offset = attribute.offset;
  const auto set = [&state](DkVtxAttribSize size, DkVtxAttribType type) {
    state.size = size;
    state.type = type;
  };
  switch (attribute.format) {
    case VertexFormat::kFloat: set(DkVtxAttribSize_1x32, DkVtxAttribType_Float); break;
    case VertexFormat::kFloat2: set(DkVtxAttribSize_2x32, DkVtxAttribType_Float); break;
    case VertexFormat::kFloat3: set(DkVtxAttribSize_3x32, DkVtxAttribType_Float); break;
    case VertexFormat::kFloat4: set(DkVtxAttribSize_4x32, DkVtxAttribType_Float); break;
    case VertexFormat::kUByte4Norm: set(DkVtxAttribSize_4x8, DkVtxAttribType_Unorm); break;
    case VertexFormat::kUByte4: set(DkVtxAttribSize_4x8, DkVtxAttribType_Uint); break;
    case VertexFormat::kUInt: set(DkVtxAttribSize_1x32, DkVtxAttribType_Uint); break;
    case VertexFormat::kUInt2: set(DkVtxAttribSize_2x32, DkVtxAttribType_Uint); break;
    case VertexFormat::kUInt3: set(DkVtxAttribSize_3x32, DkVtxAttribType_Uint); break;
    case VertexFormat::kUInt4: set(DkVtxAttribSize_4x32, DkVtxAttribType_Uint); break;
  }
  return state;
}

DkVtxBufferState ToDk(const VertexBufferLayout& layout) { return {layout.stride, layout.per_instance ? 1u : 0u}; }

DkRasterizerState ToDk(const RasterState& raster) {
  DkRasterizerState state;
  dkRasterizerStateDefaults(&state);
  state.cullMode = raster.cull == CullMode::kFront ? DkFace_Front : raster.cull == CullMode::kBack ? DkFace_Back : DkFace_None;
  // As seen on the target, whose first row is at the top: deko3d means the same with its default flags.
  state.frontFace = raster.front == FrontFace::kClockwise ? DkFrontFace_CW : DkFrontFace_CCW;
  state.provokingVertex = DkProvokingVertex_First;
  state.depthBiasEnableMask = raster.depth_bias != 0.0f || raster.slope_bias != 0.0f ? DkPolygonFlag_All : 0;
  return state;
}

DkDepthStencilState ToDk(const DepthStencilState& state) {
  DkDepthStencilState out;
  dkDepthStencilStateDefaults(&out);
  out.depthTestEnable = state.depth_test;
  out.depthWriteEnable = state.depth_test && state.depth_write;
  out.stencilTestEnable = state.stencil;
  out.depthCompareOp = ToDk(state.depth_compare);
  out.stencilFrontFailOp = ToDk(state.front.fail);
  out.stencilFrontPassOp = ToDk(state.front.pass);
  out.stencilFrontDepthFailOp = ToDk(state.front.depth_fail);
  out.stencilFrontCompareOp = ToDk(state.front.compare);
  out.stencilBackFailOp = ToDk(state.back.fail);
  out.stencilBackPassOp = ToDk(state.back.pass);
  out.stencilBackDepthFailOp = ToDk(state.back.depth_fail);
  out.stencilBackCompareOp = ToDk(state.back.compare);
  return out;
}

DkBlendState ToDk(const BlendTarget& blend) {
  DkBlendState state;
  dkBlendStateDefaults(&state);
  dkBlendStateSetOps(&state, ToDk(blend.op), ToDk(blend.op_alpha));
  dkBlendStateSetFactors(&state, ToDk(blend.src), ToDk(blend.dst), ToDk(blend.src_alpha), ToDk(blend.dst_alpha));
  return state;
}

std::vector<uint32_t> AlphaBlendCommands(std::span<const DkBlendState> states) {
  // The 3D engine's register for target 0, eight registers a target, and the command that writes one register, as
  // dkCmdBufBindBlendStates encodes them. DkBlendFactor's sixth bit stands for the constant colour's factors, which the
  // engine knows by OpenGL's numbers.
  constexpr uint32_t kAlphaDestinationFactor = 0x786;
  constexpr uint32_t kRegistersPerTarget = 8;
  constexpr uint32_t kWriteOneRegister = 0x20010000;
  constexpr uint32_t kConstantFactor = 0x20;
  constexpr uint32_t kOpenGlFactors = 0xC000;
  std::vector<uint32_t> commands;
  for (size_t i = 0; i < states.size(); ++i) {
    if (states[i].dstAlphaBlendFactor != states[i].dstColorBlendFactor) {
      const uint32_t factor = states[i].dstAlphaBlendFactor;
      commands.push_back(kWriteOneRegister | (kAlphaDestinationFactor + uint32_t(i) * kRegistersPerTarget));
      commands.push_back((factor & (kConstantFactor - 1)) | (factor & kConstantFactor ? kOpenGlFactors : 0));
    }
  }
  return commands;
}

}  // namespace detip::native::render::rhi::deko3d
