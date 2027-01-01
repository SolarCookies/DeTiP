// The ray traced lights' temporal denoise (raytracing/ray_direct.h, docs/native_sdl_raytracing.md 17 and 18):
// RayDirectSpatialCS's light (render_ray_direct_spatial.hlsl, one a half resolution pixel) gathered with the frames
// before, as the ray traced lighting's is (render_ray_accumulate.hlsl), in colour.
//
// The point a pixel shows is found where the camera of the frame before saw it, and the history there (bilinear over the
// four nearest half resolution pixels) is kept where it was the same surface. It is then held within the spread of this
// frame's samples round the pixel (their mean and deviation over 5 by 5 pixels of the same surface), so a light that
// moves or blinks (a pinata walking, the sign's bulbs) leaves no trail, and the sample is blended in at 1 / frames
// gathered, down to kMinShare.
//
// A sample (16 bytes): the light that lights the surface's colour and the light that tints it (none since the emitters
// light, docs/native_sdl_raytracing.md 18), six halves, and the point's distance from the camera (0: no surface). The
// history keeps the surface's normal too, as the G-buffer packs it (octahedral, two 16 bit fractions), for the filter
// after it (render_ray_direct_filter.hlsl). The history (24 bytes): the same six halves, the distance, the frames
// gathered and a word spare.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the scene's depth and the
// G-buffer's normal at texture slots 0 and 1; this frame's samples and the frame before's history at read only storage
// slots 0 and 1 (registers t2, t3); the new history at read write slot 0.

#include "render_slots.hlsli"

static const uint kReversed = 1;     // g_Params.z
static const uint kHistoryValid = 2;
static const uint kMostFrames = 24;
static const float kMinShare = 0.08;

DETIP_UNIFORMS(RayDirectAccumulateConstants, 0) {
  row_major float4x4 g_InvViewProjection;   // this frame's clip space back to the world
  row_major float4x4 g_PrevViewProjection;  // the world into the frame before's clip space
  float4 g_Viewport;                        // the fill's viewport in pixels (both frames')
  float4 g_PrevCamera;                      // xyz the frame before's camera
  uint4 g_Params;                           // x, y the half resolution's size, z flags
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);
DETIP_TEXTURE(Texture2D<float4>, g_GNormal, 1);
DETIP_STORAGE(g_DirectSamples, 2);
DETIP_STORAGE(g_DirectHistory, 3);
DETIP_STORAGE_RW(g_Out, 0);

struct Light6 {
  float3 plain;
  float3 tint;
};

Light6 Unpack(uint3 v) {
  Light6 l;
  l.plain = float3(f16tof32(v.x), f16tof32(v.x >> 16), f16tof32(v.y));
  l.tint = float3(f16tof32(v.y >> 16), f16tof32(v.z), f16tof32(v.z >> 16));
  return l;
}

uint3 Pack(Light6 l) {
  const float3 p = max(l.plain, 0.0);
  const float3 t = max(l.tint, 0.0);
  return uint3(f32tof16(p.r) | (f32tof16(p.g) << 16), f32tof16(p.b) | (f32tof16(t.r) << 16), f32tof16(t.g) | (f32tof16(t.b) << 16));
}

[numthreads(8, 8, 1)]
void RayDirectAccumulateCS(uint3 id : SV_DispatchThreadID) {
  const uint2 size = g_Params.xy;
  if (id.x >= size.x || id.y >= size.y) {
    return;
  }
  const uint at = id.y * size.x + id.x;
  const uint4 sample = g_DirectSamples.Load4(at * 16);
  const float distance = asfloat(sample.w);
  if (distance <= 0.0) {
    g_Out.Store3(at * 24, uint3(0u, 0u, 0u));
    g_Out.Store3(at * 24 + 12, uint3(0u, 0u, 0u));
    return;
  }
  const Light6 now = Unpack(sample.xyz);

  // This frame's samples round the pixel on the same surface: their mean and deviation.
  float3 sum_p = 0.0, sum_t = 0.0, sq_p = 0.0, sq_t = 0.0;
  float count = 0.0;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      const int2 p = int2(id.xy) + int2(x, y);
      if (any(p < 0) || any(p >= int2(size))) {
        continue;
      }
      const uint4 s = g_DirectSamples.Load4((uint(p.y) * size.x + uint(p.x)) * 16);
      const float d = asfloat(s.w);
      if (abs(d - distance) > distance * 0.05 + 0.1) {
        continue;
      }
      const Light6 v = Unpack(s.xyz);
      sum_p += v.plain;
      sum_t += v.tint;
      sq_p += v.plain * v.plain;
      sq_t += v.tint * v.tint;
      count += 1.0;
    }
  }
  const float3 mean_p = sum_p / count;
  const float3 mean_t = sum_t / count;
  const float3 dev_p = sqrt(max(sq_p / count - mean_p * mean_p, 0.0));
  const float3 dev_t = sqrt(max(sq_t / count - mean_t * mean_t, 0.0));

  // The history where the frame before saw this point.
  Light6 history = now;
  float frames = 0.0;
  if (g_Params.z & kHistoryValid) {
    const int2 texel = int2(id.xy * 2);
    const float depth = g_Depth.Load(int3(texel, 0));
    const float2 pixel = float2(texel) + 0.5;
    const float2 ndc = float2((pixel.x - g_Viewport.x) / g_Viewport.z * 2.0 - 1.0, 1.0 - (pixel.y - g_Viewport.y) / g_Viewport.w * 2.0);
    const float z = (g_Params.z & kReversed) ? 1.0 - depth : depth;
    const float4 w4 = mul(float4(ndc, z, 1.0), g_InvViewProjection);
    const float3 world = w4.xyz / w4.w;
    const float4 clip = mul(float4(world, 1.0), g_PrevViewProjection);
    if (clip.w > 1e-4) {
      const float2 prev_ndc = clip.xy / clip.w;
      const float2 prev_pixel = float2(g_Viewport.x + (prev_ndc.x * 0.5 + 0.5) * g_Viewport.z, g_Viewport.y + (0.5 - prev_ndc.y * 0.5) * g_Viewport.w);
      const float2 h = (prev_pixel - 0.5) * 0.5;
      const int2 base = int2(floor(h));
      const float2 f = h - float2(base);
      const float expected = length(world - g_PrevCamera.xyz);
      Light6 gathered;
      gathered.plain = 0.0;
      gathered.tint = 0.0;
      float weight = 0.0;
      float gathered_frames = 0.0;
      for (int k = 0; k < 4; ++k) {
        const int2 p = base + int2(k & 1, k >> 1);
        if (any(p < 0) || any(p >= int2(size))) {
          continue;
        }
        const uint at_old = (uint(p.y) * size.x + uint(p.x)) * 24;
        const uint3 old = g_DirectHistory.Load3(at_old);
        const uint2 tail = g_DirectHistory.Load2(at_old + 12);
        const float d = asfloat(tail.x);
        if (d <= 0.0 || abs(d - expected) > expected * 0.03 + 0.1) {
          continue;
        }
        const float w = ((k & 1) ? f.x : 1.0 - f.x) * ((k >> 1) ? f.y : 1.0 - f.y);
        const Light6 v = Unpack(old);
        gathered.plain += v.plain * w;
        gathered.tint += v.tint * w;
        gathered_frames += float(tail.y) * w;
        weight += w;
      }
      if (weight > 0.01) {
        history.plain = gathered.plain / weight;
        history.tint = gathered.tint / weight;
        frames = gathered_frames / weight;
      }
    }
  }
  history.plain = clamp(history.plain, mean_p - dev_p * 1.25 - 0.02, mean_p + dev_p * 1.25 + 0.02);
  history.tint = clamp(history.tint, mean_t - dev_t * 1.25 - 0.02, mean_t + dev_t * 1.25 + 0.02);
  frames = min(frames + 1.0, float(kMostFrames));
  const float share = max(1.0 / frames, kMinShare);
  Light6 result;
  result.plain = lerp(history.plain, now.plain, share);
  result.tint = lerp(history.tint, now.tint, share);
  g_Out.Store3(at * 24, Pack(result));
  const uint2 normal = uint2(round(saturate(g_GNormal.Load(int3(id.xy * 2, 0)).xy * 0.5 + 0.5) * 65535.0));
  g_Out.Store3(at * 24 + 12, uint3(asuint(distance), uint(frames), normal.x | (normal.y << 16)));
}
