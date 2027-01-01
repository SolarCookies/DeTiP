// Ported from the old game's native renderer (native_post.hlsl): the game's exposure, bloom and colour curve (postExposureBloomComposite, 0x82206AC0), ported by
// hand from its assembled shaders (docs/re/post.md sections 7 to 10; the sources are kept in data/post_shaders).
//
// Entry points:
//
//   NativePostVS                 one triangle over the target, uv = pixel / size with (0, 0) at the top left (the
//                                game's drawScreenTriangle with its PIX_CENTER convention)
//   NativePostBox9PS             PS 0x82BF4100: the 3x3 box the bloom downsamples and blurs with
//   NativePostBrightPS           PS 0x82BF40E0: the bloom bright pass
//   NativePostReducePS           native: a level of the lighter chain (post/post_work_frame.cpp LightChain)
//   NativePostGlowPS             native: the bright pass and the three blurs after it in one, for the same chain
//   NativePostCompositePS        PS 0x82BF40D0: exposure, bloom and the colour curve over the scene
//   NativePostLuminancePS        PS 0x82BF3E70: one step of the auto exposure luminance chain
//   NativePostAdaptPS            native: the luminance of the last level and its adaptation (the game does this on
//                                the CPU from a readback, one frame late; here on the GPU, into a 1x1 target)
//   NativePostStageCompositePS   native: DeTiP's viewport stage's bloom over its rectangle (StageBloomWork, post/post_work.h)
//   NativePostScreenBlurPS       PS g_psScreenBlurBlend 0x82BF3EE0: the screen blur over the scene (ScreenBlurWork):
//                                oC0 = s0 * c0.x + s1 * c0.y, s0 the quarter size blur, s1 the scene
//
// Xenos arithmetic where it matters: rcpc (reciprocal clamped to the largest float), and products with 0 stay 0.
//
// Resources (render_slots.hlsli): the game's s0 and s1 at fragment slots 0 and 1, the adapted luminance (the previous
// frame's, or this frame's for the bright pass and the composite) at 2; the constants at uniform slot 0.

#include "render_slots.hlsli"

DETIP_TEXTURE(Texture2D<float4>, g_Source0, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Source1, 1);
DETIP_TEXTURE(Texture2D<float4>, g_Adapted, 2);

static const float kFloatMax = 3.402823466e+38;
static const float3 kLuminance = float3(0.3, 0.59, 0.11);

DETIP_UNIFORMS(PostConstants, 0) {
  float4 g_Box[9];        // box 9, PS c0..c8: c0..c7 tap offsets (uv), c8 the weights (1/9, 1/9, 1/9, 0)
  float4 g_Params;        // x: bright pass c0.x (bloom scale), composite c0.x (exposure) when not adapted here
  uint4 g_Flags;          // x: b0 auto exposure, y: b1 bloom, z: b2 colour curve, w: the exposure comes from g_Adapted
  float4 g_Curve[11];     // composite c1..c11, .x: the cumulative curve C0..C9, then 1
  float4 g_Exposure;      // x key (P+12), y e0 (P+16), z e1 (P+20), w adaptation rate (P+24)
  float4 g_Lum;           // x luminance power q (P+28), y texels of the last level, z bloom strength (P+40), w first frame
  float4 g_SourceTexel;   // xy: 1 / the source's size (the luminance chain's half texel offset); the lighter chain's step between taps
};

struct PostInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

PostInterpolators NativePostVS(uint id : SV_VertexID) {
  // (0, 0), (2w, 0), (0, 2h) in pixels: clip (-1, 1), (3, 1), (-1, -3); uv (0, 0), (2, 0), (0, 2).
  const float2 uv = float2((id << 1) & 2, id & 2);
  PostInterpolators o;
  o.position = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
  o.uv = uv;
  return o;
}

float RcpClamped(float x) { return clamp(1.0 / x, -kFloatMax, kFloatMax); }
float3 RcpClamped(float3 x) { return float3(RcpClamped(x.x), RcpClamped(x.y), RcpClamped(x.z)); }

float4 Sample0(float2 uv) { return DETIP_SAMPLE(g_Source0, uv); }
float4 Sample1(float2 uv) { return DETIP_SAMPLE(g_Source1, uv); }

// The adapted luminance's exposure: (key / adapted - e0) * e1 + e0 (postExposureBloomComposite).
float AdaptedExposure() {
  const float adapted = g_Adapted.Load(int3(0, 0, 0)).x;
  return (g_Exposure.x / adapted - g_Exposure.y) * g_Exposure.z + g_Exposure.y;
}

float Exposure() { return g_Flags.w ? AdaptedExposure() : g_Params.x; }

// Undo the scene's 1.5 x / (x + 1) style curve: x / (1.5 - x).
float3 Expand(float3 c) { return c * RcpClamped(c * -1.0 + 1.5); }

float4 NativePostBox9PS(PostInterpolators i) : SV_Target0 {
  // The centre and the eight offsets, each times 1/9; alpha takes only the centre and the first offset.
  float4 sum = Sample0(i.uv) * g_Box[8].x;
  sum = Sample0(i.uv + g_Box[0].xy) * g_Box[8].y + sum;
  [unroll] for (uint k = 1; k < 4; ++k) {
    sum.rgb = Sample0(i.uv + g_Box[k].xy).rgb * g_Box[8].y + sum.rgb;
  }
  [unroll] for (uint k = 4; k < 8; ++k) {
    sum.rgb = Sample0(i.uv + g_Box[k].xy).rgb * g_Box[8].z + sum.rgb;
  }
  return sum;
}

// Four linear taps a quarter of the target's texel off its middle on each axis: the mean of sixteen texels of a source
// four times its size.
float4 NativePostReducePS(PostInterpolators i) : SV_Target0 {
  const float2 d = g_SourceTexel.xy;
  return 0.25 * (Sample0(i.uv + d) + Sample0(i.uv - d) + Sample0(i.uv + float2(d.x, -d.y)) + Sample0(i.uv + float2(-d.x, d.y)));
}

// The bloom scale: the strength, lowered with the exposure when it is below 1.
float BloomScale() { return g_Flags.w ? g_Lum.z * min(AdaptedExposure(), 1.0) : g_Params.x; }

float3 Bright(float3 c, float scale) {
  if (g_Flags.x) {
    c = c * RcpClamped(c * -1.0 + 1.5);
  }
  c *= scale;
  const float weight = saturate(dot(c, kLuminance) - 0.1);
  return c * weight;
}

float4 NativePostBrightPS(PostInterpolators i) : SV_Target0 { return float4(Bright(Sample0(i.uv).rgb, BloomScale()), 1.0); }

// What the bright pass and three box blurs over it come to (each kept in 0 to 1 by its 8 bit target): three boxes of three
// taps weigh seven as 1, 3, 6, 7, 6, 3, 1 on each axis. The source is a sixteenth of the screen's size, so the taps are few.
float4 NativePostGlowPS(PostInterpolators i) : SV_Target0 {
  static const float kWeights[4] = {7.0 / 27.0, 6.0 / 27.0, 3.0 / 27.0, 1.0 / 27.0};
  const float scale = BloomScale();
  float3 sum = 0.0;
  for (int y = -3; y <= 3; ++y) {
    for (int x = -3; x <= 3; ++x) {
      const float3 c = DETIP_SAMPLE_LEVEL(g_Source0, i.uv + float2(x, y) * g_SourceTexel.xy, 0.0).rgb;
      sum += saturate(Bright(c, scale)) * (kWeights[abs(x)] * kWeights[abs(y)]);
    }
  }
  return float4(sum, 1.0);
}

float4 NativePostCompositePS(PostInterpolators i) : SV_Target0 {
  float4 c = Sample0(i.uv);               // point
  const float3 bloom = Sample1(i.uv).rgb;  // linear
  if (g_Flags.x) {
    c.rgb = saturate(Expand(c.rgb) * Exposure());
  }
  if (g_Flags.y) {
    // A screen like add, weaker on bright pixels.
    const float y = dot(c.rgb, kLuminance);
    const float3 added = saturate(bloom + c.rgb);
    c.rgb = saturate(added * (1.0 - y) + c.rgb * y);
  }
  if (g_Flags.z) {
    // The nine segment curve on the luminance: the colour scaled by curve(Y) / Y.
    const float y = dot(c.rgb, kLuminance);
    const float scaled = y * 9.0;
    const uint index = min(uint(floor(scaled)), 9u);
    const float low = g_Curve[index].x, high = g_Curve[index + 1].x;
    const float curve = (high - low) * (scaled - floor(scaled)) + low;
    const float inverse = RcpClamped(y);
    c.rgb = c.rgb * inverse;
    c.rgb = c.rgb * curve;
  }
  return c;
}

float4 NativePostLuminancePS(PostInterpolators i) : SV_Target0 {
  // The game's fetch is bilinear with a half texel offset (OffsetX = OffsetY = 0.5).
  return Sample0(i.uv + 0.5 * g_SourceTexel.xy);
}

// The last level's luminance as the game's readback computes it (sum of max(R, G, B) in 0..255 to the power q, the
// q-th root, divided by the texel count and by 255), adapted toward it by the rate. Drawn into a 1x1 target; the
// previous value comes from the other of two such targets.
float4 NativePostAdaptPS(PostInterpolators i) : SV_Target0 {
  uint width, height;
  g_Source0.GetDimensions(width, height);
  const float q = g_Lum.x;
  float sum = 0.0;
  for (uint y = 0; y < height; ++y) {
    for (uint x = 0; x < width; ++x) {
      const float3 c = g_Source0.Load(int3(x, y, 0)).rgb;
      const float m = round(max(max(c.r, c.g), c.b) * 255.0);
      sum += m > 0.0 ? pow(m, q) : 0.0;
    }
  }
  const float measured = (sum > 0.0 ? pow(sum, 1.0 / q) : 0.0) / g_Lum.y / 255.0;
  const float previous = g_Lum.w > 0.0 ? 1.0 : g_Adapted.Load(int3(0, 0, 0)).x;
  return float4((measured - previous) * g_Exposure.w + previous, 0.0, 0.0, 1.0);
}

// DeTiP's viewport stage (StageBloomWork, post/post_work.h): its picture with the bloom added as the game's composite adds it, and its
// coverage raised by the glow, so a glow round the model shows over what the picture is laid on.
float4 NativePostStageCompositePS(PostInterpolators i) : SV_Target0 {
  float4 c = Sample0(i.uv);               // point
  const float3 bloom = Sample1(i.uv).rgb;  // linear
  const float y = dot(c.rgb, kLuminance);
  const float3 added = saturate(bloom + c.rgb);
  c.rgb = saturate(added * (1.0 - y) + c.rgb * y);
  c.a = saturate(max(c.a, max(bloom.r, max(bloom.g, bloom.b))));
  return c;
}

// The screen blur effect (effectScreenBlur::draw, ScreenBlurWork): the quarter size blur (s0) and the scene (s1), each
// sampled linearly, mixed by the blur's amount (g_Params.x the blur's share, g_Params.y the scene's).
float4 NativePostScreenBlurPS(PostInterpolators i) : SV_Target0 {
  return Sample0(i.uv) * g_Params.x + Sample1(i.uv) * g_Params.y;
}
