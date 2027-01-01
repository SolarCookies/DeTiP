// SMAA, the Anti-aliasing option's smoothing (render/post/smaa.h): Jorge Jimenez et al.'s Subpixel Morphological
// Anti-Aliasing, the reference SMAA.hlsl in thirdparty/smaa, at its High preset, over the post surface before the
// UI draws. Three passes, each one triangle over its target with uv (0, 0) at the top left:
//
//   SmaaEdgeVS / SmaaEdgePS        the colour edges of the image into an RG target (s0 the image, point clamp)
//   SmaaWeightVS / SmaaWeightPS    each edge's blending weights into an RGBA target (s0 the edges, linear clamp; s1 the
//                                  area texture, linear clamp; s2 the search texture, point clamp)
//   SmaaBlendVS / SmaaBlendPS      the image blended with its neighbours by the weights (s0 the image, s1 the weights,
//                                  both linear clamp)
//
// SMAA's own porting macros assume two shared samplers; here every texture is paired with its own sampler slot
// (render_slots.hlsli), so the macros take the texture's sampler by its name, and each pass binds the sampling SMAA asks
// of that texture.

#include "render_slots.hlsli"

DETIP_UNIFORMS(SmaaConstants, 0) {
  float4 g_RtMetrics;  // 1 / width, 1 / height, width, height of the image
};

#define SMAA_RT_METRICS g_RtMetrics
#define SMAA_PRESET_HIGH
#define SMAA_CUSTOM_SL
#define SMAATexture2D(tex) Texture2D tex, SamplerState tex##Sampler
#define SMAATexturePass2D(tex) tex, tex##Sampler
#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(tex##Sampler, coord, 0)
#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(tex##Sampler, coord, 0)
#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(tex##Sampler, coord, 0, offset)
#define SMAASample(tex, coord) tex.SampleLevel(tex##Sampler, coord, 0)
#define SMAASamplePoint(tex, coord) tex.SampleLevel(tex##Sampler, coord, 0)
#define SMAASampleOffset(tex, coord, offset) tex.SampleLevel(tex##Sampler, coord, 0, offset)
#define SMAAGather(tex, coord) tex.Gather(tex##Sampler, coord, 0)
#define SMAA_FLATTEN [flatten]
#define SMAA_BRANCH [branch]
#include "SMAA.hlsl"

DETIP_TEXTURE(Texture2D<float4>, g_Source0, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Source1, 1);
DETIP_TEXTURE(Texture2D<float4>, g_Source2, 2);

// One triangle over the target: (0, 0), (2, 0), (0, 2) in uv.
float4 ScreenTriangle(uint id, out float2 uv) {
  uv = float2((id << 1) & 2, id & 2);
  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

struct EdgeInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 offset0 : TEXCOORD1;
  float4 offset1 : TEXCOORD2;
  float4 offset2 : TEXCOORD3;
};

EdgeInterpolators SmaaEdgeVS(uint id : SV_VertexID) {
  EdgeInterpolators o;
  o.position = ScreenTriangle(id, o.uv);
  float4 offset[3];
  SMAAEdgeDetectionVS(o.uv, offset);
  o.offset0 = offset[0];
  o.offset1 = offset[1];
  o.offset2 = offset[2];
  return o;
}

float4 SmaaEdgePS(EdgeInterpolators i) : SV_Target0 {
  const float4 offset[3] = {i.offset0, i.offset1, i.offset2};
  return float4(SMAAColorEdgeDetectionPS(i.uv, offset, g_Source0, g_Source0Sampler), 0.0, 0.0);
}

struct WeightInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 pixel : TEXCOORD1;
  float4 offset0 : TEXCOORD2;
  float4 offset1 : TEXCOORD3;
  float4 offset2 : TEXCOORD4;
};

WeightInterpolators SmaaWeightVS(uint id : SV_VertexID) {
  WeightInterpolators o;
  o.position = ScreenTriangle(id, o.uv);
  float4 offset[3];
  SMAABlendingWeightCalculationVS(o.uv, o.pixel, offset);
  o.offset0 = offset[0];
  o.offset1 = offset[1];
  o.offset2 = offset[2];
  return o;
}

float4 SmaaWeightPS(WeightInterpolators i) : SV_Target0 {
  const float4 offset[3] = {i.offset0, i.offset1, i.offset2};
  return SMAABlendingWeightCalculationPS(i.uv, i.pixel, offset, g_Source0, g_Source0Sampler, g_Source1, g_Source1Sampler, g_Source2, g_Source2Sampler, float4(0.0, 0.0, 0.0, 0.0));
}

struct BlendInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 offset : TEXCOORD1;
};

BlendInterpolators SmaaBlendVS(uint id : SV_VertexID) {
  BlendInterpolators o;
  o.position = ScreenTriangle(id, o.uv);
  SMAANeighborhoodBlendingVS(o.uv, o.offset);
  return o;
}

float4 SmaaBlendPS(BlendInterpolators i) : SV_Target0 {
  return SMAANeighborhoodBlendingPS(i.uv, i.offset, g_Source0, g_Source0Sampler, g_Source1, g_Source1Sampler);
}
