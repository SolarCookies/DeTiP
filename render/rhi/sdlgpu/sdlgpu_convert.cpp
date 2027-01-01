// The interface's descriptions as SDL GPU's (sdlgpu_convert.h).

#include "render/rhi/sdlgpu/sdlgpu_convert.h"

namespace detip::native::render::rhi::sdlgpu {

SDL_GPUTextureFormat ToSdl(Format format) {
  switch (format) {
    case Format::kRGBA8: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case Format::kBGRA8: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    case Format::kR8: return SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    case Format::kRG8: return SDL_GPU_TEXTUREFORMAT_R8G8_UNORM;
    case Format::kRG8Snorm: return SDL_GPU_TEXTUREFORMAT_R8G8_SNORM;
    case Format::kBGRA4: return SDL_GPU_TEXTUREFORMAT_B4G4R4A4_UNORM;
    case Format::kB5G6R5: return SDL_GPU_TEXTUREFORMAT_B5G6R5_UNORM;
    case Format::kRGBA16: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM;
    case Format::kR32Float: return SDL_GPU_TEXTUREFORMAT_R32_FLOAT;
    case Format::kBC1: return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
    case Format::kBC2: return SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
    case Format::kBC3: return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
    case Format::kBC4: return SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM;
    case Format::kBC5: return SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM;
    case Format::kD32: return SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    case Format::kD32S8: return SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT;
    case Format::kR16Float: return SDL_GPU_TEXTUREFORMAT_R16_FLOAT;
    case Format::kRG16Float: return SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
    case Format::kRGBA16Float: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case Format::kRGB10A2: return SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM;
    case Format::kRG11B10Float: return SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT;
    case Format::kRG32Float: return SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT;
    case Format::kRGBA32Float: return SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    case Format::kBC7: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM;
    case Format::kASTC4x4: return SDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM;
    case Format::kUnknown:
    case Format::kCount: break;
  }
  return SDL_GPU_TEXTUREFORMAT_INVALID;
}

Format FromSdl(SDL_GPUTextureFormat format) {
  for (uint32_t f = 1; f < uint32_t(Format::kCount); ++f) {
    if (ToSdl(Format(f)) == format) {
      return Format(f);
    }
  }
  return Format::kUnknown;
}

SDL_GPUVertexElementFormat ToSdl(VertexFormat format) {
  switch (format) {
    case VertexFormat::kFloat: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT;
    case VertexFormat::kFloat2: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    case VertexFormat::kFloat3: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    case VertexFormat::kFloat4: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    case VertexFormat::kUByte4Norm: return SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
    case VertexFormat::kUByte4: return SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4;
    case VertexFormat::kUInt: return SDL_GPU_VERTEXELEMENTFORMAT_UINT;
    case VertexFormat::kUInt2: return SDL_GPU_VERTEXELEMENTFORMAT_UINT2;
    case VertexFormat::kUInt3: return SDL_GPU_VERTEXELEMENTFORMAT_UINT3;
    case VertexFormat::kUInt4: return SDL_GPU_VERTEXELEMENTFORMAT_UINT4;
  }
  return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
}

SDL_GPUCompareOp ToSdl(Compare compare) {
  switch (compare) {
    case Compare::kNever: return SDL_GPU_COMPAREOP_NEVER;
    case Compare::kLess: return SDL_GPU_COMPAREOP_LESS;
    case Compare::kEqual: return SDL_GPU_COMPAREOP_EQUAL;
    case Compare::kLessEqual: return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    case Compare::kGreater: return SDL_GPU_COMPAREOP_GREATER;
    case Compare::kNotEqual: return SDL_GPU_COMPAREOP_NOT_EQUAL;
    case Compare::kGreaterEqual: return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    case Compare::kAlways: return SDL_GPU_COMPAREOP_ALWAYS;
  }
  return SDL_GPU_COMPAREOP_ALWAYS;
}

SDL_GPUStencilOp ToSdl(StencilOp op) {
  switch (op) {
    case StencilOp::kKeep: return SDL_GPU_STENCILOP_KEEP;
    case StencilOp::kZero: return SDL_GPU_STENCILOP_ZERO;
    case StencilOp::kReplace: return SDL_GPU_STENCILOP_REPLACE;
    case StencilOp::kIncrementClamp: return SDL_GPU_STENCILOP_INCREMENT_AND_CLAMP;
    case StencilOp::kDecrementClamp: return SDL_GPU_STENCILOP_DECREMENT_AND_CLAMP;
    case StencilOp::kInvert: return SDL_GPU_STENCILOP_INVERT;
    case StencilOp::kIncrementWrap: return SDL_GPU_STENCILOP_INCREMENT_AND_WRAP;
    case StencilOp::kDecrementWrap: return SDL_GPU_STENCILOP_DECREMENT_AND_WRAP;
  }
  return SDL_GPU_STENCILOP_KEEP;
}

SDL_GPUBlendFactor ToSdl(BlendFactor factor) {
  switch (factor) {
    case BlendFactor::kZero: return SDL_GPU_BLENDFACTOR_ZERO;
    case BlendFactor::kOne: return SDL_GPU_BLENDFACTOR_ONE;
    case BlendFactor::kSrcColour: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case BlendFactor::kInvSrcColour: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case BlendFactor::kDstColour: return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case BlendFactor::kInvDstColour: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    case BlendFactor::kSrcAlpha: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case BlendFactor::kInvSrcAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::kDstAlpha: return SDL_GPU_BLENDFACTOR_DST_ALPHA;
    case BlendFactor::kInvDstAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
    case BlendFactor::kConstant: return SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
    case BlendFactor::kInvConstant: return SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR;
    case BlendFactor::kSrcAlphaSaturate: return SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE;
  }
  return SDL_GPU_BLENDFACTOR_ONE;
}

SDL_GPUBlendOp ToSdl(BlendOp op) {
  switch (op) {
    case BlendOp::kAdd: return SDL_GPU_BLENDOP_ADD;
    case BlendOp::kSubtract: return SDL_GPU_BLENDOP_SUBTRACT;
    case BlendOp::kReverseSubtract: return SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    case BlendOp::kMin: return SDL_GPU_BLENDOP_MIN;
    case BlendOp::kMax: return SDL_GPU_BLENDOP_MAX;
  }
  return SDL_GPU_BLENDOP_ADD;
}

SDL_GPUFilter ToSdl(Filter filter) {
  return filter == Filter::kLinear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
}

SDL_GPUSamplerAddressMode ToSdl(Address address) {
  switch (address) {
    case Address::kWrap: return SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    case Address::kMirror: return SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT;
    case Address::kClampToEdge:
    case Address::kClampToBorder: return SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;  // SDL GPU has no border colour
  }
  return SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
}

SDL_GPUPrimitiveType ToSdl(Primitive primitive) {
  switch (primitive) {
    case Primitive::kTriangleList: return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    case Primitive::kTriangleStrip: return SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    case Primitive::kLineList: return SDL_GPU_PRIMITIVETYPE_LINELIST;
    case Primitive::kLineStrip: return SDL_GPU_PRIMITIVETYPE_LINESTRIP;
    case Primitive::kPointList: return SDL_GPU_PRIMITIVETYPE_POINTLIST;
  }
  return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
}

SDL_GPUCullMode ToSdl(CullMode cull) {
  switch (cull) {
    case CullMode::kNone: return SDL_GPU_CULLMODE_NONE;
    case CullMode::kFront: return SDL_GPU_CULLMODE_FRONT;
    case CullMode::kBack: return SDL_GPU_CULLMODE_BACK;
  }
  return SDL_GPU_CULLMODE_NONE;
}

SDL_GPUFrontFace ToSdl(FrontFace front) {
  return front == FrontFace::kClockwise ? SDL_GPU_FRONTFACE_CLOCKWISE : SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
}

SDL_GPULoadOp ToSdl(LoadOp load) {
  switch (load) {
    case LoadOp::kLoad: return SDL_GPU_LOADOP_LOAD;
    case LoadOp::kClear: return SDL_GPU_LOADOP_CLEAR;
    case LoadOp::kDontCare: return SDL_GPU_LOADOP_DONT_CARE;
  }
  return SDL_GPU_LOADOP_LOAD;
}

SDL_GPUTextureType ToSdl(TextureType type) {
  switch (type) {
    case TextureType::k2D: return SDL_GPU_TEXTURETYPE_2D;
    case TextureType::kCube: return SDL_GPU_TEXTURETYPE_CUBE;
    case TextureType::k2DArray: return SDL_GPU_TEXTURETYPE_2D_ARRAY;
    case TextureType::k3D: return SDL_GPU_TEXTURETYPE_3D;
  }
  return SDL_GPU_TEXTURETYPE_2D;
}

SDL_GPUTextureUsageFlags TextureUsageToSdl(uint8_t usage) {
  SDL_GPUTextureUsageFlags flags = 0;
  flags |= usage & kUsageSampled ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0;
  flags |= usage & kUsageColourTarget ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0;
  flags |= usage & kUsageDepthTarget ? SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET : 0;
  flags |= usage & kUsageStorageRead ? SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ : 0;
  flags |= usage & kUsageStorageWrite ? SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE : 0;
  return flags;
}

SDL_GPUBufferUsageFlags BufferUsageToSdl(uint8_t usage) {
  SDL_GPUBufferUsageFlags flags = 0;
  flags |= usage & kUsageVertex ? SDL_GPU_BUFFERUSAGE_VERTEX : 0;
  flags |= usage & kUsageIndex ? SDL_GPU_BUFFERUSAGE_INDEX : 0;
  flags |= usage & kUsageStorage ? SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ : 0;
  flags |= usage & kUsageIndirect ? SDL_GPU_BUFFERUSAGE_INDIRECT : 0;
  flags |= usage & kUsageComputeWrite ? SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE : 0;
  flags |= usage & kUsageRayInput ? SDL_GPU_BUFFERUSAGE_ACCELERATION_STRUCTURE_INPUT : 0;
  return flags;
}

SDL_GPUStencilOpState ToSdl(const StencilFace& face) {
  SDL_GPUStencilOpState state = {};
  state.fail_op = ToSdl(face.fail);
  state.pass_op = ToSdl(face.pass);
  state.depth_fail_op = ToSdl(face.depth_fail);
  state.compare_op = ToSdl(face.compare);
  return state;
}

SDL_GPUColorTargetBlendState ToSdl(const BlendTarget& blend) {
  SDL_GPUColorTargetBlendState state = {};
  state.enable_blend = blend.enable;
  state.src_color_blendfactor = ToSdl(blend.src);
  state.dst_color_blendfactor = ToSdl(blend.dst);
  state.color_blend_op = ToSdl(blend.op);
  state.src_alpha_blendfactor = ToSdl(blend.src_alpha);
  state.dst_alpha_blendfactor = ToSdl(blend.dst_alpha);
  state.alpha_blend_op = ToSdl(blend.op_alpha);
  state.enable_color_write_mask = true;
  state.color_write_mask = SDL_GPUColorComponentFlags(blend.write_mask & kWriteAll);
  return state;
}

}  // namespace detip::native::render::rhi::sdlgpu
