// Ray traced reflections from the pixel a fragment shader draws (docs/native_sdl_raytracing.md 16, stage R9): the water's
// (render_terrain.hlsl TerrainWaterRayPS) and the shiny surfaces' that read the game's environment cube
// (render_model.hlsl ModelReflectPS, ModelGBufferReflectPS). One ray along the reflection through the frame's ray scene
// (raytracing/ray_scene.h), its hit lit by the sun through a shadow ray, the way the bounce's rays light theirs
// (render_ray_bounce.hlsl): the surface's colour (its material row's albedo, render_ray_common.hlsli) half facing the
// light, since a hit's normal is not known.
//
// Built only into the ray query entries (DETIP_RAY_QUERIES, render/CMakeLists.txt detip_render_ray_shader). A shader
// including this declares first what render_ray_common.hlsli reads (g_RayAtlas, g_RayMaterials, g_RayUvs) and the top
// level structure as g_Scene.

#ifndef RENDER_RAY_REFLECT_HLSLI
#define RENDER_RAY_REFLECT_HLSLI

#include "render_ray_common.hlsli"

static const uint kReflectMaskCaster = 2;  // raytracing/ray_scene.h kRayMaskCaster
static const float kReflectReach = 1200.0;  // short of the sky's meshes: a ray past the garden's backdrop finds the sky
static const float kReflectSunReach = 4000.0;

struct ReflectHit {
  bool hit;
  float distance;
  uint instance;
};

// The first surface along a ray, alpha tested surfaces cut by their texture as the opaque pass cuts them.
ReflectHit ReflectTrace(float3 origin, float3 direction, float reach) {
  RayDesc ray;
  ray.Origin = origin;
  ray.Direction = direction;
  ray.TMin = 0.0;
  ray.TMax = reach;
  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
  query.TraceRayInline(g_Scene, RAY_FLAG_NONE, 0xFF, ray);
  while (query.Proceed()) {
    if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && RayAlphaKeeps(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
      query.CommitNonOpaqueTriangleHit();
    }
  }
  ReflectHit result;
  result.hit = query.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
  result.distance = result.hit ? query.CommittedRayT() : reach;
  result.instance = result.hit ? query.CommittedInstanceID() : 0;
  return result;
}

// Whether the sun reaches a point: a shadow ray through what casts in the game's shadow passes.
float ReflectSunVisible(float3 p, float3 to_sun) {
  RayDesc ray;
  ray.Origin = p;
  ray.Direction = to_sun;
  ray.TMin = 0.0;
  ray.TMax = kReflectSunReach;
  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> query;
  query.TraceRayInline(g_Scene, RAY_FLAG_NONE, kReflectMaskCaster, ray);
  while (query.Proceed()) {
    if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && RayAlphaKeeps(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
      query.CommitNonOpaqueTriangleHit();
    }
  }
  return query.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 0.0 : 1.0;
}

// The light on a hit: the ambient, and the sun half facing it where the sun reaches it (`sun_direction` the way its light
// travels; a colour of 0 for none, a room's scene).
float3 ReflectLightAt(float3 p, float3 sun_direction, float3 sun_colour, float3 ambient) {
  float3 light = ambient;
  if (any(sun_colour > 0.0)) {
    light += sun_colour * 0.5 * ReflectSunVisible(p, -sun_direction);
  }
  return light;
}

// A hit's surface colour.
float3 ReflectAlbedo(ReflectHit hit) {
  return RayAlbedo(RayMaterialOf(hit.instance));
}

#endif
