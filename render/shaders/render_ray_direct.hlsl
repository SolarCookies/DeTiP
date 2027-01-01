// Ray traced lights (raytracing/ray_direct.h, docs/native_sdl_raytracing.md 18): the light of the frame's emitters (the
// glowing texels of the ray scene's glowing draws, raytracing/ray_emitters.h) at each pixel, at half the frame's
// resolution, resampled (ReSTIR: render_ray_direct_common.hlsli's reservoirs).
//
//   RayDirectCS  from the point the full resolution pixel at twice its place shows: candidates, emitter points picked
//                by power and evenly over their triangle (render_ray_emit.hlsli), each weighed by how much it would
//                light the point (its light, both cosines, the distance squared) over the chance it was picked with,
//                and one kept by its share (resampled importance sampling). Its shadow ray: a point the surface does not
//                see keeps no weight, so the frames after do not reuse it. Then the frame before's reservoir where its
//                camera saw this point, when it was made for the same surface, is taken in (its candidates held to a
//                few frames' worth, so a light that moves or goes out is soon forgotten).
//
// render_ray_direct_spatial.hlsl then takes in the reservoirs round each pixel and lights it.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the scene's depth, the G-buffer's
// normal, the ray scene's texture array and the glowing textures at texture slots 0 to 3; the ray scene's material rows
// and triangle UVs, the emitters' triangles and powers and the frame before's reservoirs at read only storage slots 0 to
// 4 (registers t4 to t8); the top level structure after them (t9); the reservoirs at read write slot 0.

#include "render_slots.hlsli"
#include "render_gbuffer.hlsli"

DETIP_UNIFORMS(RayDirectConstants, 0) {
  row_major float4x4 g_InvViewProjection;   // the game's clip space back to the world
  row_major float4x4 g_PrevViewProjection;  // the world into the frame before's clip space
  float4 g_Viewport;                        // the fill's viewport in pixels: x, y, width, height (both frames')
  float4 g_Camera;                          // xyz the camera's place, w the rays' offset off a surface per unit of distance
  float4 g_PrevCamera;                      // xyz the frame before's camera
  uint4 g_Params;                           // x, y the half resolution's size, z kDirect* flags, w the frame (the seed)
  float4 g_Emit;                            // x the emitters' strength, y the nearest a light is measured from, z the candidates the history keeps per this frame's, w the neighbours' reach in half resolution pixels
  uint4 g_Counts;                           // x the candidates a pixel, y the neighbours taken in
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);
DETIP_TEXTURE(Texture2D<float4>, g_GNormal, 1);
DETIP_TEXTURE(Texture2DArray<float4>, g_RayAtlas, 2);
DETIP_TEXTURE(Texture2DArray<float4>, g_EmitTextures, 3);
DETIP_STORAGE(g_RayMaterials, 4);
DETIP_STORAGE(g_RayUvs, 5);
DETIP_STORAGE(g_EmitTriangles, 6);
DETIP_STORAGE(g_EmitPowers, 7);
DETIP_STORAGE(g_Previous, 8);
[[vk::binding(9, 0)]] RaytracingAccelerationStructure g_Scene : register(t9, space0);
DETIP_STORAGE_RW(g_Reservoirs, 0);

#define DETIP_EMITTER_TEXELS
#define DETIP_EMITTER_PICKS
#include "render_ray_common.hlsli"
#include "render_ray_emit.hlsli"
#include "render_ray_direct_common.hlsli"

// The frame before's reservoir where its camera saw the point, when it was made for the same surface: the same distance
// from that camera (within 3% and a tenth of a unit) and the same facing. False where there is none.
bool PreviousReservoir(float3 world, float3 n, out Reservoir previous) {
  previous = EmptyReservoir();
  if ((g_Params.z & kDirectHistory) == 0) {
    return false;
  }
  const float4 clip = mul(float4(world, 1.0), g_PrevViewProjection);
  if (clip.w <= 1e-4) {
    return false;
  }
  const float2 ndc = clip.xy / clip.w;
  const float2 pixel = float2(g_Viewport.x + (ndc.x * 0.5 + 0.5) * g_Viewport.z, g_Viewport.y + (0.5 - ndc.y * 0.5) * g_Viewport.w);
  const int2 p = int2(floor(pixel * 0.5));
  if (any(p < 0) || any(p >= int2(g_Params.xy))) {
    return false;
  }
  previous = LoadReservoir(g_Previous, uint(p.y) * g_Params.x + uint(p.x));
  const float expected = length(world - g_PrevCamera.xyz);
  return previous.distance > 0.0 && abs(previous.distance - expected) <= expected * 0.03 + 0.1 && dot(previous.surface_normal, n) > 0.8 && previous.w > 0.0;
}

[numthreads(8, 8, 1)]
void RayDirectCS(uint3 id : SV_DispatchThreadID) {
  if (id.x >= g_Params.x || id.y >= g_Params.y) {
    return;
  }
  const uint index = id.y * g_Params.x + id.x;
  float3 world, n;
  float distance;
  Reservoir r = EmptyReservoir();
  if (!DirectSurface(id.xy, world, n, distance)) {
    StoreReservoir(g_Reservoirs, index, r);  // no surface
    return;
  }
  r.surface_normal = n;
  r.distance = distance;
  uint seed = DirectHash(id.x + id.y * 65536u) ^ DirectHash(g_Params.w * 9781u + 7u);

  // The candidates.
  const uint candidates = max(g_Counts.x, 1u);
  for (uint k = 0; k < candidates; ++k) {
    EmitterPoint emitted;
    const float3 u = float3(DirectRandom(seed), DirectRandom(seed), DirectRandom(seed));
    if (!EmitterSample(u, emitted)) {
      r.m += 1.0;
      continue;
    }
    const float3 light = emitted.light * g_Emit.x;
    float target;
    DirectLightOf(world, n, emitted.position, emitted.normal, light, target);
    ReservoirTake(r, emitted.position, emitted.normal, light, target, target / emitted.density, 1.0, seed);
  }
  ReservoirFinish(r);
  // The kept point's shadow: one the surface does not see is not reused.
  const float3 origin = DirectOrigin(world, n, distance);
  if (r.w > 0.0 && !DirectSees(origin, r.position, r.normal)) {
    r.w = 0.0;
  }

  // The frame before's reservoir for this surface, its candidates held to g_Emit.z times this frame's.
  Reservoir previous;
  if (PreviousReservoir(world, n, previous)) {
    float target;
    DirectLightOf(world, n, previous.position, previous.normal, previous.light, target);
    const float m = min(previous.m, g_Emit.z * float(candidates));
    Reservoir merged = r;
    merged.sum = r.w * r.target * r.m;
    ReservoirTake(merged, previous.position, previous.normal, previous.light, target, target * previous.w * m, m, seed);
    ReservoirFinish(merged);
    r = merged;
  }
  StoreReservoir(g_Reservoirs, index, r);
}
