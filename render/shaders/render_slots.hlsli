// The resource layout every shader of the renderer follows (docs/native_rhi.md, Binding model): SDL GPU's slots, which
// fit every backend. Per stage, textures (each paired with its sampler), then read only storage buffers, in one
// register space; uniform blocks in the next. The build compiles each entry with DETIP_STAGE_VERTEX or
// DETIP_STAGE_FRAGMENT (render/CMakeLists.txt), which picks the stage's spaces, so one declaration serves both stages
// of a file:
//
//   vertex:   textures and storage buffers t[n] s[n] space0 (SPIR-V set 0), uniforms b[n] space1 (set 1)
//   fragment: textures and storage buffers t[n] s[n] space2 (SPIR-V set 2), uniforms b[n] space3 (set 3)
//   compute:  textures and read only storage buffers t[n] s[n] space0 (set 0), read write storage buffers u[n] space1
//             (set 1), uniforms b[n] space2 (set 2), as SDL GPU lays out a compute pipeline (DETIP_STAGE_COMPUTE)
//
// A texture's sampler shares its slot (combined in SPIR-V and Metal). A stage's storage buffers come after its last
// texture slot. Vertex inputs are TEXCOORD0, TEXCOORD1, ... in location order, as SDL GPU names them for Direct3D 12.
//
//   DETIP_UNIFORMS(PostConstants, 0) { float4 g_Params; };
//   DETIP_TEXTURE(Texture2D<float4>, g_Source, 0);    // g_Source and g_SourceSampler
//   float4 c = DETIP_SAMPLE(g_Source, uv);

#ifndef RENDER_SLOTS_HLSLI
#define RENDER_SLOTS_HLSLI

#if defined(DETIP_STAGE_VERTEX)
#define DETIP_RESOURCE_SPACE space0
#define DETIP_UNIFORM_SPACE space1
#define DETIP_RESOURCE_SET 0
#define DETIP_UNIFORM_SET 1
#elif defined(DETIP_STAGE_COMPUTE)
#define DETIP_RESOURCE_SPACE space0
#define DETIP_UNIFORM_SPACE space2
#define DETIP_RESOURCE_SET 0
#define DETIP_UNIFORM_SET 2
#else
#define DETIP_RESOURCE_SPACE space2
#define DETIP_UNIFORM_SPACE space3
#define DETIP_RESOURCE_SET 2
#define DETIP_UNIFORM_SET 3
#endif

#define DETIP_UNIFORMS(name, slot) [[vk::binding(slot, DETIP_UNIFORM_SET)]] cbuffer name : register(b##slot, DETIP_UNIFORM_SPACE)

#define DETIP_TEXTURE(type, name, slot) \
  [[vk::combinedImageSampler]] [[vk::binding(slot, DETIP_RESOURCE_SET)]] type name : register(t##slot, DETIP_RESOURCE_SPACE); \
  [[vk::combinedImageSampler]] [[vk::binding(slot, DETIP_RESOURCE_SET)]] SamplerState name##Sampler : register(s##slot, DETIP_RESOURCE_SPACE)

#define DETIP_STORAGE(name, slot) [[vk::binding(slot, DETIP_RESOURCE_SET)]] ByteAddressBuffer name : register(t##slot, DETIP_RESOURCE_SPACE)

// A compute shader's written storage buffer, read write slot n (BeginComputePass's buffers, in order).
#define DETIP_STORAGE_RW(name, slot) [[vk::binding(slot, 1)]] RWByteAddressBuffer name : register(u##slot, space1)

#define DETIP_SAMPLE(name, uv) name.Sample(name##Sampler, uv)
#define DETIP_SAMPLE_LEVEL(name, uv, level) name.SampleLevel(name##Sampler, uv, level)

// Clamp to border, which SDL GPU's samplers lack (docs/native_rhi.md, Gaps): the sampler clamps to the edge, and where
// the coordinate on a border axis is outside 0 to 1 the border colour stands in. `mode` is frame::BorderMode's: bit 0 u
// clamps to the border, bit 1 v does, bit 2 the border is opaque white (else transparent black). Point sampling then
// matches the hardware's; linear sampling differs only in the last half texel at an edge.
static const uint kBorderU = 1;
static const uint kBorderV = 2;
static const uint kBorderWhite = 4;

float4 Bordered(uint mode, float2 uv, float4 sampled) {
  if (mode == 0) {
    return sampled;
  }
  const bool outside = ((mode & kBorderU) && (uv.x < 0.0 || uv.x > 1.0)) || ((mode & kBorderV) && (uv.y < 0.0 || uv.y > 1.0));
  return outside ? ((mode & kBorderWhite) ? 1.0 : 0.0) : sampled;
}

#endif
