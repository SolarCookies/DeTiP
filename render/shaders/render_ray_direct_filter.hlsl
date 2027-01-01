// The ray traced lights' spatial denoise (raytracing/ray_direct.h, docs/native_sdl_raytracing.md 18): the gathered light
// (render_ray_direct_accumulate.hlsl's result, at half resolution, with each pixel's normal) smoothed over the pixels
// round each of the same surface, an edge stopping a trous wavelet filter: a 5 by 5 B spline kernel whose taps lie
// `step` pixels apart (1, then 2), each tap weighed by how near its surface is to the pixel's (its distance from the
// camera within 2% and its facing) and by how near its light is (relative to their brightness), so the noise is
// smoothed while the edges of what stands in front and the shadows' edges stay sharp. The result's layout is the
// input's (24 bytes a pixel); the history keeps the unfiltered light.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the light to filter at read only
// storage slot 0 (register t0); the filtered light at read write slot 0.

#include "render_slots.hlsli"
#include "render_gbuffer.hlsli"

DETIP_UNIFORMS(RayDirectFilterConstants, 0) {
  uint4 g_Params;  // x, y the half resolution's size, z the taps' step in pixels
};

DETIP_STORAGE(g_In, 0);
DETIP_STORAGE_RW(g_Out, 0);

// How far apart two lights may be, against their brightness, and still be smoothed together.
static const float kLightSigma = 0.75;

float3 LightAt(uint at) {
  const uint3 v = g_In.Load3(at);
  return float3(f16tof32(v.x), f16tof32(v.x >> 16), f16tof32(v.y));
}

// The surface's normal the history kept (render_ray_direct_accumulate.hlsl), at a pixel's byte offset.
float3 NormalAt(uint at) {
  const uint packed = g_In.Load(at + 20);
  return OctahedralDecode(float2(packed & 0xFFFFu, packed >> 16) * (2.0 / 65535.0) - 1.0);
}

[numthreads(8, 8, 1)]
void RayDirectFilterCS(uint3 id : SV_DispatchThreadID) {
  const uint2 size = g_Params.xy;
  if (id.x >= size.x || id.y >= size.y) {
    return;
  }
  const uint at = (id.y * size.x + id.x) * 24;
  const uint2 tail = g_In.Load2(at + 12);
  const float distance = asfloat(tail.x);
  if (distance <= 0.0) {
    g_Out.Store3(at, g_In.Load3(at));
    g_Out.Store3(at + 12, uint3(tail, g_In.Load(at + 20)));
    return;
  }
  const float3 light = LightAt(at);
  const float brightness = dot(light, float3(0.299, 0.587, 0.114));
  const float3 n = NormalAt(at);
  static const float kKernel[3] = {0.375, 0.25, 0.0625};
  float3 sum = 0.0;
  float weight = 0.0;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      const int2 q = int2(id.xy) + int2(x, y) * int(g_Params.z);
      if (any(q < 0) || any(q >= int2(size))) {
        continue;
      }
      const uint q_at = (uint(q.y) * size.x + uint(q.x)) * 24;
      const float d = asfloat(g_In.Load(q_at + 12));
      if (d <= 0.0 || abs(d - distance) > distance * 0.02 + 0.05) {
        continue;
      }
      const float facing = pow(saturate(dot(NormalAt(q_at), n)), 16.0);
      const float3 l = LightAt(q_at);
      const float apart = abs(dot(l, float3(0.299, 0.587, 0.114)) - brightness) / (kLightSigma * (brightness + dot(l, float3(0.299, 0.587, 0.114))) * 0.5 + 0.01);
      const float w = kKernel[abs(x)] * kKernel[abs(y)] * facing * exp(-apart);
      sum += l * w;
      weight += w;
    }
  }
  const float3 filtered = weight > 1e-5 ? sum / weight : light;
  g_Out.Store3(at, uint3(f32tof16(filtered.r) | (f32tof16(filtered.g) << 16), f32tof16(filtered.b), 0u));
  g_Out.Store3(at + 12, uint3(tail, g_In.Load(at + 20)));
}
