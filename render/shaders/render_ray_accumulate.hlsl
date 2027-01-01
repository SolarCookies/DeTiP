// The ray traced lighting's temporal denoise (raytracing/ray_lighting.h, docs/native_sdl_raytracing.md 12):
// RayLightCS's samples (render_ray_light.hlsl, one a half resolution pixel) gathered with the frames before.
//
// The point a pixel shows is found where the camera of the frame before saw it, and the history there (bilinear over
// the four nearest half resolution pixels) is kept where it was the same surface (its distance from that camera as
// expected). The history is then held within the spread of this frame's samples round the pixel (their mean and
// deviation over 5 by 5 pixels of the same surface), so a shadow that moves, or a pinata that walks through it, is not
// left behind: where every sample round a pixel is lit, an old shadow cannot stay. Then the sample is blended in, a
// share of 1 / frames gathered down to kMinShare.
//
// RayHistory, 16 bytes a half resolution pixel: x the results' first two as 16 bit values, y the last two, z the
// point's distance from the camera (0: no surface), w the frames gathered.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the scene's depth at texture
// slot 0; this frame's samples and the frame before's history at read only storage slots 0 and 1 (registers t1, t2);
// the new history at read write slot 0.

#include "render_slots.hlsli"

static const uint kReversed = 1;     // g_Params.z
static const uint kHistoryValid = 2;
static const uint kMostFrames = 32;
static const float kMinShare = 0.08;

DETIP_UNIFORMS(RayAccumulateConstants, 0) {
  row_major float4x4 g_InvViewProjection;  // this frame's clip space back to the world
  row_major float4x4 g_PrevViewProjection; // the world into the frame before's clip space
  float4 g_Viewport;                       // the fill's viewport in pixels (both frames')
  float4 g_PrevCamera;                     // xyz the frame before's camera
  uint4 g_Params;                          // x, y the half resolution's size, z flags
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);
DETIP_STORAGE(g_Samples, 1);
DETIP_STORAGE(g_History, 2);
DETIP_STORAGE_RW(g_Out, 0);

float4 UnpackBytes(uint v) { return float4(v & 0xFFu, (v >> 8) & 0xFFu, (v >> 16) & 0xFFu, v >> 24) * (1.0 / 255.0); }

float4 UnpackHalves(uint2 v) { return float4(v.x & 0xFFFFu, v.x >> 16, v.y & 0xFFFFu, v.y >> 16) * (1.0 / 65535.0); }

uint2 PackHalves(float4 v) {
  const uint4 h = uint4(saturate(v) * 65535.0 + 0.5);
  return uint2(h.x | (h.y << 16), h.z | (h.w << 16));
}

[numthreads(8, 8, 1)]
void RayAccumulateCS(uint3 id : SV_DispatchThreadID) {
  const uint2 size = g_Params.xy;
  if (id.x >= size.x || id.y >= size.y) {
    return;
  }
  const uint at = id.y * size.x + id.x;
  const uint2 sample = g_Samples.Load2(at * 8);
  const float distance = asfloat(sample.y);
  if (distance <= 0.0) {
    g_Out.Store4(at * 16, uint4(0xFFFFFFFFu, 0xFFFFFFFFu, 0u, 0u));
    return;
  }
  const float4 now = UnpackBytes(sample.x);

  // This frame's samples round the pixel on the same surface: their mean and deviation.
  float4 sum = 0.0;
  float4 squares = 0.0;
  float count = 0.0;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      const int2 p = int2(id.xy) + int2(x, y);
      if (any(p < 0) || any(p >= int2(size))) {
        continue;
      }
      const uint2 s = g_Samples.Load2((uint(p.y) * size.x + uint(p.x)) * 8);
      const float d = asfloat(s.y);
      if (abs(d - distance) > distance * 0.05 + 0.1) {
        continue;
      }
      const float4 v = UnpackBytes(s.x);
      sum += v;
      squares += v * v;
      count += 1.0;
    }
  }
  const float4 mean = sum / count;
  const float4 deviation = sqrt(max(squares / count - mean * mean, 0.0));

  // The history where the frame before saw this point.
  float4 history = now;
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
      float4 gathered = 0.0;
      float weight = 0.0;
      float gathered_frames = 0.0;
      for (int k = 0; k < 4; ++k) {
        const int2 p = base + int2(k & 1, k >> 1);
        if (any(p < 0) || any(p >= int2(size))) {
          continue;
        }
        const uint4 old = g_History.Load4((uint(p.y) * size.x + uint(p.x)) * 16);
        const float d = asfloat(old.z);
        if (d <= 0.0 || abs(d - expected) > expected * 0.03 + 0.1) {
          continue;
        }
        const float w = ((k & 1) ? f.x : 1.0 - f.x) * ((k >> 1) ? f.y : 1.0 - f.y);
        gathered += UnpackHalves(old.xy) * w;
        gathered_frames += float(old.w) * w;
        weight += w;
      }
      if (weight > 0.01) {
        history = gathered / weight;
        frames = gathered_frames / weight;
      }
    }
  }
  history = clamp(history, mean - deviation * 1.25 - 0.02, mean + deviation * 1.25 + 0.02);
  frames = min(frames + 1.0, float(kMostFrames));
  const float4 result = lerp(history, now, max(1.0 / frames, kMinShare));
  g_Out.Store4(at * 16, uint4(PackHalves(result), asuint(distance), uint(frames)));
}
