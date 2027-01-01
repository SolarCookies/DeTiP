// Native: the ray traced lights in the night's glow (docs/native_sdl_raytracing.md 17 and 18, raytracing/ray_direct.h,
// post/dof_work_frame.cpp). The emitters' light traced at each pixel (render_ray_direct_accumulate.hlsl's result, 24
// bytes a half resolution pixel, its size in g_Result.xy) lights the surface as the pools lit it (render_post_dof.hlsl
// NativeImprovedGlowPS): the surface's own colour, brought up and held under 0.75. Added into the glow target the
// composite reads after the darkness.
//
// The result is read back at the pixel as the ray traced lighting's is (render_ray_read.hlsli): the 3 by 3 half
// resolution pixels round it, each weighted by its distance and by how near its surface is to the pixel's, so the light
// does not bleed over an edge onto what stands in front.
//
// A surface drawn forward takes the traced light the way the forward step takes the ray traced lighting
// (render_ray_read.hlsli RayLightForwardAt): where it lies on the fill's surface or just over it (a fur's shells over its
// body: within 6 units, and 3% of its distance more as the view grazes), that surface's; where the surface at its pixel is
// far behind (a fur's edge standing out past its body's outline), the nearest surface within two half resolution pixels
// at its own distance; and where none is near (a transparent model, a water container) none. Drawn forward well in front
// of the fill's surface, it is lit in its own colour, the scene's before the transparent pass. The forward draws
// themselves never take these lights, so nothing is lit twice.
//
// Drawn with render_post_dof.hlsl's NativeLightVolumeVS over the whole target, with the same constants pushed: this file
// reads only their first fields. Resources (render_slots.hlsli): the G-buffer's base, the scene's depth, the fill's depth
// and the scene's colour before the transparent pass at fragment texture slots 0 to 3; the result at read only storage
// slot 4; this pass's own constants at uniform slot 1.

#include "render_slots.hlsli"

DETIP_UNIFORMS(RayLightsGlowConstants, 0) {
  uint4 g_Samplers[4];          // render_post_dof.hlsl DofConstants' first fields
  float4 g_ScreenSize;          // xy the game's screen
  float4 g_ScreenRect;
  float4 g_LightDepth;          // y, z: a reversed depth's view distance, 1 / (depth * y + z)
  float4 g_LightRayBias;
  float4 g_LightRay;            // a pixel's view ray: (uv * w + bias.xy) * xy
  float4 g_LightViewToWorld[3]; // the view back to the world, rows; their w the camera's place
};

DETIP_UNIFORMS(RayLightsGlowExtra, 1) {
  float4 g_ResultCamera;  // xyz the camera the result measured its distances from
  uint4 g_Result;         // x, y the result's size, z 1 when the fill's depth is bound, w 1 for the test's view (DETIP_RAY_LIGHTS_VIEW)
};

DETIP_TEXTURE(Texture2D<float4>, g_Base, 0);
DETIP_TEXTURE(Texture2D<float4>, g_SceneDepth, 1);
DETIP_TEXTURE(Texture2D<float4>, g_FillDepth, 2);
DETIP_TEXTURE(Texture2D<float4>, g_SceneColour, 3);
DETIP_STORAGE(g_Direct, 4);

struct DofInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 uv1 : TEXCOORD1;
};

static const float kTintKeepsSurface = 0.3;  // as NativeImprovedGlowPS's
static const float kTintLeast = 0.35;
static const float kSameSurface = 6.0;       // how far off the fill's surface a point still takes its light (RayLightForwardAt's)
static const float kSameSurfaceFar = 0.03;   // and this share of its distance more

// A reversed depth's distance along the view.
float ViewDistance(float depth) { return 1.0 / max(depth * g_LightDepth.y + g_LightDepth.z, 1e-20); }

// The point of the world a pixel shows at a distance along the view.
float3 WorldAt(float2 uv, float along) {
  const float2 ray = (uv * g_LightRay.w + g_LightRayBias.xy) * g_LightRay.xy;
  const float4 view = float4(ray * along, -along, 1.0);
  return float3(dot(view, g_LightViewToWorld[0]), dot(view, g_LightViewToWorld[1]), dot(view, g_LightViewToWorld[2]));
}

void ResultAt(uint2 p, out float3 plain, out float3 tint, out float distance) {
  const uint at = (p.y * g_Result.x + p.x) * 24;
  const uint3 v = g_Direct.Load3(at);
  distance = asfloat(g_Direct.Load(at + 12));
  plain = float3(f16tof32(v.x), f16tof32(v.x >> 16), f16tof32(v.y));
  tint = float3(f16tof32(v.y >> 16), f16tof32(v.z), f16tof32(v.z >> 16));
}

// The result round the pixel, weighted by distance and by how near each sample's surface is to the pixel's.
void ResultRound(float2 uv, float distance, out float3 plain, out float3 tint) {
  const float2 h = uv * float2(g_Result.xy) - 0.5;
  const int2 middle = int2(round(h));
  float3 sum_p = 0.0;
  float3 sum_t = 0.0;
  float weight = 0.0;
  float3 near_p = 0.0;
  float3 near_t = 0.0;
  float nearest = 1e30;
  for (int y = -1; y <= 1; ++y) {
    for (int x = -1; x <= 1; ++x) {
      const int2 p = middle + int2(x, y);
      if (any(p < 0) || any(p >= int2(g_Result.xy))) {
        continue;
      }
      float3 sp, st;
      float d;
      ResultAt(uint2(p), sp, st, d);
      if (d <= 0.0) {
        continue;
      }
      const float gap = abs(d - distance);
      if (gap < nearest) {
        nearest = gap;
        near_p = sp;
        near_t = st;
      }
      if (gap > distance * 0.02 + 0.05) {
        continue;
      }
      const float2 off = float2(p) - h;
      const float w = exp(-dot(off, off) * 0.9);
      sum_p += sp * w;
      sum_t += st * w;
      weight += w;
    }
  }
  if (weight > 1e-4) {
    plain = sum_p / weight;
    tint = sum_t / weight;
  } else {
    plain = near_p;  // no sample on this surface round it (a thin edge): the nearest surface's
    tint = near_t;
  }
}

// The traced light of the nearest surface within two half resolution pixels at `distance`, within `reach` of it: false
// where none is.
bool ResultNear(float2 uv, float distance, float reach, out float3 plain, out float3 tint) {
  plain = 0.0;
  tint = 0.0;
  const int2 p = int2(min(uint2(uv * float2(g_Result.xy)), g_Result.xy - 1u));
  float best = reach;
  bool found = false;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      const int2 q = p + int2(x, y);
      if (any(q < 0) || any(q >= int2(g_Result.xy))) {
        continue;
      }
      float3 sp, st;
      float d;
      ResultAt(uint2(q), sp, st, d);
      if (d > 0.0 && abs(d - distance) < best) {
        best = abs(d - distance);
        plain = sp;
        tint = st;
        found = true;
      }
    }
  }
  return found;
}

float4 NativeRayLightsGlowPS(DofInterpolators i) : SV_Target0 {
  float3 base = g_Base.SampleLevel(g_BaseSampler, i.uv, 0.0).rgb;
  const float depth = g_SceneDepth.SampleLevel(g_SceneDepthSampler, i.uv, 0.0).x;
  float3 plain = 0.0;
  float3 tint = 0.0;
  const float near = ViewDistance(depth);
  const float3 camera = g_ResultCamera.xyz;
  bool forward = false;
  float along = near;
  if (g_Result.z != 0) {
    const float far = ViewDistance(g_FillDepth.SampleLevel(g_FillDepthSampler, i.uv, 0.0).x);
    forward = depth > 0.0 && far - near > kSameSurface + near * kSameSurfaceFar;
    along = far;
  }
  if (forward) {
    const float3 world = WorldAt(i.uv, near);
    const float distance = length(world - camera);
    ResultNear(i.uv, distance, kSameSurface + distance * kSameSurfaceFar, plain, tint);
    base = g_SceneColour.SampleLevel(g_SceneColourSampler, i.uv, 0.0).rgb;
  } else {
    ResultRound(i.uv, length(WorldAt(i.uv, along) - camera), plain, tint);
  }
  if (g_Result.w != 0) {
    return float4(min(plain + tint, 1.0), 1.0);  // the test's view: the lights' light on a white surface
  }
  float3 surface = min(sqrt(max(base, 0.0)) * 0.9, 0.75);
  const float bright = kTintLeast + (1.0 - kTintLeast) * dot(surface, float3(0.299, 0.587, 0.114));
  const float3 tinted = lerp(bright.xxx, surface, kTintKeepsSurface);
  return float4(min(plain * surface + tint * tinted, 1.0), 1.0);
}
