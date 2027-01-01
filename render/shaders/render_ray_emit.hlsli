// The frame's emitters as the shaders that light from them read them (raytracing/ray_emitters.h,
// docs/native_sdl_raytracing.md 18 and 19): every triangle of the ray scene's glowing draws, the glowing draws the ray
// scene does not hold (the cursor's tops) and the glowing particles' quads, picked in proportion to its power (its area
// times the brightness of its texels), and a point of it picked evenly over its area, whose light is its own glowing
// texel's.
//
// The layout and the light a point gives a surface need nothing bound. A shader that reads the glowing texels defines
// DETIP_EMITTER_TEXELS and declares g_EmitTextures (a Texture2DArray: the glowing textures' small copies, 128 texels
// square with their levels); one that writes triangles defines DETIP_EMITTER_WRITES too and declares g_Triangles and
// g_Powers (RWByteAddressBuffers); one that picks emitter points defines DETIP_EMITTER_PICKS too and declares
// g_EmitTriangles (a ByteAddressBuffer: the triangles, 96 bytes each) and g_EmitPowers (a ByteAddressBuffer: a header,
// x the triangles and y their total power, then each triangle's running total of the powers up to and with it, a
// cumulative distribution, a float each).
//
// A triangle (six rows of four words):
//
//   0   its first corner in the world, its area
//   16  its second corner, its glowing texture's layer (low 16 bits), 0xFFFF for none
//   32  its third corner, the red its texels are scaled by
//   48  the first and second corners' UVs
//   64  the third corner's UV, the green and blue its texels are scaled by
//   80  its unit normal (either side glows: which side of a triangle is its front is not known; 0 for one that glows
//       all round, a particle's), its flags (kEmitter*)
//
// A triangle without a texture glows in its scale's colour alone (the cursor's tops, which have none).

#ifndef RENDER_RAY_EMIT_HLSLI
#define RENDER_RAY_EMIT_HLSLI

static const uint kEmitterBytes = 96;
static const uint kEmitterPowersHeader = 16;
static const uint kEmitterNone = 0xFFFFu;  // a layer word's half for no texture

// A triangle's flags.
static const uint kEmitterTexelAlpha = 1;  // its texels' light is times their alpha (a particle blended by its alpha)
static const uint kEmitterAllRound = 2;    // it glows all round, as much toward every side (a particle's quad)

// How far short of an emitter point its shadow ray stops, beyond the little that keeps its own triangle from shading it:
// a particle glows through what wraps it closely (a lantern's cup round its flame, a flame inside the mesh drawn round
// it), which would otherwise hide it from all but a sliver of the ground.
static const float kEmitterAllRoundClearance = 4.0;

float EmitterClearance(float3 normal) { return dot(normal, normal) > 0.25 ? 0.0 : kEmitterAllRoundClearance; }

// How much of an emitter's light goes a way from it, as the cosine at the emitter: a triangle's against its normal, either
// side alike; one that glows all round half, the cosine's average over the sphere, so it gives as much light in all as a
// flat triangle of its area does.
float EmitterFacing(float3 normal, float3 direction) {
  return dot(normal, normal) > 0.25 ? abs(dot(normal, direction)) : 0.5;
}

float EmitterBrightness(float3 light) { return dot(light, float3(0.299, 0.587, 0.114)); }

// A point evenly over a triangle from two numbers in 0 to 1: its barycentric weights of the second and third corners.
float2 EmitterBarycentrics(float2 u) {
  const float s = sqrt(u.x);
  return float2(s * (1.0 - u.y), s * u.y);
}

// How much light an emitter's point gives a surface at `at` facing `n` (with `facing` off, a point that takes it from
// every side), before the shadow: its light times the cosines at both ends (EmitterFacing at the emitter) over the
// distance squared, over pi (the game's light: a surface facing a hemisphere of light 1 is lit by 1). The distance is
// held above `nearest`, so a surface against a glowing triangle is not lit without bound.
float3 EmitterLightAt(float3 at, float3 n, bool facing, float3 position, float3 normal, float3 light, float nearest, out float3 direction, out float distance) {
  const float3 v = position - at;
  distance = length(v);
  direction = v / max(distance, 1e-6);
  const float cos_surface = facing ? saturate(dot(n, direction)) : 1.0;
  const float cos_emitter = EmitterFacing(normal, direction);
  return light * (cos_surface * cos_emitter / max(distance * distance, nearest * nearest) * (1.0 / 3.14159265));
}

#if defined(DETIP_EMITTER_TEXELS)

// The light a glowing texel gives (before the option's strength): its texture there, times its
// alpha for a particle blended by it (kEmitterTexelAlpha), times its scale; its scale alone without a texture. `level` 0 reads the texel itself; a higher level the average round it.
float3 EmitterTexel(uint layers, uint flags, float3 scale, float2 uv, float level) {
  const uint layer = layers & 0xFFFFu;
  if (layer == kEmitterNone) {
    return scale;
  }
  const float4 texel = g_EmitTextures.SampleLevel(g_EmitTexturesSampler, float3(uv, float(layer)), level);
  const float3 light = (flags & kEmitterTexelAlpha) != 0 ? texel.rgb * texel.a : texel.rgb;
  return light * scale;
}

#endif  // DETIP_EMITTER_TEXELS

#if defined(DETIP_EMITTER_WRITES)

static const uint kEmitterTextureSide = 128;  // the glowing textures' side (ray_emitters.cpp kTextureSide)

// A triangle written at `index` with its power: its area times the brightness of its texels on average, read at 16 points
// spread over it (a 4 by 4 grid folded onto the triangle), each at the level whose texels are as large as a sixteenth of
// the triangle, so a thin glowing strip inside a large triangle still counts. `flags` kEmitterAllRound writes no normal.
void EmitterWrite(uint index, float3 p0, float3 p1, float3 p2, float2 uv0, float2 uv1, float2 uv2, uint layers, uint flags, float3 scale) {
  const float3 across = cross(p1 - p0, p2 - p0);
  const float twice = length(across);
  const float area = twice * 0.5;
  float3 normal = twice > 0.0 ? across / twice : float3(0.0, 1.0, 0.0);
  if ((flags & kEmitterAllRound) != 0) {
    normal = 0.0;
  }
  const float2 e1 = uv1 - uv0;
  const float2 e2 = uv2 - uv0;
  const float texels = abs(e1.x * e2.y - e1.y * e2.x) * 0.5 * float(kEmitterTextureSide * kEmitterTextureSide);
  const float level = max(0.5 * log2(max(texels / 16.0, 1.0)), 0.0);
  float3 sum = 0.0;
  [unroll] for (uint k = 0; k < 16; ++k) {
    const float2 b = EmitterBarycentrics(float2((float(k & 3u) + 0.5) * 0.25, (float(k >> 2) + 0.5) * 0.25));
    sum += EmitterTexel(layers, flags, scale, uv0 + e1 * b.x + e2 * b.y, level);
  }
  const float power = area * EmitterBrightness(sum / 16.0);

  const uint at = index * kEmitterBytes;
  g_Triangles.Store4(at, uint4(asuint(p0), asuint(area)));
  g_Triangles.Store4(at + 16, uint4(asuint(p1), layers));
  g_Triangles.Store4(at + 32, uint4(asuint(p2), asuint(scale.r)));
  g_Triangles.Store4(at + 48, uint4(asuint(uv0), asuint(uv1)));
  g_Triangles.Store4(at + 64, uint4(asuint(uv2), asuint(scale.g), asuint(scale.b)));
  g_Triangles.Store4(at + 80, uint4(asuint(normal), flags));
  g_Powers.Store(kEmitterPowersHeader + index * 4, asuint(max(power, 0.0)));
}

#endif  // DETIP_EMITTER_WRITES

#if defined(DETIP_EMITTER_PICKS)

struct EmitterTriangle {
  float3 p0, p1, p2;
  float area;
  uint layers;
  float3 scale;
  float2 uv0, uv1, uv2;
  float3 normal;
  uint flags;
};

EmitterTriangle EmitterTriangleAt(uint index) {
  const uint at = index * kEmitterBytes;
  const uint4 a = g_EmitTriangles.Load4(at);
  const uint4 b = g_EmitTriangles.Load4(at + 16);
  const uint4 c = g_EmitTriangles.Load4(at + 32);
  const uint4 d = g_EmitTriangles.Load4(at + 48);
  const uint4 e = g_EmitTriangles.Load4(at + 64);
  const uint4 f = g_EmitTriangles.Load4(at + 80);
  EmitterTriangle t;
  t.p0 = asfloat(a.xyz);
  t.area = asfloat(a.w);
  t.p1 = asfloat(b.xyz);
  t.layers = b.w;
  t.p2 = asfloat(c.xyz);
  t.scale = float3(asfloat(c.w), asfloat(e.zw));
  t.uv0 = asfloat(d.xy);
  t.uv1 = asfloat(d.zw);
  t.uv2 = asfloat(e.xy);
  t.normal = asfloat(f.xyz);
  t.flags = f.w;
  return t;
}

float EmitterRunning(uint index) { return asfloat(g_EmitPowers.Load(kEmitterPowersHeader + index * 4)); }

// The triangle whose share of the running total holds `u` (0 to 1): a binary search for the first running total past
// u times the total. Its share of the total power in `chance`.
uint EmitterPick(float u, uint count, float total, out float chance) {
  const float target = u * total;
  uint low = 0;
  uint high = count - 1;
  while (low < high) {
    const uint middle = (low + high) >> 1;
    if (EmitterRunning(middle) > target) {
      high = middle;
    } else {
      low = middle + 1;
    }
  }
  const float before = low > 0 ? EmitterRunning(low - 1) : 0.0;
  chance = (EmitterRunning(low) - before) / total;
  return low;
}

// A point of the frame's emitters: where it is, its triangle's normal (0 for one that glows all round), its light, and
// the chance density it was picked with, over area (its triangle's share of the total power over the triangle's area).
struct EmitterPoint {
  float3 position;
  float3 normal;
  float3 light;
  float density;
};

// A point of the emitters from three numbers in 0 to 1, picked by power and then evenly over its triangle. False when the
// frame has no emitter with any light.
bool EmitterSample(float3 u, out EmitterPoint emitted) {
  emitted = (EmitterPoint)0;
  const uint count = g_EmitPowers.Load(0);
  const float total = asfloat(g_EmitPowers.Load(4));
  if (count == 0 || !(total > 0.0)) {
    return false;
  }
  float chance;
  const EmitterTriangle t = EmitterTriangleAt(EmitterPick(u.x, count, total, chance));
  if (!(chance > 0.0) || !(t.area > 0.0)) {
    return false;
  }
  const float2 b = EmitterBarycentrics(u.yz);
  emitted.position = t.p0 + (t.p1 - t.p0) * b.x + (t.p2 - t.p0) * b.y;
  emitted.normal = t.normal;
  emitted.light = EmitterTexel(t.layers, t.flags, t.scale, t.uv0 + (t.uv1 - t.uv0) * b.x + (t.uv2 - t.uv0) * b.y, 0.0);
  emitted.density = chance / t.area;
  return true;
}

#endif  // DETIP_EMITTER_PICKS

#endif
