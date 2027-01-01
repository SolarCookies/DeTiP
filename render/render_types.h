#pragma once

// The renderer's ids and plain records (docs/native_renderer.md 3.3, 3.4 and 4.3): how native modules name textures,
// models, buffers, targets and passes, and the draw state a record carries. Nothing here knows NVRHI or a graphics
// API; the frame (render/frame) turns these into its own objects. Every type is plain data, cheap to copy.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::render {

// An asset's 64 bit id: the type's number in the top 7 bits, a CRC64 of the rest of its name in the low 57
// (docs/native_install.md 3.1).
using Aid = uint64_t;

constexpr uint32_t kAidTypeTexture = 1;
constexpr uint32_t kAidTypeModel = 4;

constexpr uint32_t AidType(Aid aid) { return uint32_t(aid >> 57); }

// Small ids of the renderer's resources. 0 is none.
struct TextureId {
  uint32_t value = 0;
  explicit operator bool() const { return value != 0; }
  friend bool operator==(TextureId, TextureId) = default;
};

struct ModelId {
  uint32_t value = 0;
  explicit operator bool() const { return value != 0; }
  friend bool operator==(ModelId, ModelId) = default;
};

struct BufferId {
  uint32_t value = 0;
  explicit operator bool() const { return value != 0; }
  friend bool operator==(BufferId, BufferId) = default;
};

// How a shader reads a texture: as a 2D texture, a volume or a cube (the slot a draw binds it to is declared as one).
enum class TextureKind : uint8_t { k2D, k3D, kCube };

// The sampler state a draw reads a texture with: the clamp and filter fields the game's draws set on the Xbox 360
// (docs/re/terrain_draw.md 1.2), as named values.
enum class Address : uint8_t { kWrap, kMirror, kClampToEdge, kClampToBorder };
enum class Filter : uint8_t { kPoint, kLinear };

struct Sampling {
  Address u = Address::kWrap;
  Address v = Address::kWrap;
  Filter mag = Filter::kLinear;
  Filter min = Filter::kLinear;
  Filter mip = Filter::kLinear;
  bool white_border = false;  // else the border colour is transparent black

  friend bool operator==(const Sampling&, const Sampling&) = default;
};

constexpr Sampling kLinearWrap{};
constexpr Sampling kLinearClamp{Address::kClampToEdge, Address::kClampToEdge};
constexpr Sampling kMipPoint{Address::kWrap, Address::kWrap, Filter::kLinear, Filter::kLinear, Filter::kPoint};
constexpr Sampling kPointWrap{Address::kWrap, Address::kWrap, Filter::kPoint, Filter::kPoint, Filter::kPoint};
constexpr Sampling kPointClamp{Address::kClampToEdge, Address::kClampToEdge, Filter::kPoint, Filter::kPoint, Filter::kPoint};
constexpr Sampling kShadowMap{Address::kClampToBorder, Address::kClampToBorder, Filter::kPoint, Filter::kPoint, Filter::kPoint, true};

// A texture as a draw binds it: which texture, which frame of a flipbook (or slice of an array), how it is sampled.
// The frame a draw shows is chosen on the game's side, as dbTextureSetTextureAnimated chooses it.
struct TextureRef {
  TextureId texture;
  uint16_t frame = 0;
  Sampling sampling;
};

// A primitive of a model's glb: its geometry node's vertices and one of its index lists (a LOD, or the shadow trim).
struct MeshRef {
  ModelId model;
  uint16_t geometry = 0;  // the geometry node's primitive
  uint8_t indices = 0;    // 0 the node's own list, 1 to 8 its LOD lists
};

// The frame's named targets (docs/native_renderer.md 3.3): the game's render targets and resolve destinations. Where
// the console resolved EDRAM into a texture later passes sample, the target is that texture, drawn into directly.
enum class Target : uint8_t {
  kSunShadow0,              // g_sunShadowTex (1344 x 1344 depth); spot lights render into the two as well
  kSunShadow1,              // g_sunShadowTex1
  kCubeShadow,              // g_pointShadowCubeTex: natively its six 512 x 512 faces side by side (frame_targets.h)
  kScreenMask,              // g_screenMaskTex
  kScreenMaskDepth,
  kReflection,              // g_reflectionColorSurf, resolved to g_downsampleTex[0]
  kReflectionDepth,
  kMain,                    // g_mainColorSurf
  kMainDepth,               // g_mainDepthSurf
  kSceneColour,             // the scene's colour after the 2.5D pass
  kSceneColourCopy,         // the colour copied before the transparent pass
  kSceneDepth,              // the depth copied with it
  kPost,                    // the post surface
  kPostDepth,
  kDownsample,              // the half resolution and bloom chain
  kFront,                   // what is presented
  // The deferred renderer's G-buffer (docs/native_deferred.md 2.2), made only while the deferred path draws
  // (frame/frame_targets.h, SetDeferred).
  kGBufferBase,             // the base colour the lights multiply, alpha the draw's alpha
  kGBufferNormal,           // the normal (octahedral), the specular exponent, the flags and the light row
  kGBufferSpecular,         // the specular colour
  kGBufferRim,              // the velvet ramp's colour, before the sun's light
  kGBufferEmissive,         // the emissive colour
  kCount,
};

// A target as a texture to sample. Target textures have ids of their own beside the installed textures' (and, later,
// the textures the game makes), so a TextureRef names any of them.
constexpr uint32_t kTargetTextureBase = 0x40000000;

constexpr TextureId TargetTexture(Target target) { return TextureId{kTargetTextureBase | uint32_t(target)}; }
constexpr bool IsTargetTexture(TextureId texture) { return (texture.value & 0xC0000000) == kTargetTextureBase; }
constexpr Target TargetOf(TextureId texture) { return Target(texture.value & 0xFF); }

// A texture the CPU writes while it is shown (a movie's planes, textures/stream_textures.h), by its slot.
constexpr uint32_t kStreamTextureBase = 0x80000000;

constexpr TextureId StreamTexture(uint32_t slot) { return TextureId{kStreamTextureBase | slot}; }
constexpr bool IsStreamTexture(TextureId texture) { return (texture.value & 0xC0000000) == kStreamTextureBase; }
constexpr uint32_t StreamSlotOf(TextureId texture) { return texture.value & 0x3FFFFFFF; }

// A texture the GPU draws into for the game, made at its ask and kept until it lets it go (the water's environment cube,
// a label drawn offscreen; textures/render_textures.h), by its slot.
constexpr uint32_t kRenderTextureBase = 0xC0000000;

constexpr TextureId RenderTexture(uint32_t slot) { return TextureId{kRenderTextureBase | slot}; }
constexpr bool IsRenderTexture(TextureId texture) { return (texture.value & 0xE0000000) == kRenderTextureBase; }
constexpr uint32_t RenderSlotOf(TextureId texture) { return texture.value & 0x1FFFFFFF; }

// A picture of a mod's pinata pattern (textures/pattern_textures.h), by its slot and by how many the slot has held, so what is
// kept by a texture's id (the ray traced lights' small copies) never takes a new picture for the one before it.
constexpr uint32_t kPatternTextureBase = 0xE0000000;

constexpr uint32_t kPatternSlotBits = 10;
constexpr uint32_t kPatternGenerationMask = 0x1FFFFFFFu >> kPatternSlotBits;

constexpr TextureId PatternTexture(uint32_t slot, uint32_t generation) { return TextureId{kPatternTextureBase | (generation & kPatternGenerationMask) << kPatternSlotBits | slot}; }
constexpr bool IsPatternTexture(TextureId texture) { return (texture.value & 0xE0000000) == kPatternTextureBase; }
constexpr uint32_t PatternSlotOf(TextureId texture) { return texture.value & ((1u << kPatternSlotBits) - 1); }
constexpr uint32_t PatternGenerationOf(TextureId texture) { return texture.value >> kPatternSlotBits & kPatternGenerationMask; }

// One of the game's installed textures: none of the kinds above.
constexpr bool IsInstalledTexture(TextureId texture) { return texture && (texture.value & 0xC0000000) == 0; }

// A target as a draw binds it.
constexpr TextureRef TargetRef(Target target, Sampling sampling = kPointClamp) { return TextureRef{TargetTexture(target), 0, sampling}; }

// The frame script's passes (docs/native_renderer.md 3.4), in the order the frame draws them.
enum class PassId : uint8_t {
  kSunShadow0,
  kSunShadow1,
  kCubeShadow,
  kScreenMask,
  kReflection,
  kOpaque,
  kSceneEffects0,
  kSky,
  kParticlesBeforeCopy,
  kTransparent,
  kParticlesAfterCopy,
  kDraw25d,
  kDofFog,
  kSceneEffects3,
  kExposureBloom,
  kSceneEffects4,
  kUi,
  kCount,
};

// A rectangle of a target in pixels: meSetViewport's output viewport.
struct Viewport {
  float x = 0.0f, y = 0.0f;
  float width = 0.0f, height = 0.0f;
};

// The camera of a pass, as the game's code computes it (the snapshot's matrices, docs/re/frame.md 4.2).
struct View {
  ml::mlMtx44 view{};
  ml::mlMtx44 projection{};
  ml::mlVec position{};
  Viewport viewport;
  float depth_range[2] = {1.0f, 0.0f};  // the main scene's is reversed
  uint32_t clip_planes = 0;             // a bit per user clip plane in use (the reflection's)
  float clip_plane[4][4] = {};
};

// Draw state, named like the Direct3D 9 render states the decompiled code writes (D3DRS_SRCBLEND, D3DRS_ZFUNC,
// D3DRS_STENCILFUNC and the rest), so a native module translates its own calls one for one.
enum class Blend : uint8_t { kZero, kOne, kSrcColor, kInvSrcColor, kSrcAlpha, kInvSrcAlpha, kDestAlpha, kInvDestAlpha, kDestColor, kInvDestColor, kSrcAlphaSat, kBlendFactor, kInvBlendFactor };
enum class BlendOp : uint8_t { kAdd, kSubtract, kRevSubtract, kMin, kMax };
enum class Compare : uint8_t { kNever, kLess, kEqual, kLessEqual, kGreater, kNotEqual, kGreaterEqual, kAlways };
enum class StencilOp : uint8_t { kKeep, kZero, kReplace, kIncrSat, kDecrSat, kInvert, kIncr, kDecr };

// Colour write mask bits (D3DRS_COLORWRITEENABLE).
constexpr uint8_t kWriteRed = 1, kWriteGreen = 2, kWriteBlue = 4, kWriteAlpha = 8, kWriteAll = 15;

struct BlendState {
  bool enable = false;
  Blend src = Blend::kOne;
  Blend dst = Blend::kZero;
  BlendOp op = BlendOp::kAdd;
  bool separate_alpha = false;
  Blend src_alpha = Blend::kOne;
  Blend dst_alpha = Blend::kZero;
  BlendOp op_alpha = BlendOp::kAdd;
  uint8_t write_mask = kWriteAll;

  friend bool operator==(const BlendState&, const BlendState&) = default;
};

struct DepthState {
  bool test = true;
  bool write = true;
  Compare func = Compare::kLessEqual;
  float bias = 0.0f;        // in steps of a 24 bit depth buffer: D3DRS_DEPTHBIAS times 2^24, as the shadow passes set it
  float slope_bias = 0.0f;  // D3DRS_SLOPESCALEDEPTHBIAS

  friend bool operator==(const DepthState&, const DepthState&) = default;
};

struct StencilState {
  bool enable = false;
  Compare func = Compare::kAlways;
  StencilOp fail = StencilOp::kKeep;
  StencilOp depth_fail = StencilOp::kKeep;
  StencilOp pass = StencilOp::kKeep;
  uint8_t ref = 0;
  uint8_t read_mask = 0xFF;
  uint8_t write_mask = 0xFF;

  friend bool operator==(const StencilState&, const StencilState&) = default;
};

constexpr BlendState kOpaqueBlend{};
constexpr BlendState kAlphaBlend{true, Blend::kSrcAlpha, Blend::kInvSrcAlpha};
constexpr DepthState kNoDepth{false, false, Compare::kAlways};

}  // namespace detip::native::render
