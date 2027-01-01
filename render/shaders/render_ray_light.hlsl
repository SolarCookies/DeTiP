// The ray traced lighting (raytracing/ray_lighting.h, docs/native_sdl_raytracing.md 12): at half the frame's resolution,
// rays from the point each pixel of the G-buffer shows, traced through the scene's top level structure (ray_scene.h),
// then gathered over the frames before.
//
//   RayLightCS         one sample a half resolution pixel, from the full resolution pixel at twice its place: the
//                      shadow of the pixel's main light (the sun, or a room's first light), of a room's second light,
//                      of one of the improved lighting's point lights picked by how much it lights the point, and
//                      a short occlusion ray over the hemisphere of its normal. Written as four bytes and the point's
//                      distance from the camera (RayNoisy).
//
// render_ray_accumulate.hlsl gathers the samples over the frames (the temporal denoise), and the lighting pass
// (render_deferred.hlsl) and the screen mask (render_ray_mask.hlsl) read the result back at full resolution
// (render_ray_read.hlsli).
//
// Stylised, as the improved lighting is (docs/native_deferred.md 3.1): a light is a small sphere (the sun a small disc),
// so shadows soften with distance from what casts them; the occlusion's rays are short.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the scene's depth, the G-buffer's
// normal and the ray scene's texture array at texture slots 0 to 2; its material rows, triangle UVs and the point lights
// at read only storage slots 0 to 2 (registers t3 to t5); the top level structure after them (t6); the samples at read
// write slot 0. RayAccumulateCS is render_ray_accumulate.hlsl.

#include "render_slots.hlsli"
#include "render_gbuffer.hlsli"

static const uint kRayRows = 12;   // deferred/deferred_lighting.h kMaxLightRows
static const uint kRayRooms = 2;   // kMaxRooms

// RayLightConstants::params.z.
static const uint kRayReversed = 1;
static const uint kRayShadows = 2;
static const uint kRayOcclusion = 4;

// LightKind and SunShadow (deferred/deferred_lighting.h).
static const uint kRayKindSun = 0;
static const uint kRayKindGround = 1;
static const uint kRayKindRoom = 2;

static const uint kRayMaskCaster = 2;  // raytracing/ray_scene.h
static const uint kRayMaskGround = 4;

// A pixel and its depth back in the world, through the camera the fill drew with (render_deferred.hlsl WorldOf).
float3 RayWorldOf(float4x4 inv_view_projection, float4 viewport, bool reversed, float2 pixel, float depth) {
  const float2 ndc = float2((pixel.x - viewport.x) / viewport.z * 2.0 - 1.0, 1.0 - (pixel.y - viewport.y) / viewport.w * 2.0);
  const float z = reversed ? 1.0 - depth : depth;
  const float4 world = mul(float4(ndc, z, 1.0), inv_view_projection);
  return world.xyz / world.w;
}

// A small hash (PCG), for the samples' random numbers.
uint RayHash(uint v) {
  const uint state = v * 747796405u + 2891336453u;
  const uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
  return (word >> 22u) ^ word;
}

float RayRandom(inout uint seed) {
  seed = RayHash(seed);
  return float(seed >> 8) * (1.0 / 16777216.0);
}

// Two vectors at right angles to n and to each other.
void RayBasis(float3 n, out float3 t, out float3 b) {
  const float3 up = abs(n.z) < 0.999 ? float3(0.0, 0.0, 1.0) : float3(1.0, 0.0, 0.0);
  t = normalize(cross(up, n));
  b = cross(n, t);
}

// ---- RayLightCS ----

DETIP_UNIFORMS(RayLightConstants, 0) {
  row_major float4x4 g_InvViewProjection;  // the game's clip space back to the world
  float4 g_Viewport;                       // the fill's viewport in pixels: x, y, width, height
  float4 g_Camera;                         // xyz the camera's place
  float4 g_Soft;                           // x the sun disc's radius (its tangent), y a light's radius over its reach, z the occlusion's reach, w the offset off a surface per unit of distance
  uint4 g_Params;                          // x, y the half resolution's size, z kRay* flags, w the frame (the samples' seed)
  float4 g_RowLights[kRayRows];            // a row's sun: xyz the way its light travels, w its kind (kRayKind*)
  uint4 g_RowShadows[kRayRows];            // x the row's sun shadow (SunShadow: 0 none), y its room
  float4 g_RowRanges[kRayRows];            // the depth row of the row's widest shadow map (a point's depth in it: dot(world, xyz) + w), 0 for none
  row_major float4x4 g_RowMaps[kRayRows];  // the world into that map's texture space (projective), all 0 for none
  float4 g_RoomLights[kRayRooms * 2];      // each room's two lights: xyz where it is, w its reach
  float4 g_ShadowFade;                     // the game's fade of the ground's sun shadow: xyz a point, w the radius round it (0 by day)
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);
DETIP_TEXTURE(Texture2D<float4>, g_GNormal, 1);
DETIP_TEXTURE(Texture2DArray<float4>, g_RayAtlas, 2);
DETIP_STORAGE(g_RayMaterials, 3);
DETIP_STORAGE(g_RayUvs, 4);
DETIP_STORAGE(g_PointLights, 5);
[[vk::binding(6, 0)]] RaytracingAccelerationStructure g_Scene : register(t6, space0);
DETIP_STORAGE_RW(g_Samples, 0);

#include "render_ray_common.hlsli"
#include "render_light_cone.hlsli"

// The point lights' buffer (render_lighting.hlsli PointLightsAt).
static const uint kRayPointLightsMax = 256;
static const uint kRayPointTileWords = 32;
static const uint kRayPointFirstTile = 16 + kRayPointLightsMax * 32;

// Whether a ray from `origin` reaches `distance` along `direction` with nothing in the way (alpha tested surfaces cut
// by their texture, as the opaque pass cuts them): 1 lit, 0 in shadow.
float RayVisible(float3 origin, float3 direction, float distance, uint mask) {
  RayDesc ray;
  ray.Origin = origin;
  ray.Direction = direction;
  ray.TMin = 0.0;
  ray.TMax = distance;
  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> query;
  query.TraceRayInline(g_Scene, RAY_FLAG_NONE, mask, ray);
  while (query.Proceed()) {
    if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && RayAlphaKeeps(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
      query.CommitNonOpaqueTriangleHit();
    }
  }
  return query.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 0.0 : 1.0;
}

// How far a ray goes before it hits something, up to `distance`.
float RayDistance(float3 origin, float3 direction, float distance, uint mask = 0xFF) {
  RayDesc ray;
  ray.Origin = origin;
  ray.Direction = direction;
  ray.TMin = 0.0;
  ray.TMax = distance;
  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
  query.TraceRayInline(g_Scene, RAY_FLAG_NONE, mask, ray);
  while (query.Proceed()) {
    if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && RayAlphaKeeps(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
      query.CommitNonOpaqueTriangleHit();
    }
  }
  return query.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? query.CommittedRayT() : distance;
}

// The shadow of a light at `light` (its reach in w), seen as a small sphere: a ray to a random point of it, stopped a
// little short so the light's own lamp does not shade it.
float PointVisible(float3 origin, float4 light, inout uint seed) {
  const float radius = max(light.w * g_Soft.y, 0.25);
  const float u = RayRandom(seed) * 2.0 - 1.0;
  const float a = RayRandom(seed) * 6.2831853;
  const float s = sqrt(max(1.0 - u * u, 0.0));
  const float r = pow(RayRandom(seed), 1.0 / 3.0) * radius;
  const float3 target = light.xyz + float3(s * cos(a), s * sin(a), u) * r;
  const float3 to_light = target - origin;
  const float distance = length(to_light);
  if (distance <= radius * 1.05 + 0.05) {
    return 1.0;  // inside the light
  }
  return RayVisible(origin, to_light / distance, distance - radius - 0.05, 0xFF);
}

// The sun's shadow: a ray toward a random point of its disc (`toward` the way to it), through what the game's shadow
// passes cast (ray_scene.h kRayMaskCaster), and only as far as the shadow map's own near plane (`range`, its depth row:
// depth 0 there), so the sun's shadows fall from what the game's own fall from: a caster the map would not hold casts
// none.
float SunVisible(float3 origin, float3 toward, float4 range, inout uint seed) {
  float reach = 100000.0;
  const float per_unit = -dot(toward, range.xyz);  // how fast the map's depth falls toward the sun
  if (per_unit > 1e-8) {
    reach = max(dot(origin, range.xyz) + range.w, 0.0) / per_unit;
  }
  float3 t, b;
  RayBasis(toward, t, b);
  const float r = sqrt(RayRandom(seed)) * g_Soft.x;
  const float a = RayRandom(seed) * 6.2831853;
  const float3 direction = normalize(toward + (t * cos(a) + b * sin(a)) * r);
  return RayVisible(origin, direction, reach, kRayMaskCaster);
}

// One of the improved lighting's point lights in the pixel's tile, picked by how much it lights the point (the pool
// and the facing of PointLightsAt), and its shadow: over the frames gathered, the lights' shadows weighted by their
// light. 1 where none lights the point.
float PointLightsVisible(float2 pixel, float3 world, float3 origin, float3 n, inout uint seed) {
  const uint4 header = g_PointLights.Load4(0);
  if (header.x == 0) {
    return 1.0;
  }
  const uint2 tile = min(uint2(pixel) / header.w, header.yz - 1);
  const uint first = kRayPointFirstTile + (tile.y * header.y + tile.x) * kRayPointTileWords * 4;
  const uint count = min(g_PointLights.Load(first), kRayPointTileWords - 1);
  float total = 0.0;
  for (uint k = 0; k < count; ++k) {
    const uint at = 16 + g_PointLights.Load(first + 4 + k * 4) * 32;
    const float4 light = asfloat(g_PointLights.Load4(at));
    const uint4 shine = g_PointLights.Load4(at + 16);
    const float3 colour = asfloat(shine.xyz);
    const float3 to_light = light.xyz - world;
    const float near = dot(to_light, to_light) / (light.w * light.w);
    if (near < 1.0) {
      const float facing = saturate((dot(n, normalize(to_light)) + 0.35) / 1.35) * LightCone(shine.w, -normalize(to_light));
      total += dot(colour, float3(0.299, 0.587, 0.114)) * (1.0 - near) * (1.0 - near) * facing;
    }
  }
  if (total <= 1e-5) {
    return 1.0;
  }
  float pick = RayRandom(seed) * total;
  for (uint j = 0; j < count; ++j) {
    const uint at = 16 + g_PointLights.Load(first + 4 + j * 4) * 32;
    const float4 light = asfloat(g_PointLights.Load4(at));
    const uint4 shine = g_PointLights.Load4(at + 16);
    const float3 colour = asfloat(shine.xyz);
    const float3 to_light = light.xyz - world;
    const float near = dot(to_light, to_light) / (light.w * light.w);
    if (near < 1.0) {
      const float facing = saturate((dot(n, normalize(to_light)) + 0.35) / 1.35) * LightCone(shine.w, -normalize(to_light));
      pick -= dot(colour, float3(0.299, 0.587, 0.114)) * (1.0 - near) * (1.0 - near) * facing;
      if (pick <= 0.0) {
        return PointVisible(origin, light, seed);
      }
    }
  }
  return 1.0;
}

// How open the point is: a ray over the hemisphere of its normal (cosine weighted), 1 when it goes the occlusion's
// reach without a hit, less the nearer it hits. `mask` the instances it can hit (the ground's points leave the ground
// out).
float OcclusionOf(float3 origin, float3 n, uint mask, inout uint seed) {
  float3 t, b;
  RayBasis(n, t, b);
  const float r = sqrt(RayRandom(seed));
  const float a = RayRandom(seed) * 6.2831853;
  const float3 direction = normalize(t * (r * cos(a)) + b * (r * sin(a)) + n * sqrt(max(1.0 - r * r, 0.0)));
  const float reach = g_Soft.z;
  const float shut = 1.0 - saturate(RayDistance(origin, direction, reach, mask) / reach);
  return 1.0 - shut * shut;  // a near hit shades it most, one near the reach hardly
}

// How much of the ground's sun shadow shows at the point, as the game's screen mask fades it (render_terrain.hlsl
// ScreenMaskShadow, its quirk kept: the offset's y is replaced by 1 / radius before its length is taken): at night the
// shadow fades out within the radius round g_ShadowFade's point; by day (radius 0) it shows whole.
float GroundShadowShare(float3 world) {
  if (g_ShadowFade.w <= 1e-6) {
    return 1.0;
  }
  const float inv = 1.0 / g_ShadowFade.w;
  float3 offset = world - g_ShadowFade.xyz;
  offset.y = inv;
  return saturate(sqrt(dot(offset, offset)) * inv);
}

// The four results as bytes, x the lowest.
uint PackBytes(float4 v) {
  const uint4 b = uint4(saturate(v) * 255.0 + 0.5);
  return b.x | (b.y << 8) | (b.z << 16) | (b.w << 24);
}

[numthreads(8, 8, 1)]
void RayLightCS(uint3 id : SV_DispatchThreadID) {
  if (id.x >= g_Params.x || id.y >= g_Params.y) {
    return;
  }
  const uint at = (id.y * g_Params.x + id.x) * 8;
  const int2 texel = int2(id.xy * 2);
  const float4 packed = g_GNormal.Load(int3(texel, 0));
  const uint flags = uint(packed.w + 0.5);
  if ((flags & kGBufferWritten) == 0) {
    g_Samples.Store2(at, uint2(0xFFFFFFFFu, 0u));  // no surface: lit and open, with no distance
    return;
  }
  const float2 pixel = float2(texel) + 0.5;
  const float3 world = RayWorldOf(g_InvViewProjection, g_Viewport, (g_Params.z & kRayReversed) != 0, pixel, g_Depth.Load(int3(texel, 0)));
  const float distance = length(world - g_Camera.xyz);
  const float3 n = OctahedralDecode(packed.xy);
  const float3 origin = world + n * (0.02 + distance * g_Soft.w);
  uint seed = RayHash(id.x + id.y * 65536u) ^ RayHash(g_Params.w * 9781u + 1u);

  const uint row = min(flags >> kGBufferRowShift, kRayRows - 1);
  const uint kind = uint(g_RowLights[row].w + 0.5);
  float4 result = 1.0;
  if (g_Params.z & kRayShadows) {
    // Where the game's widest shadow map covers the point (its own sun shadows end at the map's edge, fading where it
    // says so): the sun is traced there only, fading out over the map's last twentieth, so distant scenery stays lit as
    // the game draws it.
    float covered = 0.0;
    const float4 projected = mul(float4(world, 1.0), g_RowMaps[row]);
    if (projected.w > 1e-6) {
      const float2 uv = projected.xy / projected.w;
      const float2 edge = saturate(0.5 - abs(uv - 0.5));
      covered = saturate(min(edge.x, edge.y) * 20.0);
    }
    if (kind == kRayKindRoom) {
      const uint room = min(g_RowShadows[row].y, kRayRooms - 1);
      result.x = PointVisible(origin, g_RoomLights[room * 2], seed);
      result.y = PointVisible(origin, g_RoomLights[room * 2 + 1], seed);
    } else if ((kind == kRayKindGround || g_RowShadows[row].x != 0) && covered > 0.0) {
      result.x = lerp(1.0, SunVisible(origin, -g_RowLights[row].xyz, g_RowRanges[row], seed), covered * (kind == kRayKindGround ? GroundShadowShare(world) : 1.0));
    }
    if (kind != kRayKindRoom) {
      result.z = PointLightsVisible(pixel, world, origin, n, seed);
    }
  }
  if (g_Params.z & kRayOcclusion) {
    result.w = OcclusionOf(origin, n, kind == kRayKindGround ? 0xFFu & ~kRayMaskGround : 0xFFu, seed);
  }
  g_Samples.Store2(at, uint2(PackBytes(result), asuint(distance)));
}
