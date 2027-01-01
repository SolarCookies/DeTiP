#include "render/rhi/gl/gl_convert.h"

// EXT_texture_compression_s3tc and KHR_texture_compression_astc_ldr are extensions glcorearb.h does not carry.
#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif
#ifndef GL_COMPRESSED_RGBA_ASTC_4x4_KHR
#define GL_COMPRESSED_RGBA_ASTC_4x4_KHR 0x93B0
#endif

namespace detip::native::render::rhi::gl {

TextureFormat ToGl(Format format) {
  switch (format) {
    case Format::kRGBA8: return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE};
    case Format::kBGRA8: return {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE};
    case Format::kR8: return {GL_R8, GL_RED, GL_UNSIGNED_BYTE};
    case Format::kRG8: return {GL_RG8, GL_RG, GL_UNSIGNED_BYTE};
    case Format::kRG8Snorm: return {GL_RG8_SNORM, GL_RG, GL_BYTE};
    // B in the low 4 bits, then G, R and A: GL_BGRA's components from the lowest bits up.
    case Format::kBGRA4: return {GL_RGBA4, GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4_REV};
    // R in the high 5 bits, B in the low 5: GL_RGB's first component in the highest bits.
    case Format::kB5G6R5: return {GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5};
    case Format::kRGBA16: return {GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT};
    case Format::kR32Float: return {GL_R32F, GL_RED, GL_FLOAT};
    case Format::kBC1: return {GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 0, 0, true};
    case Format::kBC2: return {GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 0, 0, true};
    case Format::kBC3: return {GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 0, 0, true};
    case Format::kBC4: return {GL_COMPRESSED_RED_RGTC1, 0, 0, true};
    case Format::kBC5: return {GL_COMPRESSED_RG_RGTC2, 0, 0, true};
    case Format::kD32: return {GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT};
    case Format::kD32S8: return {GL_DEPTH32F_STENCIL8, GL_DEPTH_STENCIL, GL_FLOAT_32_UNSIGNED_INT_24_8_REV};
    case Format::kR16Float: return {GL_R16F, GL_RED, GL_HALF_FLOAT};
    case Format::kRG16Float: return {GL_RG16F, GL_RG, GL_HALF_FLOAT};
    case Format::kRGBA16Float: return {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT};
    case Format::kRGB10A2: return {GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV};
    case Format::kRG11B10Float: return {GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV};
    case Format::kRG32Float: return {GL_RG32F, GL_RG, GL_FLOAT};
    case Format::kRGBA32Float: return {GL_RGBA32F, GL_RGBA, GL_FLOAT};
    case Format::kBC7: return {GL_COMPRESSED_RGBA_BPTC_UNORM, 0, 0, true};
    case Format::kASTC4x4: return {GL_COMPRESSED_RGBA_ASTC_4x4_KHR, 0, 0, true};
    case Format::kUnknown:
    case Format::kCount: break;
  }
  return {};
}

GLenum TargetOf(TextureType type) {
  switch (type) {
    case TextureType::kCube: return GL_TEXTURE_CUBE_MAP;
    case TextureType::k2DArray: return GL_TEXTURE_2D_ARRAY;
    case TextureType::k3D: return GL_TEXTURE_3D;
    case TextureType::k2D: break;
  }
  return GL_TEXTURE_2D;
}

AttributeFormat ToGl(VertexFormat format) {
  switch (format) {
    case VertexFormat::kFloat: return {1, GL_FLOAT};
    case VertexFormat::kFloat2: return {2, GL_FLOAT};
    case VertexFormat::kFloat3: return {3, GL_FLOAT};
    case VertexFormat::kFloat4: return {4, GL_FLOAT};
    case VertexFormat::kUByte4Norm: return {4, GL_UNSIGNED_BYTE, GL_TRUE};
    case VertexFormat::kUByte4: return {4, GL_UNSIGNED_BYTE, GL_FALSE, true};
    case VertexFormat::kUInt: return {1, GL_UNSIGNED_INT, GL_FALSE, true};
    case VertexFormat::kUInt2: return {2, GL_UNSIGNED_INT, GL_FALSE, true};
    case VertexFormat::kUInt3: return {3, GL_UNSIGNED_INT, GL_FALSE, true};
    case VertexFormat::kUInt4: return {4, GL_UNSIGNED_INT, GL_FALSE, true};
  }
  return {};
}

GLenum ToGl(Compare compare) {
  switch (compare) {
    case Compare::kNever: return GL_NEVER;
    case Compare::kLess: return GL_LESS;
    case Compare::kEqual: return GL_EQUAL;
    case Compare::kLessEqual: return GL_LEQUAL;
    case Compare::kGreater: return GL_GREATER;
    case Compare::kNotEqual: return GL_NOTEQUAL;
    case Compare::kGreaterEqual: return GL_GEQUAL;
    case Compare::kAlways: break;
  }
  return GL_ALWAYS;
}

GLenum ToGl(StencilOp op) {
  switch (op) {
    case StencilOp::kZero: return GL_ZERO;
    case StencilOp::kReplace: return GL_REPLACE;
    case StencilOp::kIncrementClamp: return GL_INCR;
    case StencilOp::kDecrementClamp: return GL_DECR;
    case StencilOp::kInvert: return GL_INVERT;
    case StencilOp::kIncrementWrap: return GL_INCR_WRAP;
    case StencilOp::kDecrementWrap: return GL_DECR_WRAP;
    case StencilOp::kKeep: break;
  }
  return GL_KEEP;
}

GLenum ToGl(BlendFactor factor) {
  switch (factor) {
    case BlendFactor::kZero: return GL_ZERO;
    case BlendFactor::kOne: return GL_ONE;
    case BlendFactor::kSrcColour: return GL_SRC_COLOR;
    case BlendFactor::kInvSrcColour: return GL_ONE_MINUS_SRC_COLOR;
    case BlendFactor::kDstColour: return GL_DST_COLOR;
    case BlendFactor::kInvDstColour: return GL_ONE_MINUS_DST_COLOR;
    case BlendFactor::kSrcAlpha: return GL_SRC_ALPHA;
    case BlendFactor::kInvSrcAlpha: return GL_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::kDstAlpha: return GL_DST_ALPHA;
    case BlendFactor::kInvDstAlpha: return GL_ONE_MINUS_DST_ALPHA;
    case BlendFactor::kConstant: return GL_CONSTANT_COLOR;
    case BlendFactor::kInvConstant: return GL_ONE_MINUS_CONSTANT_COLOR;
    case BlendFactor::kSrcAlphaSaturate: return GL_SRC_ALPHA_SATURATE;
  }
  return GL_ONE;
}

GLenum ToGl(BlendOp op) {
  switch (op) {
    case BlendOp::kSubtract: return GL_FUNC_SUBTRACT;
    case BlendOp::kReverseSubtract: return GL_FUNC_REVERSE_SUBTRACT;
    case BlendOp::kMin: return GL_MIN;
    case BlendOp::kMax: return GL_MAX;
    case BlendOp::kAdd: break;
  }
  return GL_FUNC_ADD;
}

GLenum ToGl(Address address) {
  switch (address) {
    case Address::kMirror: return GL_MIRRORED_REPEAT;
    case Address::kClampToEdge: return GL_CLAMP_TO_EDGE;
    case Address::kClampToBorder: return GL_CLAMP_TO_BORDER;  // the shaders' own border agrees with it (rhi.h)
    case Address::kWrap: break;
  }
  return GL_REPEAT;
}

GLenum ToGl(Primitive primitive) {
  switch (primitive) {
    case Primitive::kTriangleStrip: return GL_TRIANGLE_STRIP;
    case Primitive::kLineList: return GL_LINES;
    case Primitive::kLineStrip: return GL_LINE_STRIP;
    case Primitive::kPointList: return GL_POINTS;
    case Primitive::kTriangleList: break;
  }
  return GL_TRIANGLES;
}

GLenum MinFilterOf(const SamplerDesc& desc) {
  if (desc.min == Filter::kLinear) {
    return desc.mip == Filter::kLinear ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST;
  }
  return desc.mip == Filter::kLinear ? GL_NEAREST_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST;
}

GLenum FrontFaceOf(FrontFace front) {
  return front == FrontFace::kClockwise ? GL_CCW : GL_CW;
}

}  // namespace detip::native::render::rhi::gl
