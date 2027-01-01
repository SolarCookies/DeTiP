// What the ray traced lights' passes share (raytracing/ray_direct.h, docs/native_sdl_raytracing.md 18): the reservoirs
// of their resampling (ReSTIR, reservoir based spatiotemporal importance resampling of the emitters' light), a pixel's
// point and normal from the G-buffer, random numbers, and the shadow ray. A shader including this declares first the
// G-buffer's depth and normal (g_Depth, g_GNormal), the ray scene (g_Scene and render_ray_common.hlsli's resources) and
// the constants below (RayDirectConstants), and includes render_gbuffer.hlsli, render_ray_common.hlsli and
// render_ray_emit.hlsli.
//
// A reservoir (48 bytes, a half resolution pixel's): the one emitter point it holds of all it has seen (where it is,
// its normal and its light), its weight W (the reciprocal of the point's target over its share of the candidates' sum,
// so the point's light times W estimates the light of all the emitters), how many candidates it has seen (M), and the
// surface it was made for (its normal and its distance from that frame's camera), by which the next frame and the
// pixels round it tell whether it was made for their surface:
//
//   0   the point, W
//   16  the point's normal (two 16 bit fractions, octahedral), its light's red and green (halves), its blue and M
//       (halves), the surface's normal (octahedral)
//   32  the surface's distance (0: no surface), 1 when the point glows all round (a particle's: no normal,
//       render_ray_emit.hlsli kEmitterAllRound), two words spare

#ifndef RENDER_RAY_DIRECT_COMMON_HLSLI
#define RENDER_RAY_DIRECT_COMMON_HLSLI

static const uint kReservoirBytes = 48;

// RayDirectConstants::params' z.
static const uint kDirectReversed = 1;  // the depth is reversed
static const uint kDirectHistory = 2;   // the frame before's reservoirs are this view's

struct Reservoir {
  float3 position;  // the emitter point it holds
  float3 normal;
  float3 light;     // the point's light, the option's strength in it
  float w;          // W: what the point's light is weighed by
  float m;          // the candidates it has seen
  float sum;        // while it is being filled: the candidates' weights summed
  float target;     // the held point's target at the reservoir's own surface
  float3 surface_normal;
  float distance;   // its surface's distance from the camera; 0 for none
};

Reservoir EmptyReservoir() {
  Reservoir r = (Reservoir)0;
  r.normal = float3(0.0, 1.0, 0.0);
  r.surface_normal = float3(0.0, 1.0, 0.0);
  return r;
}

uint PackUnitVector(float3 n) {
  const float2 e = OctahedralEncode(normalize(n));
  const uint2 q = uint2(round(saturate(e * 0.5 + 0.5) * 65535.0));
  return q.x | (q.y << 16);
}

float3 UnpackUnitVector(uint packed) {
  const float2 e = float2(packed & 0xFFFFu, packed >> 16) * (2.0 / 65535.0) - 1.0;
  return OctahedralDecode(e);
}

// Whether a point glows all round (its normal 0).
bool AllRound(float3 normal) { return dot(normal, normal) < 0.25; }

uint4 PackReservoirMiddle(Reservoir r) {
  const float3 light = min(max(r.light, 0.0), 65000.0);
  return uint4(PackUnitVector(AllRound(r.normal) ? float3(0.0, 1.0, 0.0) : r.normal), f32tof16(light.r) | (f32tof16(light.g) << 16), f32tof16(light.b) | (f32tof16(min(r.m, 65000.0)) << 16), PackUnitVector(r.surface_normal));
}

void StoreReservoir(RWByteAddressBuffer buffer, uint index, Reservoir r) {
  const uint at = index * kReservoirBytes;
  buffer.Store4(at, uint4(asuint(r.position), asuint(r.w)));
  buffer.Store4(at + 16, PackReservoirMiddle(r));
  buffer.Store4(at + 32, uint4(asuint(r.distance), AllRound(r.normal) ? 1u : 0u, 0u, 0u));
}

Reservoir LoadReservoir(ByteAddressBuffer buffer, uint index) {
  const uint at = index * kReservoirBytes;
  const uint4 a = buffer.Load4(at);
  const uint4 b = buffer.Load4(at + 16);
  Reservoir r = EmptyReservoir();
  r.position = asfloat(a.xyz);
  r.w = asfloat(a.w);
  r.normal = UnpackUnitVector(b.x);
  r.light = float3(f16tof32(b.y), f16tof32(b.y >> 16), f16tof32(b.z));
  r.m = f16tof32(b.z >> 16);
  r.surface_normal = UnpackUnitVector(b.w);
  const uint2 c = buffer.Load2(at + 32);
  r.distance = asfloat(c.x);
  if (c.y != 0) {
    r.normal = 0.0;  // it glows all round
  }
  return r;
}

// A small hash (PCG), for the random numbers.
uint DirectHash(uint v) {
  const uint state = v * 747796405u + 2891336453u;
  const uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
  return (word >> 22u) ^ word;
}

float DirectRandom(inout uint seed) {
  seed = DirectHash(seed);
  return float(seed >> 8) * (1.0 / 16777216.0);
}

// A pixel and its depth back in the world, through the camera the fill drew with (render_deferred.hlsl WorldOf).
float3 DirectWorldOf(float2 pixel, float depth) {
  const float2 ndc = float2((pixel.x - g_Viewport.x) / g_Viewport.z * 2.0 - 1.0, 1.0 - (pixel.y - g_Viewport.y) / g_Viewport.w * 2.0);
  const float z = (g_Params.z & kDirectReversed) != 0 ? 1.0 - depth : depth;
  const float4 world = mul(float4(ndc, z, 1.0), g_InvViewProjection);
  return world.xyz / world.w;
}

// The surface a half resolution pixel shows: the full resolution pixel at twice its place. False where the fill drew
// nothing.
bool DirectSurface(uint2 half_pixel, out float3 world, out float3 n, out float distance) {
  const int2 texel = int2(half_pixel * 2);
  const float4 packed = g_GNormal.Load(int3(texel, 0));
  world = 0.0;
  n = float3(0.0, 1.0, 0.0);
  distance = 0.0;
  if ((uint(packed.w + 0.5) & kGBufferWritten) == 0) {
    return false;
  }
  world = DirectWorldOf(float2(texel) + 0.5, g_Depth.Load(int3(texel, 0)));
  n = normalize(OctahedralDecode(packed.xy));
  distance = length(world - g_Camera.xyz);
  return true;
}

// The unshadowed light an emitter point gives a surface (render_ray_emit.hlsli EmitterLightAt), and its target: how
// bright that is, by which the resampling favours the points that light the surface most.
float3 DirectLightOf(float3 world, float3 n, float3 position, float3 normal, float3 light, out float target) {
  float3 direction;
  float distance;
  const float3 lit = EmitterLightAt(world, n, true, position, normal, light, g_Emit.y, direction, distance);
  target = EmitterBrightness(lit);
  return lit;
}

// A candidate (or another reservoir's point, `weight` its weight there) taken into the reservoir: held in place of what
// it held with the chance of its share of the weights so far.
void ReservoirTake(inout Reservoir r, float3 position, float3 normal, float3 light, float target, float weight, float m, inout uint seed) {
  r.sum += weight;
  r.m += m;
  if (weight > 0.0 && DirectRandom(seed) * r.sum <= weight) {
    r.position = position;
    r.normal = normal;
    r.light = light;
    r.target = target;
  }
}

// W from the weights summed: the held point's light times it estimates the light of every emitter.
void ReservoirFinish(inout Reservoir r) {
  r.w = r.target > 0.0 && r.m > 0.0 ? r.sum / (r.m * r.target) : 0.0;
}

// Whether the emitter point is seen from the surface (alpha tested surfaces cut by their texture): the shadow ray stops
// a little short of the point, so its own triangle does not shade it, and short of a point that glows all round by its
// clearance (render_ray_emit.hlsli EmitterClearance).
bool DirectSees(float3 origin, float3 position, float3 normal) {
  const float3 v = position - origin;
  const float distance = length(v);
  const float stop = distance - 0.02 - distance * 0.002 - EmitterClearance(normal);
  if (stop <= 0.0) {
    return true;
  }
  RayDesc ray;
  ray.Origin = origin;
  ray.Direction = v / distance;
  ray.TMin = 0.0;
  ray.TMax = stop;
  RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> query;
  query.TraceRayInline(g_Scene, RAY_FLAG_NONE, 0xFF, ray);
  while (query.Proceed()) {
    if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && RayAlphaKeeps(query.CandidateInstanceID(), query.CandidatePrimitiveIndex(), query.CandidateTriangleBarycentrics())) {
      query.CommitNonOpaqueTriangleHit();
    }
  }
  return query.CommittedStatus() != COMMITTED_TRIANGLE_HIT;
}

// Where a ray leaves the surface: off it along its normal, further the further it is from the camera.
float3 DirectOrigin(float3 world, float3 n, float distance) { return world + n * (0.02 + distance * g_Camera.w); }

#endif
