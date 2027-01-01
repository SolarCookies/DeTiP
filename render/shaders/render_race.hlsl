// The race's track (race/race_work.h, docs/native_device_draw.md), ported line for line from the game's Xenon
// microcode assembly (the sources are kept in data/race_shaders/):
//
//   RaceGroundVS / RaceGroundPS  the ground on the grid, VS 0x82BF2624 / PS 0x82BF3F00
//   RaceShellVS / RaceShellPS    a grass shell layer over it, VS 0x82BF23E4 / PS 0x82BF4030
//   RaceWaterVS / RaceWaterPS    the water below the track, VS 0x82BF2414 / PS 0x82BF3F10
//   RacePerimeterVS / RacePerimeterPS                 the background's perimeter meshes, VS 0x82BF23D4 / PS 0x82BF3F80
//   RaceFinsVS / RaceFinsPS                           its long grass patches, VS 0x82BF2404 / PS 0x82BF3FC0
//   RacePerimeterShellVS / RacePerimeterShellBasePS   grass shell layer 0 on a perimeter mesh, VS 0x82BF23F4 / PS 0x82BF4020
//   RacePerimeterShellVS / RacePerimeterShellPS       layers 1 to 11, VS 0x82BF23F4 / PS 0x82BF4000
//   RaceGroundGBufferPS, RacePerimeterGBufferPS       native: the ground's and the perimeter meshes' surfaces for the
//                                                     deferred renderer (docs/native_deferred.md 11.21)
//
// Conventions, as in render_terrain.hlsl:
//   * g_Vs[i] is VS register ci and dot(p, g_Vs[i]) is the game's dp4; the PS registers the device held likewise.
//   * Each original fetch slot has a slot of its own (race_work_frame.cpp): tf0 to tf3 slots 0 to 3, tf5 slot 4, tf6
//     slot 5, tf11 to tf15 slots 6 to 10 in the pixel stage, and tf16 (the bank texture) slot 0 in the vertex stage.
//   * The main scene's depth is reversed where the pass' is (PassPosition).
//   * Texel offsets of the game's fetches are the same texel offsets here; vertex fetches read the top level.
//   * Xenos arithmetic is kept where it can change a result: clamped reciprocals (rcpc, rsqc) and a power through log
//     and exp that gives 0 where the game's log gives minus infinity or NaN.

#include "render_slots.hlsli"
#include "render_gbuffer.hlsli"

#if defined(DETIP_STAGE_VERTEX)
DETIP_TEXTURE(Texture2D<float4>, g_Bank, 0);  // tf16
#else
DETIP_TEXTURE(Texture2D<float4>, g_Fetch0, 0);    // tf0
DETIP_TEXTURE(Texture2D<float4>, g_Fetch1, 1);    // tf1
DETIP_TEXTURE(Texture2D<float4>, g_Fetch2, 2);    // tf2
DETIP_TEXTURE(Texture2D<float4>, g_Fetch3, 3);    // tf3
DETIP_TEXTURE(Texture2D<float4>, g_Fetch5, 4);    // tf5
DETIP_TEXTURE(Texture2D<float4>, g_Fetch6, 5);    // tf6
DETIP_TEXTURE(Texture2D<float4>, g_Fetch11, 6);   // tf11
DETIP_TEXTURE(Texture2D<float4>, g_Fetch12, 7);   // tf12
DETIP_TEXTURE(Texture2D<float4>, g_Fetch13, 8);   // tf13
DETIP_TEXTURE(Texture2D<float4>, g_Shadow, 9);    // tf14, the sun's shadow map
DETIP_TEXTURE(Texture2D<float4>, g_Layout, 10);   // tf15, the track's surface layout
#endif

// g_Flags.x bits.
static const uint kFlagReversedDepth = 1;
static const uint kFlagAlphaTest = 2;
static const uint kFlagToneMap = 4;

DETIP_UNIFORMS(RaceConstants, 0) {
  float4 g_Vs[16];          // VS c0 to c15
  float4 g_Quad;            // the water quad's far corner (native)
  float4 g_Ps[4];           // PS c0 to c3
  float4 g_PsHigh[9];       // PS c247 to c255
  uint4 g_Flags;            // x: kFlag* bits; y: the shadow map's border mode; z: native, the deferred renderer's light row for a fill
  float4 g_AlphaReference;  // x: ALPHAREF
  float4 g_VsC20;           // VS c20: the sun's direction
  float4 g_VsC247;          // VS c247: the long grass copies (0, 1 / n, n, 1e-5)
};

#define C247 g_PsHigh[0]
#define C248 g_PsHigh[1]
#define C250 g_PsHigh[3]
#define C251 g_PsHigh[4]
#define C252 g_PsHigh[5]
#define C253 g_PsHigh[6]
#define C254 g_PsHigh[7]
#define C255 g_PsHigh[8]

static const float kFloatMax = 3.402823466e+38;

float RcpClamped(float x) { return clamp(1.0 / x, -kFloatMax, kFloatMax); }
float RsqClamped(float x) { return min(rsqrt(x), kFloatMax); }

// exp(p * log(x)) as the game writes it: 0 where log gives minus infinity (x = 0) or NaN (x < 0).
float PowerOrZero(float x, float p) { return x > 0.0 ? exp2(log2(x) * p) : 0.0; }

// A clip space position for the pass: the game's depth, turned around where the pass' is reversed.
float4 PassPosition(float4 clip) {
  if (g_Flags.x & kFlagReversedDepth) {
    clip.z = clip.w - clip.z;
  }
  return clip;
}

float4 Rows(float4 p, uint first) { return float4(dot(p, g_Vs[first]), dot(p, g_Vs[first + 1]), dot(p, g_Vs[first + 2]), dot(p, g_Vs[first + 3])); }

// The fixed function alpha test, when the draw has it on: passes above the reference.
void AlphaTest(float alpha) {
  if ((g_Flags.x & kFlagAlphaTest) && !(alpha > g_AlphaReference.x)) {
    discard;
  }
}

struct GridInput {
  float3 position : TEXCOORD0;
  float2 uv : TEXCOORD1;
};

#if defined(DETIP_STAGE_VERTEX)
// The bank texture's alpha at a uv, its top level (UseComputedLOD=false, linear).
float BankAlpha(float2 uv) { return g_Bank.SampleLevel(g_BankSampler, uv, 0.0).w; }
#else
// A tap of the sun's shadow map (FetchValidOnly, point), its border judged at the texel it lands on.
float ShadowTap(float2 uv, int2 offset) {
  const float sampled = g_Shadow.SampleLevel(g_ShadowSampler, uv, 0.0, offset).x;
  if (g_Flags.y == 0) {
    return sampled;
  }
  float width, height;
  g_Shadow.GetDimensions(width, height);
  return Bordered(g_Flags.y, uv + float2(offset) / float2(width, height), float4(sampled, sampled, sampled, sampled)).x;
}

// The game's tone curve as the shells apply it (PS c13 the models' (1, 1.5)): the scale first, then the reciprocal.
float3 ToneMapScaleFirst(float3 c) {
  const float3 r = float3(RcpClamped(c.x + 1.0), RcpClamped(c.y + 1.0), RcpClamped(c.z + 1.0));
  return (c * 1.5) * r;
}
#endif

// ---------------------------------------------------------------------------------------------------------------
// The ground, VS 0x82BF2624 / PS 0x82BF3F00

struct GroundInterpolators {
  float4 position : SV_Position;
  float4 o0 : TEXCOORD0;  // xy the layout's uv, zw the tiled uv
  float3 o1 : TEXCOORD1;  // xy the shadow map's uv, z the height
  float3 o2 : TEXCOORD2;  // the world position
  float3 o3 : TEXCOORD3;  // the normal
  float3 o4 : TEXCOORD4;  // the tangent along u
  float3 o5 : TEXCOORD5;  // the tangent along v
};

#if defined(DETIP_STAGE_VERTEX)
GroundInterpolators RaceGroundVS(GridInput v) {
  GroundInterpolators o;
  const float4 c4 = g_Vs[4], c5 = g_Vs[5], c6 = g_Vs[6];
  float4 r1 = float4(v.position, 1.0);
  float4 r2 = float4(v.uv, 0.0, 0.0);
  r2.y = r2.y + c4.x;
  float4 r3 = g_Bank.SampleLevel(g_BankSampler, r2.xy, 0.0);
  float3 r4 = float3(r2.x + 0.0001, 0.0, r2.y + 0.0);
  float3 r5 = float3(r2.x + 0.0, 0.0, r2.y + 0.0001);
  float3 r7 = float3(r2.x, 0.0, r2.y);
  r7.y = BankAlpha(r7.xz);
  r4.y = BankAlpha(r4.xz);
  r5.y = BankAlpha(r5.xz);
  r4 = r4 - r7;
  r5 = r5 - r7;
  r4.xz = r4.xz * c5.xy;
  r5.xz = r5.xz * c5.xy;
  r4.y = r4.y * c6.x;
  r5.y = r5.y * c6.x;
  r4 = r4 * RsqClamped(abs(dot(r4, r4)));
  r5 = r5 * RsqClamped(abs(dot(r5, r5)));
  float3 r6 = r5.yzx * r4.zxy;
  r6 = r5.zxy * -r4.yzx + r6;
  o.o3 = r6;
  o.o4 = r4;
  o.o5 = r5;
  r3.w = r3.w * r3.w;
  r1.y = c6.x * r3.w + r1.y;
  o.position = PassPosition(Rows(r1, 0));
  o.o0.xy = r2.xy;
  o.o0.zw = r2.xy * c4.zw;
  o.o1.z = r1.y;
  const float4 world = Rows(r1, 12);
  float4 shadow = Rows(world, 8);
  shadow.w = RcpClamped(shadow.w);
  o.o1.xy = shadow.xy * shadow.w;
  o.o2 = world.xyz;
  return o;
}
#else
// The ground's surface before its light: the colour the light multiplies (the specular, the lane lines and the stripes
// added in, as the game adds them before the light), the normal (not normalised) and the shadow's lit share of its five
// taps before the ambient share (PS c254.x) is added.
struct RaceGroundSurface {
  float4 colour;
  float3 n;
  float lit;
};

RaceGroundSurface RaceGroundSurfaceOf(GroundInterpolators i) {
  // The shader's own constants.
  const float4 c0 = float4(0.03, 0.017, 0.0, 5.0);
  const float4 c1 = float4(0.2, 32.0, 2.0, 0.0);
  const float4 c2 = float4(9.0, 0.5, 0.3, 0.7);
  const float4 c3 = float4(0.05, 0.05, 0.05, 0.0);
  const float4 c4 = float4(0.02, -0.01, 1.0, 0.5);
  const float4 c5 = float4(0.1, 1.0, 2.0, -1.0);
  const float3 c6 = float3(0.0, 0.0, 1.0);
  float4 r0 = i.o0;
  float4 r1 = float4(i.o1, 0.0);
  float4 r2 = float4(i.o2, 0.0);
  float3 r3 = i.o3;
  float3 r4 = i.o4;
  float3 r5v = i.o5;

  float4 r10 = DETIP_SAMPLE(g_Layout, r0.xy);
  float3 r13 = float3(DETIP_SAMPLE(g_Fetch3, r0.zw).xy, 0.0);
  r13.xy = r13.xy * c5.z + c5.w;
  r13.z = dot(r13.xy, -r13.xy) + -c5.w;
  r10.z = dot(r10, c4.zzzz);
  const float3 r12v = c6 - r13;
  r13 = r12v * r10.z + r13;
  float3 r11 = r13.x * r4;
  r11 = r13.y * r5v + r11;
  r13 = r13.z * r3 + r11;
  r3 = r13;
  const float r15z = DETIP_SAMPLE(g_Fetch5, r0.zw).x;
  float3 r7 = C248.xyz - r2.xyz;
  float4 r8 = float4(dot(r4, r7), dot(r5v, r7), dot(r3, r7), 0.0);
  r8.w = dot(r8.xyz, r8.xyz);
  r8.w = RsqClamped(abs(r8.w));
  r8.xyz = r8.xyz * r8.w;
  const float r6w = r15z * c4.x + c4.y;
  r0.zw = r6w * r8.xy + r0.zw;
  r1.w = r1.z * c0.x;
  float4 r9 = float4(r0.xy * C253.xy, 0.0, 0.0);
  float4 r15 = DETIP_SAMPLE(g_Fetch0, r0.zw);
  const float4 r5 = DETIP_SAMPLE(g_Fetch2, r0.zw);
  const float4 r6 = DETIP_SAMPLE(g_Fetch11, r0.zw);
  const float4 r7t = DETIP_SAMPLE(g_Fetch12, r0.zw);
  float2 r12 = float2(DETIP_SAMPLE(g_Fetch6, r0.zw).x, 0.0);
  r8 = DETIP_SAMPLE(g_Fetch1, r1.ww);
  r9.xyz = DETIP_SAMPLE(g_Fetch13, r9.xy).xyz;
  r9.w = ShadowTap(r1.xy, int2(0, 0));
  float4 r11s = float4(ShadowTap(r1.xy, int2(1, 0)), ShadowTap(r1.xy, int2(-1, 0)), ShadowTap(r1.xy, int2(0, 1)), ShadowTap(r1.xy, int2(0, -1)));

  r4 = r2.xyz;
  r2.w = dot(r2.xyz, C255.xyz);
  r2.w = saturate(r2.w + C255.w);
  r9.w = r9.w >= r2.w ? 1.0 : 0.0;
  float4 lit = float4(r11s.x >= r2.w, r11s.y >= r2.w, r11s.z >= r2.w, r11s.w >= r2.w);
  float shade = dot(lit, c1.xxxx);
  shade = r9.w * c1.x + shade;
  r15 = -r10.z * r15 + r15;
  r15 = r5 * r10.w + r15;
  r15 = r6 * r10.x + r15;
  r15 = r7t * r10.y + r15;
  r1.y = saturate(r1.z * -c0.y);
  r8 = r8 - r15;
  r8 = r8 * r1.y + r15;
  float3 view = C248.xyz - r4;
  view = view * RsqClamped(dot(view, view));
  float r13w = dot(r3, -C250.xyz);
  r13w = r13w * c1.z;
  float3 reflected = r13w * r3 + C250.xyz;
  const float specular = PowerOrZero(dot(reflected, view), c1.y);
  r8.xyz = c3.xyz * specular + r8.xyz;
  r12.y = r12.x * c4.w + c4.w;
  r12.y = r12.y - r12.x;
  r12.x = r12.y * r10.z + r12.x;
  r12.x = saturate(r12.x + r10.w);
  r8.xyz = r8.xyz * r12.x;
  // The lane lines.
  float3 lane;
  lane.x = r0.x * c2.x;
  lane.x = lane.x + C252.z;
  lane.y = trunc(lane.x);
  lane.y = lane.y > 0.0 ? 1.0 : 0.0;
  lane.z = c2.x >= lane.x ? 1.0 : 0.0;
  lane.x = lane.x * lane.y;
  lane.x = lane.x * lane.z;
  lane.x = frac(lane.x);
  lane.x = lane.x - C252.z;
  lane.x = saturate(C252.z - abs(lane.x));
  lane.x = saturate(lane.x * C252.y);
  r8.xyz = lane.x * C251.xyz + r8.xyz;
  // The stripes across the track.
  r0.x = frac(r0.y);
  r0.x = C253.z >= r0.x ? 1.0 : 0.0;
  r0.x = r0.x * C253.w;
  r9.xyz = r9.xyz - r8.xyz;
  r8.xyz = r9.xyz * r0.x + r8.xyz;
  RaceGroundSurface s;
  s.colour = r8;
  s.n = r3;
  s.lit = shade;
  return s;
}

float4 RaceGroundPS(GroundInterpolators i) : SV_Target0 {
  const float4 c2 = float4(9.0, 0.5, 0.3, 0.7);
  const RaceGroundSurface s = RaceGroundSurfaceOf(i);
  float shade = saturate(s.lit + C254.x);
  float light = saturate(dot(-C250.xyz, s.n));
  light = light * shade;
  light = light * c2.w;
  shade = shade * c2.z + light;
  return float4(s.colour.xyz * shade, s.colour.w);
}

// The deferred renderer's fill of the ground (render_gbuffer.hlsli): its surface for the lighting pass
// (render_deferred.hlsl RaceLight), which adds the ground's own light. The base is the colour before the light (its
// specular, lane lines and stripes in it, as the game adds them before the light); the normal keeps its length in the
// exponent's place, as it is not normalised; the specular target's x the shadow's lit share before its ambient share.
GBufferTargets RaceGroundGBufferPS(GroundInterpolators i) {
  const RaceGroundSurface s = RaceGroundSurfaceOf(i);
  const float length_n = length(s.n);
  GBufferTargets o;
  o.base = s.colour;
  o.normal = float4(OctahedralEncode(s.n / length_n), length_n, GBufferFlags(false, g_Flags.z));
  o.specular = float4(s.lit, 0.0, 0.0, 0.0);
  o.rim = 0.0;
  o.emissive = 0.0;
  return o;
}
#endif

// ---------------------------------------------------------------------------------------------------------------
// A grass shell layer, VS 0x82BF23E4 / PS 0x82BF4030

struct ShellInterpolators {
  float4 position : SV_Position;
  float4 o0 : TEXCOORD0;  // xy the tiled uv, zw the layout's uv
  float4 o1 : TEXCOORD1;  // xy the shadow map's uv, zw the tiled uv twice over
  float4 o2 : TEXCOORD2;  // xyz the world position, w the light
};

#if defined(DETIP_STAGE_VERTEX)
ShellInterpolators RaceShellVS(GridInput v) {
  ShellInterpolators o;
  const float4 c4 = g_Vs[4], c5 = g_Vs[5], c6 = g_Vs[6], c7 = g_Vs[7];
  const float4 c255 = float4(-50.0, 8.0, 2.0, 2.0);
  const float4 c254 = float4(0.0001, 0.0, 1.0, 0.0);
  const float4 c253 = float4(0.0, 0.0, 0.3, 0.7);
  float4 r1 = float4(v.position, 1.0);
  float4 r2 = float4(v.uv, 0.0, 0.0);
  r2.y = r2.y + c4.x;
  float3 r3 = float3(r2.x, 0.0, r2.y);
  float3 r4 = float3(r2.x + c254.x, 0.0, r2.y + c254.y);
  float3 r5 = float3(r2.x + c254.y, 0.0, r2.y + c254.x);
  r3.y = BankAlpha(r2.xy);
  r4.y = BankAlpha(r4.xz);
  r5.y = BankAlpha(r5.xz);
  r4 = r4 - r3;
  r5 = r5 - r3;
  r4.xz = r4.xz * c6.xy;
  r5.xz = r5.xz * c6.xy;
  r4.y = r4.y * c255.x;
  r5.y = r5.y * c255.x;
  float3 r6 = r5.yzx * r4.zxy;
  r6 = r5.zxy * -r4.yzx + r6;
  r6 = r6 * RsqClamped(abs(dot(r6, r6)));
  r3.x = saturate(dot(r6, -c5.xyz));
  o.o2.w = r3.x * c253.w + c253.z;
  r3.y = r3.y * r3.y;
  r1.y = c255.x * r3.y + r1.y;
  r1.y = c7.y * c255.y + r1.y;
  o.position = PassPosition(Rows(r1, 0));
  o.o0.zw = r2.xy;
  r2.xy = r2.xy * c4.zw;
  o.o0.xy = r2.xy;
  o.o1.zw = r2.xy * c255.w;
  const float4 world = Rows(r1, 12);
  float4 shadow = Rows(world, 8);
  shadow.w = RcpClamped(shadow.w);
  o.o1.xy = shadow.xy * shadow.w;
  o.o2.xyz = world.xyz;
  return o;
}
#else
float4 RaceShellPS(ShellInterpolators i) : SV_Target0 {
  const float4 c4 = float4(2.0, 1.0, 0.05, 0.16666667);
  const float4 c5 = float4(9.0, 0.5, 0.0, 0.0);
  float4 r0 = i.o0;
  float4 r1 = i.o1;
  float4 r2 = i.o2;
  r0.w = DETIP_SAMPLE(g_Fetch0, r1.zw).w;
  float4 r4 = float4(0.0, 0.0, 0.0, ShadowTap(r1.xy, int2(0, 0)));
  float4 r3 = float4(0.0, 0.0, 0.0, g_Layout.SampleLevel(g_LayoutSampler, r0.zw, 0.0).w);
  r4.xyz = g_Fetch1.SampleBias(g_Fetch1Sampler, r0.xy, 2.0).xyz;
  r3.x = r0.z * c5.x;
  r2.x = dot(r2.xyz, C255.xyz);
  r3.x = C252.z + r3.x;
  r2.x = saturate(r2.x + C255.w);
  r3.y = trunc(r3.x);
  r3.z = c5.x >= r3.x ? 1.0 : 0.0;
  r3.y = r3.y > 0.0 ? 1.0 : 0.0;
  r2.x = r4.w >= r2.x ? 1.0 : 0.0;
  r0.x = r3.y * r3.z;
  r3.x = r3.x * r0.x;
  r1.y = c4.x * r0.w;
  r2.x = saturate(r2.x + C254.x);
  r3.x = frac(r3.x);
  r3.x = r3.x - C252.z;
  r1.z = r3.w * r3.w;
  r3.x = saturate(C252.z - abs(r3.x));
  r0.w = r1.y * r1.z;
  r3.x = saturate(r3.x * C252.y);
  r2.x = r2.x * r2.w;
  r0.xyz = r3.x * C251.xyz + r4.xyz;
  r0.xyz = c4.z * g_Ps[0].w + r0.xyz;
  if (g_Flags.x & kFlagToneMap) {
    r0.xyz = ToneMapScaleFirst(r0.xyz);
  }
  AlphaTest(r0.w);
  return float4(r0.xyz * r2.x, r0.w);
}
#endif

// ---------------------------------------------------------------------------------------------------------------
// The water, VS 0x82BF2414 / PS 0x82BF3F10

struct WaterInput {
  float2 corner : TEXCOORD0;  // the quad's corner as (x, z) fractions of g_Quad
};

struct WaterInterpolators {
  float4 position : SV_Position;
  float2 o0 : TEXCOORD0;
  float2 o1 : TEXCOORD1;
  float3 o2 : TEXCOORD2;
};

#if defined(DETIP_STAGE_VERTEX)
WaterInterpolators RaceWaterVS(WaterInput v) {
  WaterInterpolators o;
  const float4 c8 = g_Vs[8], c9 = g_Vs[9];
  const float4 c255 = float4(9.0, 0.0, 0.0, 0.5);
  float4 r1 = float4(v.corner.x * g_Quad.x, g_Quad.y, v.corner.y * g_Quad.z, 1.0);
  float4 r2;
  r2.x = r1.x;
  r2.y = r1.z + c9.z;
  r2.y = r2.y - c9.x;
  r2.xy = r2.xy * c9.y;
  r2 = r2.xyxy + c8;
  r2 = r2 * c255.x;
  o.o0 = r2.xy;
  o.o1 = r2.zw;
  o.position = PassPosition(Rows(r1, 0));
  r1.z = c9.z + r1.z;
  o.o2 = r1.xyz;
  return o;
}
#else
float4 RaceWaterPS(WaterInterpolators i) : SV_Target0 {
  const float4 c0 = float4(0.3, 0.3, 1.0, 0.3);
  const float4 c1 = float4(2.0, -1.0, 0.0, 64.0);
  const float4 c2 = float4(0.7, 0.7, 0.7, 1.0);
  float4 r0 = float4(DETIP_SAMPLE(g_Fetch0, i.o0).xyz, 0.0);
  float4 r1 = float4(DETIP_SAMPLE(g_Fetch1, i.o1).xyz, 0.0);
  float4 r2 = float4(i.o2, 0.0);
  r0.xyz = r0.xyz * c1.x + c1.y;
  r1.xyz = r1.xyz * c1.x + c1.y;
  r1 = r1 + r0;
  r1.w = dot(r1.xyz, r1.xyz);
  r1.w = RsqClamped(r1.w);
  r1.xyz = r1.xyz * r1.w;
  r1.xyz = r1.xzy;
  float4 r3 = float4(C248.xyz - r2.xyz, 0.0);
  r3.w = dot(r3.xyz, r3.xyz);
  r3.w = RsqClamped(r3.w);
  r3.xyz = r3.xyz * r3.w;
  r2.xyz = dot(r1.xyz, -C250.xyz);
  r2.xyz = r2.xyz + r2.xyz;
  r2.xyz = r2.xyz * r1.xyz + C250.xyz;
  r2.x = saturate(dot(r2.xyz, r3.xyz));
  r2.x = PowerOrZero(abs(r2.x), c1.w);
  r0.xyz = r1.xyz;
  r0.y = r0.y * C247.z;
  r0.w = dot(r0.xyz, r0.xyz);
  r0.w = RsqClamped(r0.w);
  r0 = r0 * r0.w;
  r0.w = dot(r0.xyz, -C250.xyz);
  r0.w = c1.x * r0.w;
  r0.xyz = r0.w * r0.xyz + C250.xyz;
  r0.x = saturate(dot(r0.xyz, r3.xyz));
  r0.x = PowerOrZero(abs(r0.x), c1.w);
  r0.y = r0.x > C247.x ? 1.0 : 0.0;
  r0.x = r0.x * r0.y;
  r0.x = -r0.y * C247.x + r0.x;
  r0.x = r0.x * r0.x;
  r2.x = r0.x * C247.y + r2.x;
  r2.y = dot(-C250.xyz, r1.xyz);
  r0 = r2.y * c0;
  r0 = saturate(c2 * r2.x + r0);
  return r0;
}
#endif

// ---------------------------------------------------------------------------------------------------------------
// The background's perimeter meshes, VS 0x82BF23D4 / PS 0x82BF3F80
//
// A perimeter mesh as the garden setup gives it (db::dbGardenPerimeterVertex_s), moved along the track by VS c12.x (the
// lap the hud shows). The vertex shader kills a vertex whose grass amount (texcoord1) is 1 or more; natively the
// triangles whose three vertices it kills are left out of the index list instead. VS c28 (read only into o6.x, which
// the pixel shader never reads) is not kept. The pixel shader reads the ground's textures the race bound before it
// (tf2 the grass, tf3 the normal map, tf5 the parallax heights, tf6 the occlusion, tf11 the lane, tf14 the shadow map)
// and PS c33 and c34, a second light nothing in the race sets: 0 here.

struct PerimeterVertex {
  float3 position : TEXCOORD0;
  float3 normal : TEXCOORD1;
  float3 binormal : TEXCOORD2;
  float3 tangent : TEXCOORD3;
  float texcoord0 : TEXCOORD4;   // the weight of the perimeter's height over the lane's
  float texcoord1 : TEXCOORD5;   // the grass amount
  float2 texcoord2 : TEXCOORD6;  // the material uv
  float4 colour : TEXCOORD7;     // not read
};

struct PerimeterInterpolators {
  float4 position : SV_Position;
  float3 o0 : TEXCOORD0;  // the normal
  float3 o1 : TEXCOORD1;  // the binormal
  float3 o2 : TEXCOORD2;  // the tangent
  float2 o3 : TEXCOORD3;  // the shadow map's uv
  float4 o4 : TEXCOORD4;  // the world position
  float2 o5 : TEXCOORD5;  // the material uv, four times
  float4 o6 : TEXCOORD6;  // z the grass amount, w the height weight
};

#if defined(DETIP_STAGE_VERTEX)
PerimeterInterpolators RacePerimeterVS(PerimeterVertex v) {
  PerimeterInterpolators o;
  float4 r1 = float4(v.position, 1.0);
  r1.z = r1.z + g_Vs[12].x;
  o.position = PassPosition(Rows(r1, 0));
  o.o0 = v.normal;
  o.o1 = v.binormal;
  o.o2 = v.tangent;
  o.o4 = r1;
  o.o5 = v.texcoord2 * 4.0;
  o.o6 = float4(0.0, 0.0, v.texcoord1, v.texcoord0);
  float4 r0 = Rows(r1, 8);
  r0.w = RcpClamped(r0.w);
  o.o3 = r0.xy * r0.w;
  return o;
}
#else
// A perimeter mesh's surface before its light: the colour the light multiplies (the grass blended in) and the occlusion
// map's share, the normal (not normalised), the shadow's point tap before the ambient share (PS c254.x) is added, the
// height that weights the specular, the grass amount and the way to the eye.
struct RacePerimeterSurface {
  float3 albedo;
  float occlusion;
  float3 n;
  float lit;
  float height;
  float grass;
  float3 to_eye;
};

RacePerimeterSurface RacePerimeterSurfaceOf(PerimeterInterpolators i) {
  const float4 c4 = float4(0.1, 1.0, 2.0, -1.0);
  const float4 c5 = float4(0.0, 0.0, 1.0, 0.3);
  const float4 c12 = float4(0.02, -0.01, 4.0, 32.0);
  const float4 c20 = float4(0.5373, 0.4510, 0.3529, 0.9);
  const float4 c21 = float4(0.6196, 0.5333, 0.4118, 1.0);
  const float3 r0 = i.o0;
  float3 r1 = i.o1;
  float3 r2 = i.o2;
  const float4 r4w = i.o4;
  const float4 r6 = i.o6;

  // The shadow: one point tap against the depth row (PS c255).
  const float shadow = ShadowTap(i.o3, int2(0, 0));
  float r3x = saturate(dot(r4w.xyz, C255.xyz) + C255.w);
  r3x = shadow >= r3x ? 1.0 : 0.0;

  float4 r5 = float4(i.o5, 0.0, 0.0);
  r5.z = DETIP_SAMPLE(g_Fetch5, r5.xy).x;
  r5.w = DETIP_SAMPLE(g_Fetch11, r5.xy).x;
  float4 r7 = float4(g_Ps[0].xyz - r4w.xyz, 0.0);
  float4 r8 = float4(dot(r1, r7.xyz), dot(r2, r7.xyz), dot(r0, r7.xyz), 0.0);
  r8.w = dot(r8.xyz, r8.xyz);
  r7.w = dot(r7.xyz, r7.xyz);
  r8.w = RsqClamped(abs(r8.w));
  r8.xyz = r8.xyz * r8.w;
  r7.w = RsqClamped(abs(r7.w));
  r7.xyz = r7.xyz * r7.w;
  float r3w = r5.w - r5.z;
  const float r1w = r6.w * r3w + r5.z;
  r3w = r1w * c12.x + c12.y;
  r5.zw = r3w * r8.xy + r5.xy;
  float3 r10 = g_Fetch2.SampleBias(g_Fetch2Sampler, r5.zw, 2.0).xyz;
  float3 r11 = DETIP_SAMPLE(g_Fetch0, r5.zw).xyz;
  float3 r9 = float3(DETIP_SAMPLE(g_Fetch3, r5.zw).xy, 0.0);
  const float occlusion = DETIP_SAMPLE(g_Fetch6, r5.zw).x;
  const float r6w = c5.z;
  const float r8w = r6w - c20.w;
  r11 = r11 * r6w;
  if (r8w > 0.0) {
    r10 = r10 + c20.rgb;
    r10 = r10 * c21.rgb;
  }
  r10 = r10 - r11;
  r11 = r10 * r6.z + r11;
  r9.xy = r9.xy * c4.z + c4.w;
  r9.z = dot(r9.xy, -r9.xy) + -c4.w;
  float3 r4 = r9.x * r1;
  r4 = r9.y * r2 + r4;
  r9 = r9.z * r0 + r4;
  RacePerimeterSurface s;
  s.albedo = r11;
  s.occlusion = occlusion;
  s.n = r9;
  s.lit = r3x;
  s.height = r1w;
  s.grass = r6.z;
  s.to_eye = r7.xyz;
  return s;
}

float4 RacePerimeterPS(PerimeterInterpolators i) : SV_Target0 {
  const float4 c4 = float4(0.1, 1.0, 2.0, -1.0);
  const float4 c5 = float4(0.0, 0.0, 1.0, 0.3);
  const float4 c12 = float4(0.02, -0.01, 4.0, 32.0);
  const float4 c23 = float4(1.5, 0.12, 0.0, 0.0);
  const float3 c33 = float3(0.0, 0.0, 0.0);  // stale: a second light's direction
  const float3 c34 = float3(0.0, 0.0, 0.0);  // stale: its colour
  const RacePerimeterSurface s = RacePerimeterSurfaceOf(i);
  // The ambient share (PS c254.x) kept in the shadow.
  const float r3x = saturate(s.lit + C254.x);
  const float3 r9 = s.n;
  const float r1w = s.height;
  const float3 r11 = s.albedo;
  const float occlusion = s.occlusion;
  const float4 r6 = float4(0.0, 0.0, s.grass, 0.0);
  const float4 r7 = float4(s.to_eye, 0.0);
  float3 r1;
  float3 r2;
  float3 r4 = dot(r9, g_Ps[2].xyz).xxx;
  r4 = r4 + r4;
  r4 = r4 * r9 - g_Ps[2].xyz;
  const float specular = saturate(dot(r4, -r7.xyz));
  float3 r7c = PowerOrZero(abs(specular), c12.w).xxx;
  r1 = r7c - c5.x;
  r7c = r1 * r1w + c5.x;
  r1 = c5.x - r7c;
  r7c = r1 * r6.z + r7c;
  r1 = saturate(dot(r9, -g_Ps[2].xyz)).xxx;
  r1 = r1 * r3x;
  const float second = saturate(dot(r9, -c33));
  r1 = c34 * second + r1;
  r7c = r7c * r3x;
  r1 = r1 * g_Ps[3].xyz;
  r2 = saturate(g_Ps[3].xyz * c4.z);
  r1 = r7c * r2 + r1;
  r1 = r1 + g_Ps[1].xyz;
  float4 colour = float4(r11 * r1, 1.0);
  colour.rgb = colour.rgb * occlusion;
  if (g_Flags.x & kFlagToneMap) {
    const float3 r = float3(RcpClamped(colour.r + c4.y), RcpClamped(colour.g + c4.y), RcpClamped(colour.b + c4.y));
    colour.rgb = colour.rgb * r;
    colour.rgb = colour.rgb * c23.x;
  }
  AlphaTest(colour.a);
  return colour;
}

// The deferred renderer's fill of a perimeter mesh (render_gbuffer.hlsli): its light is the garden's ground's (the
// lighting pass's GroundLight, the same maths as above with no second light), so the lighting pass lights it as the
// ground with the shadow kept here. The base folds in the occlusion map; the specular target keeps the shadow's lit share
// before its ambient share and the specular's strength (the height off by the grass amount).
GBufferTargets RacePerimeterGBufferPS(PerimeterInterpolators i) {
  const RacePerimeterSurface s = RacePerimeterSurfaceOf(i);
  const float length_n = length(s.n);
  GBufferTargets o;
  o.base = float4(s.albedo * s.occlusion, 1.0);
  o.normal = float4(OctahedralEncode(s.n / length_n), length_n, GBufferFlags((g_Flags.x & kFlagToneMap) != 0, g_Flags.z));
  o.specular = float4(s.lit, (0.0 - s.height) * s.grass + s.height, 0.0, 0.0);
  o.rim = 0.0;
  o.emissive = 0.0;
  return o;
}
#endif

// ---------------------------------------------------------------------------------------------------------------
// The long grass patches, VS 0x82BF2404 / PS 0x82BF3FC0
//
// A patch mesh's four copies of its vertices (db::dbGardenLongGrassVertex_s) in a row, its quads as triangles; the
// index of the indexed draw (SV_VertexID) gives the copy, as the game's index decoding with VS c247 does, and the copy
// gives the fin corner (c240 to c243). VS c6.x is what the ground's shells left there (the grid's columns).

struct LongGrassVertex {
  float3 position : TEXCOORD0;
  float3 normal : TEXCOORD1;
  float4 texcoord0 : TEXCOORD2;  // z the fin's height, w its tint weight
  float2 texcoord1 : TEXCOORD3;  // not read
};

struct FinsInterpolators {
  float4 position : SV_Position;
  float4 o0 : TEXCOORD0;  // xy the grass uv, zw the fin's uv
  float4 o1 : TEXCOORD1;  // x the sun's light, z the tint test, w the sway
};

#if defined(DETIP_STAGE_VERTEX)
static const float4 kFinCorners[4] = {float4(0.0, 1.0, 0.0, 0.0), float4(0.0, 0.0, 1.0, 0.0), float4(1.0, 0.0, 1.0, 0.0), float4(1.0, 1.0, 0.0, 0.0)};

FinsInterpolators RaceFinsVS(LongGrassVertex v, uint index : SV_VertexID) {
  const float4 c252 = float4(3.141592654, 0.5, 6.283185308, 0.1591549431);
  FinsInterpolators o;
  const uint corner = uint(floor(float(index) * g_VsC247.y + g_VsC247.w));
  const float4 c = kFinCorners[min(corner, 3u)];
  float4 r5 = float4(0.0, c.z, c.x, c.y);
  const float4 r1 = float4(v.position, 1.0);
  float4 r3 = v.texcoord0;
  r3.y = r5.y;
  r3.y = r3.y * r3.z;
  r5.w = r5.w * r3.z;
  o.o0.zw = r5.zw;
  r5 = r1;
  r5.y = r3.y * 15.0 + r1.y;
  float2 r0 = float2(r1.x + r1.z, 0.0);
  r0.x = r0.x + g_Vs[6].x;
  r0.x = r0.x * c252.w + c252.y;
  r0.x = frac(r0.x);
  const float angle = r0.x * c252.z - c252.x;
  r0 = float2(sin(angle), cos(angle)) * r3.y;
  r5.z = r5.z + r0.x;
  r5.x = r5.x + r0.y;
  o.position = PassPosition(Rows(r5, 0));
  o.o0.x = r1.x * 0.001953125 + 0.5;
  o.o0.y = r1.z * 0.001953125 + 0.5;
  o.o1 = float4(saturate(dot(v.normal, -g_VsC20.xyz)), 0.0, r3.w - 0.999, r3.y * 0.1);
  return o;
}
#else
float4 RaceFinsPS(FinsInterpolators i) : SV_Target0 {
  const float4 c9 = float4(1.0, 3.0, 0.00078125, 0.00138888);
  const float4 c11 = float4(0.5373, 0.4510, 0.3529, 0.999);
  const float4 c12 = float4(0.6196, 0.5333, 0.4118, 1.0);
  float4 r0;
  r0.w = DETIP_SAMPLE(g_Fetch0, i.o0.zw).w;
  r0.xyz = DETIP_SAMPLE(g_Fetch1, i.o0.xy).xyz;
  float4 r1 = i.o1;
  if (r1.z > 0.0) {
    r0.xyz = r0.xyz + c11.xyz;
    r0.xyz = r0.xyz * c12.xyz;
  }
  r1.w = saturate(dot(r1.xyz, -g_Ps[2].xyz));
  r1.xyz = r1.w * g_Ps[3].xyz + g_Ps[1].xyz;
  const float4 colour = float4(r0.xyz * r1.xyz, saturate(c9.y * r0.w));
  AlphaTest(colour.a);
  return colour;
}
#endif

// ---------------------------------------------------------------------------------------------------------------
// The grass shells on the perimeter meshes, VS 0x82BF23F4 / PS 0x82BF4020 (layer 0) and PS 0x82BF4000 (layers 1 to 11)
//
// The perimeter mesh pushed out along its normal by the layer's VS c4.y and moved along the track by VS c12.x. The
// vertex shader kills a vertex without grass (texcoord1 0); natively the triangles whose three vertices it kills are
// left out of the index list.

struct PerimeterShellInterpolators {
  float4 position : SV_Position;
  float4 o0 : TEXCOORD0;  // xy the grass uv, zw the fur's uv
  float4 o1 : TEXCOORD1;  // xy the shadow map's uv (not read), z above the layer, w the sun's light (not read)
  float3 o2 : TEXCOORD2;  // x the tint test, y the grass amount
};

#if defined(DETIP_STAGE_VERTEX)
PerimeterShellInterpolators RacePerimeterShellVS(PerimeterVertex v) {
  const float4 c252 = float4(3.141592654, 0.5, 6.283185308, 0.1591549431);
  const float4 c247 = float4(0.5, 0.001953125, 0.0, 0.3);
  const float4 c4 = g_Vs[4];
  PerimeterShellInterpolators o;
  const float4 r1 = float4(v.position, 1.0);
  float4 r0 = float4(v.normal * c4.y + r1.xyz, r1.w);
  o.o1.z = -c4.w > -v.texcoord1 ? 1.0 : 0.0;
  r0.z = r0.z + g_Vs[12].x;
  o.position = PassPosition(Rows(r0, 0));
  float r6x = r1.x + r1.z;
  r6x = r6x * c247.w + g_Vs[6].x;
  r6x = r6x * c252.w + c252.y;
  r6x = frac(r6x);
  r6x = r6x * c252.z - c252.x;
  r6x = sin(r6x);
  float2 r5 = r6x * c4.z + v.texcoord2;
  o.o0.x = r1.x * c247.y + c247.x;
  o.o0.y = r1.z * c247.y + c247.x;
  r5 = r5 * 6.0;
  o.o0.zw = r5;
  o.o1.w = max(dot(v.normal, -g_Vs[5].xyz), 0.0);
  o.o2 = float3(v.texcoord0 - 0.999, v.texcoord1, 0.0);
  float4 r = Rows(r1, 8);
  r.w = RcpClamped(r.w);
  o.o1.xy = r.xy * r.w;
  return o;
}
#else
float4 RacePerimeterShellBasePS(PerimeterShellInterpolators i) : SV_Target0 {
  const float3 grass = g_Fetch1.SampleBias(g_Fetch1Sampler, i.o0.xy, 2.0).xyz;
  const float4 colour = float4(grass, i.o2.y * i.o2.y);
  AlphaTest(colour.a);
  return colour;
}

float4 RacePerimeterShellPS(PerimeterShellInterpolators i) : SV_Target0 {
  const float4 c4 = float4(2.0, 1.0, 0.05, 0.16666667);
  float4 r0;
  r0.w = DETIP_SAMPLE(g_Fetch0, i.o0.zw).w;
  r0.xyz = g_Fetch1.SampleBias(g_Fetch1Sampler, i.o0.xy, 2.0).xyz;
  r0.xyz = c4.z * g_Ps[0].w + r0.xyz;
  r0.w = c4.x * r0.w;
  const float r1z = i.o2.y * i.o2.y;
  r0.w = r0.w * r1z;
  if (g_Flags.x & kFlagToneMap) {
    r0.xyz = ToneMapScaleFirst(r0.xyz);
  }
  AlphaTest(r0.w);
  return r0;
}
#endif
