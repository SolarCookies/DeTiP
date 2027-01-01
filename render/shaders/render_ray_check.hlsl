// The ray tracing check (raytracing/ray_scene.h, docs/native_sdl_raytracing.md 10): a ray for each point of a grid over
// the frame, from the point on the near plane through the point the opaque step rasterised there, traced through the
// scene's top level structure. A ray that hits where the raster drew shows the structures hold that mesh where the
// frame draws it; one that hits nearer shows something in the structures the raster did not draw there.
//
// Candidate hits on alpha tested surfaces are kept or passed over by their texture's alpha (render_ray_common.hlsli),
// as the opaque pass cuts them.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0, the scene's depth and the ray
// scene's texture array at texture slots 0 and 1, its material rows and triangle UVs at read only storage slots 0 and
// 1 (registers t2 and t3), the top level structure after them (SDL GPU binds acceleration structures after the read
// only storage buffers), and the results at read write slot 0, a uint4 a sample (CheckSample in ray_scene.cpp).

#include "render_slots.hlsli"

DETIP_UNIFORMS(RayCheckConstants, 0) {
  row_major float4x4 g_InvViewProjection;  // the game's clip space back to the world
  float4 g_Viewport;                       // the scene's viewport in pixels: x, y, width, height
  uint4 g_Params;                          // x the grid's columns, y its rows, z 1 when the scene's depth is reversed
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);
DETIP_TEXTURE(Texture2DArray<float4>, g_RayAtlas, 1);
DETIP_STORAGE(g_RayMaterials, 2);
DETIP_STORAGE(g_RayUvs, 3);
[[vk::binding(4, 0)]] RaytracingAccelerationStructure g_Scene : register(t4, space0);
DETIP_STORAGE_RW(g_Results, 0);

#include "render_ray_common.hlsli"

// What a sample found.
static const uint kSky = 0;         // the raster drew nothing there (the ray is traced on; its instance says whether it hit)
static const uint kMatch = 1;       // the ray hit within the tolerance of the rasterised point
static const uint kNearer = 2;      // the ray hit something in front of it
static const uint kNotInScene = 3;  // the ray reached the point without a hit: what the raster drew is not in the structures

static const uint kNoInstance = 0xFFFFFFFFu;

// A pixel and its depth back in the world (render_deferred.hlsl WorldOf).
float3 WorldOf(float2 pixel, float depth) {
  const float2 ndc = float2((pixel.x - g_Viewport.x) / g_Viewport.z * 2.0 - 1.0, 1.0 - (pixel.y - g_Viewport.y) / g_Viewport.w * 2.0);
  const float z = g_Params.z ? 1.0 - depth : depth;
  const float4 world = mul(float4(ndc, z, 1.0), g_InvViewProjection);
  return world.xyz / world.w;
}

[numthreads(64, 1, 1)]
void RayCheckCS(uint3 id : SV_DispatchThreadID) {
  const uint samples = g_Params.x * g_Params.y;
  if (id.x >= samples) {
    return;
  }
  const uint2 cell = uint2(id.x % g_Params.x, id.x / g_Params.x);
  const float2 pixel = floor(g_Viewport.xy + (float2(cell) + 0.5) / float2(g_Params.xy) * g_Viewport.zw) + 0.5;
  const float depth = g_Depth.Load(int3(int2(pixel), 0));
  const float near_depth = g_Params.z ? 1.0 : 0.0;
  const float far_depth = 1.0 - near_depth;
  const bool sky = depth == far_depth;

  // From the near plane through the rasterised point (for the sky, a point just short of the far plane).
  const float3 origin = WorldOf(pixel, near_depth);
  const float3 target = WorldOf(pixel, sky ? lerp(far_depth, near_depth, 1e-6) : depth);
  const float distance = length(target - origin);
  const float tolerance = distance * 0.01 + 0.02;
  RayDesc ray;
  ray.Origin = origin;
  ray.Direction = (target - origin) / distance;
  ray.TMin = 0.0;
  ray.TMax = sky ? distance : distance + tolerance;

  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
  query.TraceRayInline(g_Scene, RAY_FLAG_NONE, 0xFF, ray);
  while (query.Proceed()) {
    if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && RayAlphaKeeps(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
      query.CommitNonOpaqueTriangleHit();
    }
  }
  const bool hit = query.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
  const float t = hit ? query.CommittedRayT() : 0.0;

  uint kind = kNotInScene;
  if (sky) {
    kind = kSky;
  } else if (hit && abs(t - distance) <= tolerance) {
    kind = kMatch;
  } else if (hit) {
    kind = kNearer;
  }
  g_Results.Store4(id.x * 16, uint4(kind, hit ? query.CommittedInstanceID() : kNoInstance, asuint(distance), asuint(t)));
}
