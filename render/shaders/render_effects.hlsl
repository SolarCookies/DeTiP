// The fxNextGen particles drawn (effects/effect_work.h, docs/re/effects.md 3.4 to 3.8), ported from the old game's
// native_effects.hlsl, which was ported by hand from the game's assembled shaders (data/effect_shaders).
//
// Entry points:
//
//   SpriteBillboardVS        VS 0x82BF2664, render type 0: the corner turned by the roll in view space
//   SpriteOrientedVS         VS 0x82BF2654, render type 2: the corner through the sprite's own three rows
//   SpriteBillboardMaskVS    VS 0x82BF2684, type 0 with the emitter's mask (flag 0x400): a second uv round the emitter
//   SpriteOrientedMaskVS     VS 0x82BF2674, type 2 with the mask
//   SpriteBillboardLitVS     VS 0x82BF2644, render type 1: and the sprite's frame for the normal map
//   SpriteOrientedLitVS      VS 0x82BF2634, render type 3
//   SpritePS                 PS 0x82BF4070: texture times the vertex colour
//   SpriteMaskPS             PS 0x82BF4080: and times the mask
//   SpriteLitPS              PS 0x82BF4060: normal mapped, the sun on both faces, specular
//   EffectColourVS / PS      VS 0x82BF2384, PS 0x82BF3E20: a triangle particle (render type 6) in its vertex colours
//
// Xenos rules kept where they change a result: log and exp are base 2, zero times anything is zero where an infinity
// can meet a zero. The main scene's depth is reversed in the vertex shaders (PassPosition), as the models' is. No
// particle shader reads the scene's depth or colour (no soft particles on the console). The fixed function alpha test
// (GREATER) and alpha to mask are done at the end of the pixel shaders, switched by g_Flags.

#include "render_alpha_to_mask.hlsli"
#include "render_slots.hlsli"

DETIP_TEXTURE(Texture2D<float4>, g_Source0, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Source1, 1);

// g_Flags.x bits.
static const uint kFlagReversedDepth = 1;
static const uint kFlagAlphaTest = 2;
static const uint kFlagAlphaToMask = 4;  // g_Flags.y holds the control byte

DETIP_UNIFORMS(EffectConstants, 0) {
  row_major float4x4 g_Projection;           // sprite VS c4..c7: transpose(the effect camera's projection)
  row_major float4x4 g_WorldViewProjection;  // triangle VS c0..c3: transpose(world * view * projection)
  float4 g_EmitterCentreView;                // mask sprite VS c0: the emitter's base in view space
  float4 g_LitSunDirection;                  // lit sprite PS c1: the sun's direction in view space
  float4 g_LitSunColour;                     // PS c2
  float4 g_LitAmbient;                       // PS c3
  float4 g_LitHalfVector;                    // PS c4
  float4 g_LitSpecular;                      // PS c5: rgb the specular colour, w its power
  float4 g_AlphaReference;                   // x: kept above (GREATER)
  uint4 g_Flags;                             // x: kFlag* bits; y: the alpha to mask control byte
  uint4 g_Texture0;                          // s0: x its border mode (render_slots.hlsli, Bordered)
  uint4 g_Texture1;                          // s1 (the mask, or the lit sprites' normal map): x its border mode
};

// The draw's two textures, each with its border made in the shader.
float4 SampleTexture0(float2 uv) { return Bordered(g_Texture0.x, uv, DETIP_SAMPLE(g_Source0, uv)); }
float4 SampleTexture1(float2 uv) { return Bordered(g_Texture1.x, uv, DETIP_SAMPLE(g_Source1, uv)); }

float XenosMul(float a, float b) { return (a == 0.0 || b == 0.0) ? 0.0 : a * b; }

// A clip space position for the pass: the game's depth, turned around where the pass' is reversed.
float4 PassPosition(float4 clip) {
  if (g_Flags.x & kFlagReversedDepth) {
    clip.z = clip.w - clip.z;
  }
  return clip;
}

// The fixed function alpha test, GREATER, and alpha to mask (the sprites that take it draw with blending off, so a
// pixel is written whole or dropped).
float4 Tested(float4 colour, float2 pixel) {
  colour.a = AlphaToMask((g_Flags.x & kFlagAlphaToMask) ? kAlphaToMaskCut : kAlphaToMaskOff, g_Flags.y, colour.a, pixel);
  if ((g_Flags.x & kFlagAlphaTest) && !(colour.a > g_AlphaReference.x)) discard;
  return colour;
}

// effects/effect_work.h, SpriteVertex.
struct SpriteVertex {
  float2 corner : TEXCOORD0;  // (-w, -h), (w, -h), (w, h), (-w, h)
  float2 uv : TEXCOORD1;      // (0, 1), (1, 1), (1, 0), (0, 0)
  float4 centre : TEXCOORD2;  // xyz the particle's centre in view space; w 1 / the mask radius, or 0
  float4 colour : TEXCOORD3;
  float angle : TEXCOORD4;    // the billboard's roll in radians
  float3 row0 : TEXCOORD5;    // the oriented sprite's rows: corner_view.x = dot(corner, row0)
  float3 row1 : TEXCOORD6;
  float3 row2 : TEXCOORD7;
};

struct SpriteInterpolators {
  float4 position : SV_Position;
  float4 uv : TEXCOORD0;   // xy the uv; zw the mask's uv
  float4 colour : COLOR0;
};

struct LitSpriteInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float3 frame0 : NORMAL0;  // the sprite's frame in view space, for the normal map
  float3 frame1 : NORMAL1;
  float3 frame2 : NORMAL2;
  float4 colour : COLOR0;
};

// The billboard's rows: the roll wrapped to -pi..pi, then (cos, -sin, 0) and (sin, cos, 0).
void BillboardRows(float angle, out float3 row0, out float3 row1) {
  const float a = frac((angle + 3.141592654) * 0.1591549431) * 6.283185307 - 3.141592654;
  const float s = sin(a);
  const float c = cos(a);
  row0 = float3(c, -s, 0.0);
  row1 = float3(s, c, 0.0);
}

float4 BillboardViewPosition(SpriteVertex v, float3 row0, float3 row1) {
  const float3 corner = float3(v.corner, 0.0);
  return float4(dot(corner, row0) + v.centre.x, dot(corner, row1) + v.centre.y, v.centre.z, 1.0);
}

float4 OrientedViewPosition(SpriteVertex v) {
  const float3 corner = float3(v.corner, 0.0);
  return float4(dot(corner, v.row0) + v.centre.x, dot(corner, v.row1) + v.centre.y, dot(corner, v.row2) + v.centre.z, 1.0);
}

// The mask's uv: the vertex round the emitter's centre in view space, scaled by s = 1 / the mask radius.
float2 MaskUv(float4 view, float s) {
  const float4 d = view - g_EmitterCentreView;
  return float2(d.x * s + 0.5, d.y * -s + 1.0);
}

SpriteInterpolators SpriteOut(float4 view, SpriteVertex v, float2 mask) {
  SpriteInterpolators o;
  o.position = PassPosition(mul(g_Projection, view));
  o.uv = float4(v.uv, mask);
  o.colour = v.colour;
  return o;
}

SpriteInterpolators SpriteBillboardVS(SpriteVertex v) {
  float3 row0, row1;
  BillboardRows(v.angle, row0, row1);
  return SpriteOut(BillboardViewPosition(v, row0, row1), v, float2(v.centre.w, 0.0));
}

SpriteInterpolators SpriteOrientedVS(SpriteVertex v) {
  return SpriteOut(OrientedViewPosition(v), v, float2(v.centre.w, 0.0));
}

SpriteInterpolators SpriteBillboardMaskVS(SpriteVertex v) {
  float3 row0, row1;
  BillboardRows(v.angle, row0, row1);
  const float4 view = BillboardViewPosition(v, row0, row1);
  return SpriteOut(view, v, MaskUv(view, v.centre.w));
}

// The game writes the oriented sprite's centre w as 0, so its mask uv is the constant (0.5, 1).
SpriteInterpolators SpriteOrientedMaskVS(SpriteVertex v) {
  const float4 view = OrientedViewPosition(v);
  return SpriteOut(view, v, MaskUv(view, v.centre.w));
}

LitSpriteInterpolators SpriteBillboardLitVS(SpriteVertex v) {
  float3 row0, row1;
  BillboardRows(v.angle, row0, row1);
  LitSpriteInterpolators o;
  o.position = PassPosition(mul(g_Projection, BillboardViewPosition(v, row0, row1)));
  o.uv = v.uv;
  o.frame0 = row0;
  o.frame1 = row1;
  o.frame2 = float3(0.0, 0.0, 1.0);
  o.colour = v.colour;
  return o;
}

LitSpriteInterpolators SpriteOrientedLitVS(SpriteVertex v) {
  LitSpriteInterpolators o;
  o.position = PassPosition(mul(g_Projection, OrientedViewPosition(v)));
  o.uv = v.uv;
  o.frame0 = v.row0;
  o.frame1 = v.row1;
  o.frame2 = v.row2;
  o.colour = v.colour;
  return o;
}

// PS 0x82BF4070.
float4 SpritePS(SpriteInterpolators i) : SV_Target0 {
  return Tested(SampleTexture0(i.uv.xy) * i.colour, i.position.xy);
}

// PS 0x82BF4080: (mask * colour) * texture, in the game's order.
float4 SpriteMaskPS(SpriteInterpolators i) : SV_Target0 {
  const float4 t = SampleTexture0(i.uv.xy);
  const float4 mask = SampleTexture1(i.uv.zw);
  return Tested((mask * i.colour) * t, i.position.xy);
}

// PS 0x82BF4060: the normal map turned into view space by the sprite's frame, the sun on both faces plus the ambient
// times the vertex colour, and the specular added on top.
float4 SpriteLitPS(LitSpriteInterpolators i) : SV_Target0 {
  float3 n = SampleTexture1(i.uv).xyz * 2.0 - 1.0;
  n = n * rsqrt(dot(n, n));
  const float4 t = SampleTexture0(i.uv);
  const float3 nv = float3(dot(n, i.frame0), dot(n, i.frame1), dot(n, i.frame2));
  const float4 light = (abs(dot(nv, g_LitSunDirection.xyz)) * g_LitSunColour + g_LitAmbient) * i.colour;
  // pow as exp(log(x) * p): x = 0 gives 0 for p > 0 and 1 for p = 0 (Xenos 0 * -infinity = 0).
  const float specular = exp2(XenosMul(g_LitSpecular.w, log2(abs(max(dot(g_LitHalfVector.xyz, nv), 0.0)))));
  return Tested(float4(specular * g_LitSpecular.rgb + t.rgb * light.rgb, t.a * i.colour.a), i.position.xy);
}

// A triangle particle, VS 0x82BF2384 and PS 0x82BF3E20.
struct ColourVertex {
  float3 position : TEXCOORD0;
  float4 colour : TEXCOORD1;
};

struct ColourInterpolators {
  float4 position : SV_Position;
  float4 colour : COLOR0;
};

ColourInterpolators EffectColourVS(ColourVertex v) {
  ColourInterpolators o;
  o.position = PassPosition(mul(g_WorldViewProjection, float4(v.position, 1.0)));
  o.colour = v.colour;
  return o;
}

float4 EffectColourPS(ColourInterpolators i) : SV_Target0 { return Tested(i.colour, i.position.xy); }
