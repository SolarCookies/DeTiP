// The ray traced bounce's probes (raytracing/ray_bounce.h, docs/native_sdl_raytracing.md 13): a grid of probes round
// where the camera looks, each an ambient cube (six directions, RGB) of the light that reaches it, gathered over the
// frames, in two sets:
//
//   bounce  the light that comes back off what its rays hit: the hit surface's colour (its material row's albedo,
//           render_ray_common.hlsli) lit by the sun where the sun reaches it, by the frame's rooms' lights where they
//           do, through their projected textures and gobos, and by the emitters it sees (render_ray_emit.hlsli: a
//           point resampled from a few candidates, EmitterAt); a glowing surface takes no emitter light
//   glow    the emitters' light at the probe (docs/native_sdl_raytracing.md 18): each ray's thread picks an emitter
//           point by power and traces its shadow ray, so the glow falls only where the glowing texels can see; left
//           out (g_Emit.z 0) while the ray traced lights light it at each pixel
//
//   RayBounceTraceCS   a thread group a probe slot, a thread a ray: every frame half the probes (a checkerboard that
//                      swaps each frame) trace and take the new samples in; the other half keep what they had. A slot
//                      whose cell is not the one the grid now gives it (the grid moved with the camera) starts again.
//
// render_ray_bounce_apply.hlsl reads them at each pixel's point.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the ray scene's texture array at
// texture slot 0, the rooms' projected textures at 1 to 4 (room r's light k at 1 + 2r + k), their second lights' cube
// gobos at 5 and 6 and the glowing textures at 7; its material rows, triangle UVs, the emitters' triangles and powers and
// the frame before's probes at read only storage slots 8 to 12; the top level structure after them (t13); this frame's
// probes at read write slot 0.

#include "render_slots.hlsli"

static const uint kBounceRooms = 2;  // deferred/deferred_lighting.h kMaxRooms

DETIP_UNIFORMS(RayBounceTraceConstants, 0) {
  int4 g_GridCell;           // xyz the grid's first cell, w 1 when there is no history (every slot starts again)
  float4 g_Grid;             // x the spacing, y how far a bounce ray goes, z the least share a new sample takes, w the offset off a hit
  uint4 g_Params;            // xyz the grid's size, w the frame
  float4 g_SunDirection;     // xyz the way the sun's light travels, w 1 when the frame has a sun
  float4 g_SunColour;
  float4 g_RoomLights[kBounceRooms * 2];   // room r's light k at 2r + k: xyz where, w the game's scale of its fall off (render_lighting.hlsli AddRoomLight)
  float4 g_RoomColours[kBounceRooms * 2];  // rgb the colour times the intensity, w the intensity (0 for none)
  row_major float3x4 g_Rotation;           // the frame's turn of the rays' directions
  row_major float4x4 g_RoomMaps[kBounceRooms * 2];  // the room's row's world to each spot's projective space (its map)
  float4 g_RoomOrientation[kBounceRooms * 3];       // mode 5: the second light's orientation rows (room r's at 3r), its gobo's lookup
  float4 g_RoomUnit[kBounceRooms];                  // mode 5: where that lookup measures from
  uint4 g_RoomFlags;                                // x, y each room's flags (render_lighting.hlsli kRoom*), z the rooms
  float4 g_Emit;                                    // x the emitters' gain, y the nearest their light is measured from, z 1 when the glow is traced
};

DETIP_TEXTURE(Texture2DArray<float4>, g_RayAtlas, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Room0Projector0, 1);
DETIP_TEXTURE(Texture2D<float4>, g_Room0Projector1, 2);
DETIP_TEXTURE(Texture2D<float4>, g_Room1Projector0, 3);
DETIP_TEXTURE(Texture2D<float4>, g_Room1Projector1, 4);
DETIP_TEXTURE(TextureCube<float4>, g_Room0Gobo, 5);
DETIP_TEXTURE(TextureCube<float4>, g_Room1Gobo, 6);
DETIP_TEXTURE(Texture2DArray<float4>, g_EmitTextures, 7);
DETIP_STORAGE(g_RayMaterials, 8);
DETIP_STORAGE(g_RayUvs, 9);
DETIP_STORAGE(g_EmitTriangles, 10);
DETIP_STORAGE(g_EmitPowers, 11);
DETIP_STORAGE(g_Previous, 12);
[[vk::binding(13, 0)]] RaytracingAccelerationStructure g_Scene : register(t13, space0);
DETIP_STORAGE_RW(g_Probes, 0);

#define DETIP_EMITTER_TEXELS
#define DETIP_EMITTER_PICKS
#include "render_ray_common.hlsli"
#include "render_ray_emit.hlsli"
#include "render_ray_bounce_common.hlsli"
#include "render_lighting.hlsli"

static const uint kRays = 32;          // a thread group's threads: a ray each
static const uint kRayMaskCaster = 2;  // raytracing/ray_scene.h

uint BounceHash(uint v) {
  const uint state = v * 747796405u + 2891336453u;
  const uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
  return (word >> 22u) ^ word;
}

float BounceRandom(inout uint seed) {
  seed = BounceHash(seed);
  return float(seed >> 8) * (1.0 / 16777216.0);
}

// The nth of `count` directions spread evenly over the sphere (a spherical Fibonacci lattice).
float3 SphereDirection(uint n, uint count) {
  const float golden = 2.39996323;
  const float y = 1.0 - (float(n) + 0.5) * (2.0 / float(count));
  const float r = sqrt(max(1.0 - y * y, 0.0));
  const float a = golden * float(n);
  return float3(cos(a) * r, y, sin(a) * r);
}

// Whether a ray reaches `distance` with nothing in the way (alpha tested surfaces cut by their texture).
float BounceVisible(float3 origin, float3 direction, float distance, uint mask) {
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

// A room light's light at a point, as the game's room lights fall off (render_lighting.hlsli AddRoomLight: its strength
// times its w over the distance), half facing (the hit's normal is not known), through a shadow ray.
float3 RoomLightAt(float3 p, float4 light, float3 strength) {
  if (all(strength <= 0.0) || light.w <= 0.0) {
    return 0.0;
  }
  const float3 to_light = light.xyz - p;
  const float d = max(length(to_light), 1.0);
  return strength * (light.w / d) * 0.5 * BounceVisible(p, to_light / d, max(d - 1.0, 0.0), 0xFF);
}

// Where a point lies on a spot's map (its projective space), and whether it is on it, as the game's room lighting asks
// (RoomLightOf OnMap).
float2 SpotUv(float3 p, uint light, out bool on) {
  const float4 projected = mul(float4(p, 1.0), g_RoomMaps[light]);
  if (projected.w <= 1e-6) {
    on = false;
    return 0.0;
  }
  const float2 uv = Projected(projected);
  on = OnMap(uv);
  return uv;
}

// A room's projected texture and its gobo at a point, from the room's own slots (room 0's or room 1's).
float3 RoomProjector(uint room, uint light, float2 uv) {
  if (room == 0) {
    return light == 0 ? g_Room0Projector0.SampleLevel(g_Room0Projector0Sampler, uv, 0.0).rgb : g_Room0Projector1.SampleLevel(g_Room0Projector1Sampler, uv, 0.0).rgb;
  }
  return light == 0 ? g_Room1Projector0.SampleLevel(g_Room1Projector0Sampler, uv, 0.0).rgb : g_Room1Projector1.SampleLevel(g_Room1Projector1Sampler, uv, 0.0).rgb;
}

float3 RoomGoboCube(uint room, float3 direction) {
  return room == 0 ? g_Room0Gobo.SampleLevel(g_Room0GoboSampler, direction, 0.0).rgb : g_Room1Gobo.SampleLevel(g_Room1GoboSampler, direction, 0.0).rgb;
}

// One room's two lights at a point as RoomLightOf lights it, their projected textures and gobos with them (their shadows
// are the shadow rays'): mode 5 a spot (its texture, its colour times its intensity, inside its map) and a point light
// through its gobo; mode 6 two spots (their textures and intensities, each inside its map).
float3 RoomLightsOf(uint room, float3 p) {
  const uint flags = room == 0 ? g_RoomFlags.x : g_RoomFlags.y;
  const uint first = room * 2;
  float3 light = 0.0;
  bool on0, on1;
  const float2 uv0 = SpotUv(p, first, on0);
  const float3 lit0 = on0 && (flags & kRoomProjector0) ? RoomProjector(room, 0, uv0) : 1.0;
  if (flags & kRoomSpot) {
    light += RoomLightAt(p, g_RoomLights[first], lit0 * g_RoomColours[first].rgb * g_RoomColours[first].w * (on0 ? 1.0 : 0.0));
    RoomLighting gobo = (RoomLighting)0;
    gobo.orientation[0] = g_RoomOrientation[room * 3];
    gobo.orientation[1] = g_RoomOrientation[room * 3 + 1];
    gobo.orientation[2] = g_RoomOrientation[room * 3 + 2];
    gobo.unit_position = g_RoomUnit[room];
    float3 strength = g_RoomColours[first + 1].rgb * g_RoomColours[first + 1].w;
    if ((flags & kRoomSecondLight) && (flags & kRoomGoboCube)) {
      strength *= RoomGoboCube(room, GoboDirection(gobo, p));
    } else if ((flags & kRoomSecondLight) && (flags & kRoomProjector1)) {
      strength *= RoomProjector(room, 1, GoboUv(gobo, p).yx);
    }
    light += RoomLightAt(p, g_RoomLights[first + 1], strength);
  } else if (flags & kRoomDualSpot) {
    const float2 uv1 = SpotUv(p, first + 1, on1);
    const float3 lit1 = on1 && (flags & kRoomProjector1) ? RoomProjector(room, 1, uv1) : 1.0;
    light += RoomLightAt(p, g_RoomLights[first], lit0 * g_RoomColours[first].w * (on0 ? 1.0 : 0.0));
    light += RoomLightAt(p, g_RoomLights[first + 1], lit1 * g_RoomColours[first + 1].w * (on1 ? 1.0 : 0.0));
  }
  return light;
}

// Every room's lights at a point (Look Inside's bedroom, the mate room, a house's rooms seen together).
float3 RoomLightsAt(float3 p) {
  float3 light = 0.0;
  for (uint room = 0; room < min(g_RoomFlags.z, kBounceRooms); ++room) {
    light += RoomLightsOf(room, p);
  }
  return light;
}

// The emitter candidates a bounce sample weighs before it traces one shadow ray (EmitterAt).
static const uint kEmitterCandidates = 8;

// The emitters' light at a point (before their gain), resampled (docs/native_sdl_raytracing.md 19): kEmitterCandidates
// points picked by power (render_ray_emit.hlsli EmitterSample), each weighed by the light it would give the point
// unshadowed over the chance it was picked with, one kept by its share of the weights, and only that one's shadow ray
// traced; its light times the weights' mean over its own estimates the light of every emitter. Taken from every side
// (`up` false) or as a surface facing up takes it (the ground), with the distance held above g_Emit.y; the way the kept
// point lies in `direction`. 0 where it is not seen or nothing glows. A probe sees a glowing thing over many frames and
// rays, so picking among a few candidates by their light at the point, not by their power alone, keeps a near glow from
// being missed and a far bright one from being picked for nothing.
float3 EmitterAt(float3 p, bool up, inout uint seed, out float3 direction) {
  direction = 0.0;
  float sum = 0.0;
  float kept_target = 0.0;
  float3 kept_light = 0.0;
  float3 kept_direction = 0.0;
  float kept_distance = 0.0;
  float kept_clearance = 0.0;
  for (uint k = 0; k < kEmitterCandidates; ++k) {
    EmitterPoint e;
    if (!EmitterSample(float3(BounceRandom(seed), BounceRandom(seed), BounceRandom(seed)), e)) {
      continue;
    }
    float3 toward;
    float distance;
    const float3 lit = EmitterLightAt(p, float3(0.0, 1.0, 0.0), up, e.position, e.normal, e.light, g_Emit.y, toward, distance);
    const float target = EmitterBrightness(lit);
    const float weight = target / e.density;
    sum += weight;
    if (weight > 0.0 && BounceRandom(seed) * sum <= weight) {
      kept_target = target;
      kept_light = lit;
      kept_direction = toward;
      kept_distance = distance;
      kept_clearance = EmitterClearance(e.normal);
    }
  }
  if (!(kept_target > 0.0)) {
    return 0.0;
  }
  direction = kept_direction;
  const float3 lit = kept_light * (sum / (float(kEmitterCandidates) * kept_target));
  const float stop = kept_distance - 0.02 - kept_distance * 0.002 - kept_clearance;
  return stop <= 0.0 ? lit : lit * BounceVisible(p, direction, stop, 0xFF);
}

// What a bounce ray from the probe brings back: the light off what it hits (0 when it hits nothing). Which side of a
// triangle is its front is not known here (the game's draws choose their own winding, and mirrored instances flip it),
// so every hit is lit alike; a probe inside something closed (a rock, a house's walls) finds the sun cut off by it and
// brings back little.
float3 BounceRay(float3 probe, float3 direction, inout uint seed) {
  RayDesc ray;
  ray.Origin = probe;
  ray.Direction = direction;
  ray.TMin = 0.0;
  ray.TMax = g_Grid.y;
  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
  query.TraceRayInline(g_Scene, RAY_FLAG_NONE, 0xFF, ray);
  while (query.Proceed()) {
    if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && RayAlphaKeeps(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
      query.CommitNonOpaqueTriangleHit();
    }
  }
  if (query.CommittedStatus() != COMMITTED_TRIANGLE_HIT) {
    return 0.0;
  }
  const RayMaterial material = RayMaterialOf(query.CommittedInstanceID());
  const float3 albedo = RayAlbedo(material);
  const float3 p = probe + direction * max(query.CommittedRayT() - g_Grid.w, 0.0);
  float3 light = 0.0;
  if (g_SunDirection.w > 0.5) {
    const float3 to_sun = -g_SunDirection.xyz;
    // The ground faces up; anything else is taken as half facing the sun (its normal is not known), the shadow ray
    // telling its far side from its near.
    const float facing = (material.flags & kRayMaterialGround) != 0 ? saturate(to_sun.y) : 0.5;
    if (facing > 0.0) {
      light += g_SunColour.rgb * facing * BounceVisible(p, to_sun, 4000.0, kRayMaskCaster);
    }
  }
  light += RoomLightsAt(p);
  // The emitters' light at the hit, half facing them as the sun is (the ground facing up). A glowing surface takes none:
  // what it shows is its own glow, and lit by its own glowing texels from right beside it, a large glowing thing (the
  // Moon on a Stick) brought back a blotch of its own colour under it.
  if ((material.flags & kRayMaterialGlows) == 0) {
    const bool ground = (material.flags & kRayMaterialGround) != 0;
    float3 toward;
    light += EmitterAt(p, ground, seed, toward) * (ground ? 1.0 : 0.5) * g_Emit.x;
  }
  return albedo * light;
}

groupshared float gs_Sums[kRays][kCubeFloats * 2];

// A sample into a cube's six directions (x+, x-, y+, y-, z+, z-), each by how much it faces that way.
void AddToCube(inout float3 cube[6], float3 value, float3 direction) {
  cube[0] += value * max(direction.x, 0.0);
  cube[1] += value * max(-direction.x, 0.0);
  cube[2] += value * max(direction.y, 0.0);
  cube[3] += value * max(-direction.y, 0.0);
  cube[4] += value * max(direction.z, 0.0);
  cube[5] += value * max(-direction.z, 0.0);
}

[numthreads(32, 1, 1)]
void RayBounceTraceCS(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID) {
  const uint slot = group.x;
  const uint3 size = g_Params.xyz;
  const int3 cell = BounceCellOfSlot(slot, g_GridCell.xyz, size);
  const uint at = slot * kProbeWords * 4;
  const uint i = thread.x;

  // What the slot had, when it is the same cell's.
  const bool fresh = g_GridCell.w != 0 || asint(g_Previous.Load(at + kProbeCellWord * 4)) != BouncePackCell(cell) || g_Previous.Load(at + kProbeCountWord * 4) == 0;
  const bool update = ((uint(cell.x + cell.y + cell.z) + g_Params.w) & 1u) == 0 || fresh;
  if (!update) {
    // Kept as it was: each thread copies some of its words.
    for (uint w = i; w < kProbeWords; w += kRays) {
      g_Probes.Store(at + w * 4, g_Previous.Load(at + w * 4));
    }
    return;
  }

  const float3 probe = float3(cell) * g_Grid.x;
  uint seed = BounceHash(slot * 9781u + i * 6271u) ^ BounceHash(g_Params.w * 26699u + 7u);

  // This thread's bounce ray.
  float3 bounce[6] = {0.0.xxx, 0.0.xxx, 0.0.xxx, 0.0.xxx, 0.0.xxx, 0.0.xxx};
  float3 glow[6] = {0.0.xxx, 0.0.xxx, 0.0.xxx, 0.0.xxx, 0.0.xxx, 0.0.xxx};
  const float3 direction = mul(g_Rotation, float4(SphereDirection(i, kRays), 0.0)).xyz;
  const float3 radiance = BounceRay(probe, direction, seed);
  // The irradiance over pi from even samples of the sphere: 4 / n of each sample's light times how much it faces.
  AddToCube(bounce, radiance * (4.0 / float(kRays)), direction);

  // This thread's emitter point: its light over the chance it was picked, an nth of the glow's irradiance over pi.
  if (g_Emit.z > 0.0) {
    float3 toward;
    const float3 g = EmitterAt(probe, false, seed, toward);
    if (any(g > 0.0)) {
      AddToCube(glow, g * (1.0 / float(kRays)), toward);
    }
  }

  [unroll] for (uint c = 0; c < 6; ++c) {
    gs_Sums[i][c * 3 + 0] = bounce[c].r;
    gs_Sums[i][c * 3 + 1] = bounce[c].g;
    gs_Sums[i][c * 3 + 2] = bounce[c].b;
    gs_Sums[i][kCubeFloats + c * 3 + 0] = glow[c].r;
    gs_Sums[i][kCubeFloats + c * 3 + 1] = glow[c].g;
    gs_Sums[i][kCubeFloats + c * 3 + 2] = glow[c].b;
  }
  GroupMemoryBarrierWithGroupSync();

  // Each thread sums some of the words over the rays and blends them with what the probe had.
  const uint count = fresh ? 0u : g_Previous.Load(at + kProbeCountWord * 4);
  const float share = max(1.0 / float(count + 1), g_Grid.z);
  for (uint w = i; w < kCubeFloats * 2; w += kRays) {
    float sum = 0.0;
    for (uint r = 0; r < kRays; ++r) {
      sum += gs_Sums[r][w];
    }
    const float had = fresh ? sum : asfloat(g_Previous.Load(at + w * 4));
    g_Probes.Store(at + w * 4, asuint(lerp(had, sum, share)));
  }
  if (i == 0) {
    g_Probes.Store(at + kProbeCountWord * 4, min(count + 1, 255u));
    g_Probes.Store(at + kProbeCellWord * 4, asuint(BouncePackCell(cell)));
    g_Probes.Store(at + (kProbeWords - 1) * 4, 0u);
    g_Probes.Store(at + (kProbeWords - 2) * 4, 0u);
  }
}
