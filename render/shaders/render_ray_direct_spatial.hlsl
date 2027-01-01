// Ray traced lights (raytracing/ray_direct.h, docs/native_sdl_raytracing.md 18), after render_ray_direct.hlsl: the
// reservoirs round each half resolution pixel taken in, and the pixel lit.
//
//   RayDirectSpatialCS  the pixel's reservoir and those of a few pixels round it (picked at random within a reach),
//                       each only where it was made for a surface like the pixel's (its distance from the camera within
//                       10%, its facing within about 25 degrees), each held point weighed by how much it would light
//                       this pixel's surface; one kept. Its shadow ray, and its light times its weight W is the pixel's
//                       light (the light that lights the surface's own colour, a sample in render_ray_direct_accumulate.hlsl's
//                       layout). The reservoir is kept for the next frame, with no weight where the point was in shadow.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the scene's depth, the G-buffer's
// normal and the ray scene's texture array at texture slots 0 to 2; the ray scene's material rows and triangle UVs and
// this frame's reservoirs (render_ray_direct.hlsl's) at read only storage slots 0 to 2 (registers t3 to t5); the top
// level structure after them (t6); the reservoirs kept and the samples at read write slots 0 and 1.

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
DETIP_STORAGE(g_RayMaterials, 3);
DETIP_STORAGE(g_RayUvs, 4);
DETIP_STORAGE(g_Temporal, 5);
[[vk::binding(6, 0)]] RaytracingAccelerationStructure g_Scene : register(t6, space0);
DETIP_STORAGE_RW(g_Reservoirs, 0);
DETIP_STORAGE_RW(g_Samples, 1);

#include "render_ray_common.hlsli"
#include "render_ray_emit.hlsli"
#include "render_ray_direct_common.hlsli"

void StoreSample(uint index, float3 light, float distance) {
  const float3 l = min(max(light, 0.0), 64.0);
  g_Samples.Store4(index * 16, uint4(f32tof16(l.r) | (f32tof16(l.g) << 16), f32tof16(l.b), 0u, asuint(distance)));
}

[numthreads(8, 8, 1)]
void RayDirectSpatialCS(uint3 id : SV_DispatchThreadID) {
  if (id.x >= g_Params.x || id.y >= g_Params.y) {
    return;
  }
  const uint index = id.y * g_Params.x + id.x;
  float3 world, n;
  float distance;
  if (!DirectSurface(id.xy, world, n, distance)) {
    StoreReservoir(g_Reservoirs, index, EmptyReservoir());
    StoreSample(index, 0.0, 0.0);  // no surface
    return;
  }
  uint seed = DirectHash(id.x * 7919u + id.y * 104729u) ^ DirectHash(g_Params.w * 26699u + 13u);

  // The pixel's own reservoir.
  const Reservoir own = LoadReservoir(g_Temporal, index);
  Reservoir r = EmptyReservoir();
  r.surface_normal = n;
  r.distance = distance;
  float target;
  DirectLightOf(world, n, own.position, own.normal, own.light, target);
  ReservoirTake(r, own.position, own.normal, own.light, target, target * own.w * own.m, own.m, seed);

  // The neighbours' made for a surface like this one.
  for (uint k = 0; k < g_Counts.y; ++k) {
    const float angle = DirectRandom(seed) * 6.2831853;
    const float reach = sqrt(DirectRandom(seed)) * g_Emit.w;
    const int2 q = int2(id.xy) + int2(round(float2(cos(angle), sin(angle)) * reach));
    if (any(q < 0) || any(q >= int2(g_Params.xy)) || all(q == int2(id.xy))) {
      continue;
    }
    const Reservoir other = LoadReservoir(g_Temporal, uint(q.y) * g_Params.x + uint(q.x));
    if (other.distance <= 0.0 || abs(other.distance - distance) > distance * 0.1 || dot(other.surface_normal, n) < 0.9 || !(other.w > 0.0)) {
      continue;
    }
    DirectLightOf(world, n, other.position, other.normal, other.light, target);
    ReservoirTake(r, other.position, other.normal, other.light, target, target * other.w * other.m, other.m, seed);
  }
  ReservoirFinish(r);

  // The kept point's light, in its shadow.
  float3 light = 0.0;
  if (r.w > 0.0) {
    if (DirectSees(DirectOrigin(world, n, distance), r.position, r.normal)) {
      light = DirectLightOf(world, n, r.position, r.normal, r.light, target) * r.w;
    } else {
      r.w = 0.0;
    }
  }
  StoreReservoir(g_Reservoirs, index, r);
  StoreSample(index, light, distance);
}
