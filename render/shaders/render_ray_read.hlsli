// The ray traced lighting's history (render_ray_accumulate.hlsl RayHistory, a half resolution pixel 16 bytes) read
// back at a full resolution pixel: the 3 by 3 half resolution pixels round it, each weighted by its distance from the
// pixel (a soft spatial filter) and by how near its surface is to the pixel's (so a shadow does not bleed across an
// edge onto what stands in front). x the main light's shadow (1 lit), y a room's second light's, z the point lights',
// w how open the point is. Where none of them is the same surface (a thin edge the half resolution missed) the one
// nearest in distance stands in, never a lit default, so an edge does not light up.

#ifndef RENDER_RAY_READ_HLSLI
#define RENDER_RAY_READ_HLSLI

float4 RayLightRead(ByteAddressBuffer history, uint2 size, float2 pixel, float distance) {
  const float2 h = (pixel - 0.5) * 0.5;
  const int2 centre = int2(floor(h + 0.5));
  const float tolerance = distance * 0.02 + 0.05;
  float4 sum = 0.0;
  float weight = 0.0;
  float4 nearest = 1.0;
  float nearest_off = 1e30;
  for (int y = -1; y <= 1; ++y) {
    for (int x = -1; x <= 1; ++x) {
      const int2 p = centre + int2(x, y);
      if (any(p < 0) || any(p >= int2(size))) {
        continue;
      }
      const uint4 v = history.Load4((uint(p.y) * size.x + uint(p.x)) * 16);
      const float d = asfloat(v.z);
      if (d <= 0.0) {
        continue;
      }
      const float2 off = float2(p) - h;
      const float4 value = float4(v.x & 0xFFFFu, v.x >> 16, v.y & 0xFFFFu, v.y >> 16) * (1.0 / 65535.0);
      const float w = exp(-dot(off, off) * 0.8) * exp(-abs(d - distance) / tolerance);
      sum += value * w;
      weight += w;
      if (abs(d - distance) < nearest_off) {
        nearest_off = abs(d - distance);
        nearest = value;
      }
    }
  }
  return weight > 1e-4 ? sum / weight : nearest;
}

// How far off the fill's surface a point drawn after the lighting still takes that surface's ray traced lighting, as
// render_ray_bounce_common.hlsli kBounceSameSurface: within 6 units, and 3% of its distance more as the view grazes.
static const float kRayLightSameSurface = 6.0;
static const float kRayLightSameSurfaceFar = 0.03;

// The history at a point the forward step draws after the lighting (docs/native_sdl_raytracing.md 15): where the point
// lies on the fill's surface at its pixel or just over it (a fur's shells over its body, a transparent model against a
// wall), that surface's, read as the lighting pass reads it. Where the surface at its pixel is far behind (a fur's edge
// standing out past its body's outline) the nearest surface within two half resolution pixels at the point's own
// distance stands in, so the edge is shaded as the body is. `near` scales how far off the surface is still on it (1 for
// a fur's shells). False where none is near: the point keeps its own light.
bool RayLightForwardAt(ByteAddressBuffer history, uint2 size, float2 pixel, float distance, float near, out float4 traced) {
  traced = 1.0;
  const float reach = (kRayLightSameSurface + distance * kRayLightSameSurfaceFar) * near;
  const int2 p = int2(min(uint2(pixel) / 2u, size - 1u));
  const float filled = asfloat(history.Load((uint(p.y) * size.x + uint(p.x)) * 16 + 8));
  if (filled > 0.0 && abs(filled - distance) < reach) {
    traced = RayLightRead(history, size, pixel, filled);
    return true;
  }
  int2 best = int2(0, 0);
  float best_off = reach;
  float best_filled = 0.0;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      const int2 q = p + int2(x, y);
      if (any(q < 0) || any(q >= int2(size))) {
        continue;
      }
      const float d = asfloat(history.Load((uint(q.y) * size.x + uint(q.x)) * 16 + 8));
      if (d > 0.0 && abs(d - distance) < best_off) {
        best_off = abs(d - distance);
        best = int2(x, y);
        best_filled = d;
      }
    }
  }
  if (best_filled <= 0.0) {
    return false;
  }
  traced = RayLightRead(history, size, float2(p + best) * 2.0 + 1.0, best_filled);
  return true;
}

// The ambient light's own hue, for the occlusion's shade: a darkened corner takes the colour of the light around it.
float3 AmbientHue(float3 ambient) { return ambient / max(max(max(ambient.r, ambient.g), ambient.b), 1e-4); }

// How open a point is by the ray traced occlusion (`traced`: the share of the occlusion's reach its rays went), at the
// option's strength: never below 1 - 0.45 times it, as Soft Occlusion.
float TracedOpen(float traced, float strength) {
  return max(1.0 - 1.3 * strength * (1.0 - traced), 1.0 - 0.45 * strength);
}

// The ray traced bounce's result (render_ray_bounce_apply.hlsl RayBounceApplyCS, a half resolution pixel 16 bytes: the
// bounce and the glow as six halves, then the point's distance) read back at a full resolution pixel, the same way:
// the 3 by 3 half resolution pixels round it weighted by distance and by how near their surface is to the pixel's. xyz
// the bounce (the glow is read where the night's glow draws it, post/dof_work_frame.cpp).
float3 RayBounceRead(ByteAddressBuffer result, uint2 size, float2 pixel, float distance) {
  const float2 h = (pixel - 0.5) * 0.5;
  const int2 centre = int2(floor(h + 0.5));
  const float tolerance = distance * 0.02 + 0.05;
  float3 sum = 0.0;
  float weight = 0.0;
  float3 nearest = 0.0;
  float nearest_off = 1e30;
  for (int y = -1; y <= 1; ++y) {
    for (int x = -1; x <= 1; ++x) {
      const int2 p = centre + int2(x, y);
      if (any(p < 0) || any(p >= int2(size))) {
        continue;
      }
      const uint4 v = result.Load4((uint(p.y) * size.x + uint(p.x)) * 16);
      const float d = asfloat(v.w);
      if (d <= 0.0) {
        continue;
      }
      const float2 off = float2(p) - h;
      const float3 value = float3(f16tof32(v.x), f16tof32(v.x >> 16), f16tof32(v.y));
      const float w = exp(-dot(off, off) * 0.8) * exp(-abs(d - distance) / tolerance);
      sum += value * w;
      weight += w;
      if (abs(d - distance) < nearest_off) {
        nearest_off = abs(d - distance);
        nearest = value;
      }
    }
  }
  return weight > 1e-4 ? sum / weight : nearest;
}

#endif
