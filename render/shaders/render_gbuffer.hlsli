// The deferred renderer's G-buffer as its fills (render_model.hlsl ModelGBufferPS, render_terrain.hlsl
// TerrainGroundGBufferPS) write it and its lighting pass (render_deferred.hlsl) reads it (docs/native_deferred.md 2.2
// and 11): five targets, the colours the light multiplies and the surface's normal.
//
//   target 0  base      B', the colour the diffuse and ambient light multiply; alpha the draw's alpha
//   target 1  normal    xy the normal on the octahedron's square; z the specular exponent (the ground: the normal's
//                       length, as the ground's normal is not normalised); w the flags below
//   target 2  specular  S', the specular colour (the ground: x its specular's strength, y its screen mask's unshadowed)
//   target 3  rim       R', the velvet ramp's colour before its light
//   target 4  emissive  E'
//
// The flags, a small integer: bit 0 a fill wrote the pixel, bit 1 the game's tone curve follows the light, bit 2 a
// pinata (an animal's model, as the CPU marks it) drew it (the improved lighting's Paper Light), bit 3 its emissive is
// the game's self lighting of a character and no glow (models/model_work.h ModelDraw::glows), and from bit 4 the
// pixel's row of the frame's light table (deferred/deferred_lighting.h), whose kind says how it is lit.

#ifndef RENDER_GBUFFER_HLSLI
#define RENDER_GBUFFER_HLSLI

static const uint kGBufferWritten = 1;
static const uint kGBufferToneMap = 2;
static const uint kGBufferPinata = 4;
static const uint kGBufferSelfLit = 8;
static const uint kGBufferRowShift = 4;

struct GBufferTargets {
  float4 base : SV_Target0;
  float4 normal : SV_Target1;
  float4 specular : SV_Target2;
  float4 rim : SV_Target3;
  float4 emissive : SV_Target4;
};

// The flags of a pixel the fill wrote, lit by `row`.
float GBufferFlags(bool tone_map, uint row, bool pinata = false, bool self_lit = false) {
  return float(kGBufferWritten | (tone_map ? kGBufferToneMap : 0u) | (pinata ? kGBufferPinata : 0u) | (self_lit ? kGBufferSelfLit : 0u) | (row << kGBufferRowShift));
}

// A unit vector onto the octahedron's square.
float2 OctahedralEncode(float3 n) {
  n /= abs(n.x) + abs(n.y) + abs(n.z);
  if (n.z < 0.0) {
    const float2 sign_xy = float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    n.xy = (1.0 - abs(n.yx)) * sign_xy;
  }
  return n.xy;
}

// The octahedron's square back onto the unit sphere.
float3 OctahedralDecode(float2 e) {
  float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) {
    const float2 sign_xy = float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    n.xy = (1.0 - abs(n.yx)) * sign_xy;
  }
  return normalize(n);
}

#endif
