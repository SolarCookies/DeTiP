// Native: the ray traced bounce's glow in the night's glow (docs/native_sdl_raytracing.md 13 and 14, raytracing/ray_bounce.h,
// post/dof_work_frame.cpp). The glowing things' light as the bounce's probes gathered it at each pixel
// (render_ray_bounce_apply.hlsl: its result a half resolution pixel 16 bytes, the size in g_ScreenSize.zw), lighting the
// surface as a glowing pinata's light does (render_post_dof.hlsl NativeImprovedGlowPS with a light that tints: mostly
// the surface's brightness, so the glow's colour shows on the dark lawn), added into the glow target the composite reads
// after the darkness. It takes the place of the pools of the lights it took over.
//
// A surface drawn forward well in front of the fill's (a pinata's fur against what is behind it, a transparent model, a
// water container: more than 6 units nearer than the fill's depth, as NativeImprovedGlowPS tells them) reads the probes
// at its own point instead, facing the camera, and is lit in its own colour, the scene's before the transparent pass.
//
// Drawn with render_post_dof.hlsl's NativeLightVolumeVS over the whole target, with the same constants pushed: this
// file reads only their first fields. Resources (render_slots.hlsli): the G-buffer's base, the scene's depth, the fill's
// depth and the scene's colour before the transparent pass at fragment texture slots 0 to 3; the bounce's result and
// its probes at read only storage slots 4 and 5; the probes' grid at uniform slot 1.

#include "render_slots.hlsli"
#include "render_ray_bounce_common.hlsli"

DETIP_UNIFORMS(BounceGlowConstants, 0) {
  uint4 g_Samplers[4];          // render_post_dof.hlsl DofConstants' first fields
  float4 g_ScreenSize;          // xy the game's screen, zw the bounce's result's size
  float4 g_ScreenRect;
  float4 g_LightDepth;          // y, z: a reversed depth's view distance, 1 / (depth * y + z)
  float4 g_LightRayBias;
  float4 g_LightRay;            // a pixel's view ray: (uv * w + bias.xy) * xy
  float4 g_LightViewToWorld[3]; // the view back to the world, rows; their w the camera's place
};

DETIP_UNIFORMS(BounceGlowGrid, 1) {
  int4 g_GridCell;    // the probes' grid (render_ray_bounce_common.hlsli BounceGrid): its first cell
  uint4 g_GridSize;   // its size
  float4 g_Grid;      // x the spacing, y the offset off a surface in cells, z the bounce's strength, w the glow's
  uint4 g_Forward;    // x 1 when the fill's depth, the scene's depth and colour and the probes are bound
};

DETIP_TEXTURE(Texture2D<float4>, g_Base, 0);
DETIP_TEXTURE(Texture2D<float4>, g_SceneDepth, 1);
DETIP_TEXTURE(Texture2D<float4>, g_FillDepth, 2);
DETIP_TEXTURE(Texture2D<float4>, g_SceneColour, 3);
DETIP_STORAGE(g_Bounce, 4);
DETIP_STORAGE(g_Probes, 5);

struct DofInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 uv1 : TEXCOORD1;
};

static const float kTintKeepsSurface = 0.3;  // as NativeImprovedGlowPS's
static const float kTintLeast = 0.35;
static const float kForwardAhead = 6.0;      // how far in front of the fill's surface a surface drawn forward is told apart

// A reversed depth's distance along the view.
float ViewDistance(float depth) { return 1.0 / max(depth * g_LightDepth.y + g_LightDepth.z, 1e-20); }

// The glow round a half resolution pixel: 5 by 5 of the result, each weighted by its distance and by how near its
// surface is to the pixel's (its distance from the camera), so the probes' noise is smoothed while the glow keeps the
// edges of what stands in front, the signs' and the props' silhouettes.
float3 GlowRound(uint2 size, uint2 p) {
  const uint4 middle = g_Bounce.Load4((p.y * size.x + p.x) * 16);
  const float distance = asfloat(middle.w);
  float3 sum = 0.0;
  float weight = 0.0;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      const int2 q = int2(p) + int2(x, y);
      if (any(q < 0) || any(q >= int2(size))) {
        continue;
      }
      const uint4 v = g_Bounce.Load4((uint(q.y) * size.x + uint(q.x)) * 16);
      const float d = asfloat(v.w);
      if (abs(d - distance) > distance * 0.03 + 0.2) {
        continue;
      }
      const float w = exp(-float(x * x + y * y) * 0.3);
      sum += float3(f16tof32(v.y >> 16), f16tof32(v.z), f16tof32(v.z >> 16)) * w;
      weight += w;
    }
  }
  return weight > 0.0 ? sum / weight : float3(f16tof32(middle.y >> 16), f16tof32(middle.z), f16tof32(middle.z >> 16));
}

float4 NativeBounceGlowPS(DofInterpolators i) : SV_Target0 {
  const uint2 size = uint2(g_ScreenSize.zw);
  const uint2 p = min(uint2(i.uv * float2(size)), size - 1);
  float3 glow = GlowRound(size, p);
  float3 base = g_Base.SampleLevel(g_BaseSampler, i.uv, 0.0).rgb;
  if (g_Forward.x != 0) {
    const float depth = g_SceneDepth.SampleLevel(g_SceneDepthSampler, i.uv, 0.0).x;
    const float near = ViewDistance(depth);
    const float far = ViewDistance(g_FillDepth.SampleLevel(g_FillDepthSampler, i.uv, 0.0).x);
    if (depth > 0.0 && far - near > kForwardAhead) {
      const float2 ray = (i.uv * g_LightRay.w + g_LightRayBias.xy) * g_LightRay.xy;
      const float4 view = float4(ray * near, -near, 1.0);
      const float3 world = float3(dot(view, g_LightViewToWorld[0]), dot(view, g_LightViewToWorld[1]), dot(view, g_LightViewToWorld[2]));
      const float3 camera = float3(g_LightViewToWorld[0].w, g_LightViewToWorld[1].w, g_LightViewToWorld[2].w);
      BounceGrid grid;
      grid.cell = g_GridCell.xyz;
      grid.size = g_GridSize.xyz;
      grid.params = g_Grid;
      grid.camera = camera;
      grid.result = size;
      float3 bounce;
      float fade;
      BounceProbesAt(g_Probes, grid, world, normalize(camera - world + 1e-4), true, bounce, glow, fade);
      base = g_SceneColour.SampleLevel(g_SceneColourSampler, i.uv, 0.0).rgb;
    }
  }
  float3 surface = min(sqrt(max(base, 0.0)) * 0.9, 0.75);
  const float bright = kTintLeast + (1.0 - kTintLeast) * dot(surface, float3(0.299, 0.587, 0.114));
  surface = lerp(bright.xxx, surface, kTintKeepsSurface);
  return float4(min(glow * surface, 1.0), 1.0);
}
