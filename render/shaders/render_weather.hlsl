// The game's weather drawn (weather/weather_work.h, docs/re/weather_draw.md), ported from the old game's
// native_weather.hlsl, which was ported by hand from the game's assembled shaders.
//
// Entry points:
//
//   WeatherSkyVS / WeatherSkyPS   the sky ring (weather type 0): VS 0x82BF2784 (vs.1.1) / PS 0x82BF4160, an analytic
//                                 gradient between a zenith and a horizon colour by the angle to the sun or moon
//
//   WeatherStarsVS / PS           the stars (type 2), points
//   WeatherUvVS, WeatherTexColourPS  the sun and the moon (3, 4), the cloud dome (11) and the lightning (15)
//   WeatherCloudVS and WeatherCloudHaloPS, HaloDimPS, LitPS, LitHaloPS  the horizon band (12) and the cloud sprites (14)
//   WeatherRainVS, WeatherTexPS   the rain (6)
//   WeatherSnowVS / PS            the snow (16), one of the snowflake's two slices a flake
//
// Xenos rules kept where they change a result: log and exp are base 2; rcpc and rsqc clamp to the largest float. The main
// scene's depth is reversed in the vertex shaders (PassPosition), as the models' and the ground's is.

#include "render_slots.hlsli"

DETIP_TEXTURE(Texture2D<float4>, g_Source0, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Source1, 1);

static const float kFloatMax = 3.402823466e+38;

// g_Flags.x bits.
static const uint kFlagToneMap = 1;        // PS b132: the scene's tone curve
static const uint kFlagReversedDepth = 2;  // the pass' depth is reversed

DETIP_UNIFORMS(WeatherConstants, 0) {
  row_major float4x4 g_WorldViewProjection;  // VS c0..c3: transpose(world * view * projection)
  row_major float4x4 g_World;                // VS c4..c7: transpose(world), the sky ring around the camera
  float4 g_SkyColourA;                       // PS c10: the colour the gradient goes to where it is bright
  float4 g_SkyColourB;                       // PS c11: the colour where it is dark
  float4 g_SkyLight;                         // PS c12: xyz unit direction toward the brightest sun or moon, w a scale
  uint4 g_Flags;                             // x: kFlag* bits
  float4 g_Colour;                           // the stars' and the textured types' tint, the alpha a scale
  float4 g_CloudColour;                      // halo and halo dim: rgb colour, w alpha scale
  float4 g_CloudHalo;                        // xy the sun in clip space after the divide, z the halo's strength
  float4 g_CloudLightDirection;              // lit: the sun's direction in the cloud's space
  float4 g_CloudLitColour;                   // lit: the lit colour; w the lit halo's output alpha scale
  float4 g_CloudAmbient;
  float4 g_PrecipitationScroll;              // rain and snow: the offset taken off before the box wrap
  float4 g_PrecipitationBoxMin;
  float4 g_PrecipitationBoxSize;
  float4 g_PrecipitationSideBase;            // the quad's side (times u) and fall (times v) over their bases
  float4 g_PrecipitationSide;
  float4 g_PrecipitationFallBase;
  float4 g_PrecipitationFall;
  float4 g_SnowSway;                         // x the phase, y the radius, z and w the distances the flakes fade from and to
  float4 g_SnowHeight;                       // x and y the world heights the flakes fade from and to, z the camera's
  float4 g_AlphaReference;                   // x: kept above (GREATER)
  uint4 g_Texture0;                          // x: the border mode of texture 0 (render_slots.hlsli, Bordered)
  uint4 g_Texture1;                          // x: the border mode of texture 1
};

// The draw's two textures, each with its border made in the shader.
float4 SampleTexture0(float2 uv) { return Bordered(g_Texture0.x, uv, DETIP_SAMPLE(g_Source0, uv)); }
float4 SampleTexture1(float2 uv) { return Bordered(g_Texture1.x, uv, DETIP_SAMPLE(g_Source1, uv)); }

float RcpClamped(float x) { return clamp(1.0 / x, -kFloatMax, kFloatMax); }
float RsqClamped(float x) { return min(rsqrt(x), kFloatMax); }

// A clip space position for the pass: the game's depth, turned around where the pass' is reversed.
float4 PassPosition(float4 clip) {
  if (g_Flags.x & kFlagReversedDepth) {
    clip.z = clip.w - clip.z;
  }
  return clip;
}

struct SkyVertex {
  float3 position : TEXCOORD0;  // FLOAT3
  float2 uv : TEXCOORD1;        // FLOAT2 (the texture it would index is never sampled)
};

struct SkyInterpolators {
  float4 position : SV_Position;
  float4 direction : TEXCOORD0;  // oT0: the vertex in world space (the ring is centred on the camera)
};

SkyInterpolators WeatherSkyVS(SkyVertex v) {
  const float4 p = float4(v.position, 1.0);
  SkyInterpolators o;
  o.position = PassPosition(mul(g_WorldViewProjection, p));
  o.direction = mul(g_World, p);
  return o;
}

float4 WeatherSkyPS(SkyInterpolators i) : SV_Target0 {
  const float3 d = i.direction.xyz * RsqClamped(abs(dot(i.direction.xyz, i.direction.xyz)));
  // The angle to the light: acos by a short series, pi/2 - (c + c^3/6 + 0.075 |c|^5 + 0.0446 |c|^7).
  const float c = dot(g_SkyLight.xyz, d);
  const float lc = log2(abs(c));
  float s = exp2(lc * 3.0) * 0.16666667 + c;
  s = exp2(lc * 5.0) * 0.075 + s;
  s = exp2(lc * 7.0) * 0.0446429 + s;
  const float glow = exp2((1.570796327 - s) * -3.0);
  // Brighter toward the horizon (by the view direction's height) and around the light.
  const float horizon = 1.0 - exp2(RcpClamped(d.y) * -0.32);
  float f = 10.0 * glow + 0.91;
  f = c * c * 0.45 + f;
  f = saturate(f * horizon * g_SkyLight.w);
  float4 colour = (g_SkyColourA - g_SkyColourB) * f + g_SkyColourB;
  if (g_Flags.x & kFlagToneMap) {
    const float3 r = float3(RcpClamped(colour.r + 1.0), RcpClamped(colour.g + 1.0), RcpClamped(colour.b + 1.0));
    colour.rgb = colour.rgb * r * 1.5;
    colour.a = 1.0;
  }
  return colour;
}

// The other types, from the old game's native_effects.hlsl.

float XenosMul(float a, float b) { return (a == 0.0 || b == 0.0) ? 0.0 : a * b; }

// The fixed function alpha test, GREATER.
float4 Tested(float4 colour) {
  if (!(colour.a > g_AlphaReference.x)) discard;
  return colour;
}

// The stars (VS 0x82BF2384, PS 0x82BF3EC0).
struct StarVertex {
  float3 position : TEXCOORD0;
  float4 colour : TEXCOORD1;  // D3DCOLOR's bytes (B, G, R, A) read in order
};

struct StarInterpolators {
  float4 position : SV_Position;
  float4 colour : COLOR0;
};

// A star is one pixel. The size has to be written: a point without one has no defined size on Metal and Vulkan, and Apple's
// GPUs draw it as a huge square.
struct StarPoint {
  StarInterpolators star;
  [[vk::builtin("PointSize")]] float size : PSIZE;
};

StarPoint WeatherStarsVS(StarVertex v) {
  StarPoint o;
  o.star.position = PassPosition(mul(g_WorldViewProjection, float4(v.position, 1.0)));
  o.star.colour = v.colour.zyxw;
  o.size = 1.0;
  return o;
}

float4 WeatherStarsPS(StarInterpolators i) : SV_Target0 { return Tested(i.colour * g_Colour); }

// Textured quads and strips (VS 0x82BF2354 and 0x82BF2774, PS 0x82BF3E90 tinted, 0x82BF3E50 plain).
struct UvInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

UvInterpolators WeatherUvVS(SkyVertex v) {
  UvInterpolators o;
  o.position = PassPosition(mul(g_WorldViewProjection, float4(v.position, 1.0)));
  o.uv = v.uv;
  return o;
}

float4 WeatherTexColourPS(UvInterpolators i) : SV_Target0 { return Tested(SampleTexture0(i.uv) * g_Colour); }

float4 WeatherTexPS(UvInterpolators i) : SV_Target0 { return Tested(SampleTexture0(i.uv)); }

// The horizon band and the cloud sprites (VS 0x82BF2794).
struct CloudInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 clip : TEXCOORD1;  // the game's clip space position, divided per pixel for the halo
};

CloudInterpolators WeatherCloudVS(SkyVertex v) {
  const float4 clip = mul(g_WorldViewProjection, float4(v.position, 1.0));
  CloudInterpolators o;
  o.position = PassPosition(clip);
  o.uv = v.uv;
  o.clip = clip;
  return o;
}

// The halo's weight around the sun: 1 - 1.5 * min(distance in clip space after the divide, limit), times its strength.
float CloudHalo(float4 clip, float limit) {
  const float r = 1.0 / clip.w;
  const float2 d = g_CloudHalo.xy - float2(XenosMul(clip.x, r), XenosMul(clip.y, r));
  return (clamp(sqrt(dot(d, d)), 0.0, limit) * -1.5 + 1.0) * g_CloudHalo.z;
}

// PS 0x82BF4170: brightens and thickens the cloud near the sun.
float4 WeatherCloudHaloPS(CloudInterpolators i) : SV_Target0 {
  float4 t = SampleTexture0(i.uv);
  float4 bright = t * (t.a * -2.7 + 3.0);
  bright.w = bright.w * 5.0;
  t.w = t.w * g_CloudColour.w;  // scaled before the lerp reads it
  t = (bright - t) * CloudHalo(i.clip, 0.66) + t;
  return Tested(float4(t.rgb * g_CloudColour.rgb, t.w));
}

// PS 0x82BF4180: the same lerp toward 0.3 of the colour and the unscaled alpha (dims the cloud near the sun).
float4 WeatherCloudHaloDimPS(CloudInterpolators i) : SV_Target0 {
  float4 t = SampleTexture0(i.uv);
  const float4 dim = float4(t.rgb * 0.3, t.a);
  t.w = t.w * g_CloudColour.w;
  t = (dim - t) * CloudHalo(i.clip, 0.66) + t;
  return Tested(float4(t.rgb * g_CloudColour.rgb, t.w));
}

// How much of the sun a cloud's normal map takes.
float CloudSunlight(float2 uv) {
  const float3 n = SampleTexture1(uv).xyz * 2.0 - 1.0;
  return max(dot(-(n * rsqrt(dot(n, n))), g_CloudLightDirection.xyz), 0.0);
}

// PS 0x82BF4190: lit by the sun from the normal map.
float4 WeatherCloudLitPS(CloudInterpolators i) : SV_Target0 {
  const float4 t = SampleTexture0(i.uv);
  const float4 light = max(CloudSunlight(i.uv) * g_CloudLitColour + g_CloudAmbient, 0.0);
  return Tested(float4(t.rgb * light.rgb, t.w));
}

// PS 0x82BF41A0: lit, with a halo added to the colour and the alpha near the sun (its limit 0.666 here).
float4 WeatherCloudLitHaloPS(CloudInterpolators i) : SV_Target0 {
  const float4 t = SampleTexture0(i.uv);
  const float4 light = CloudSunlight(i.uv) * g_CloudLitColour + g_CloudAmbient;
  const float halo = CloudHalo(i.clip, 0.666) * (t.a * -2.0 + 2.0);
  return Tested(float4(t.rgb * light.rgb + halo, (t.a * halo + t.a) * g_CloudLitColour.w));
}

// Rain (VS 0x82BF2754): each quad's four vertices share one position in the unit cube; the box wraps around the camera
// and the corner is built from the uv.
float4 PrecipitationPosition(SkyVertex v) {
  float4 p = frac(float4(v.position, 1.0) - g_PrecipitationScroll);
  p = p * g_PrecipitationBoxSize + g_PrecipitationBoxMin;
  p += g_PrecipitationSide * v.uv.x + g_PrecipitationSideBase + (g_PrecipitationFall * v.uv.y + g_PrecipitationFallBase);
  return float4(p.xyz, 1.0);
}

UvInterpolators WeatherRainVS(SkyVertex v) {
  UvInterpolators o;
  o.position = PassPosition(mul(g_WorldViewProjection, PrecipitationPosition(v)));
  o.uv = v.uv;
  return o;
}

// Snow (VS 0x82BF27A4, PS 0x82BF41B0): the flake sways by its number and fades by distance and height; its number picks
// one of four slice coordinates, which fall on the snowflake's two slices (WeatherSnowPS).
struct SnowInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float fade : TEXCOORD1;
  nointerpolation float slice : TEXCOORD2;
};

SnowInterpolators WeatherSnowVS(SkyVertex v, uint id : SV_VertexID) {
  float4 p = PrecipitationPosition(v);
  // By the quad's first vertex: a phase by its number within 50, a radius by its number within 10.
  const float base = float(id / 4 * 4);
  const float phase = base - floor(base * 0.02) * 50.0;
  const float radius = base - floor(base * 0.1) * 10.0;
  const float angle = frac((g_SnowSway.x + phase) * 0.159154943) * 6.28318531 - 3.14159265;
  p.xz += float2(sin(angle), cos(angle)) * radius * g_SnowSway.y;

  const float near = saturate(XenosMul(g_SnowSway.w - length(p.xyz), RcpClamped(g_SnowSway.w - g_SnowSway.z)));
  const float high = saturate(XenosMul(p.y - g_SnowHeight.x + g_SnowHeight.z, RcpClamped(g_SnowHeight.y - g_SnowHeight.x)));
  SnowInterpolators o;
  o.position = PassPosition(mul(g_WorldViewProjection, p));
  o.uv = v.uv;
  o.fade = near * high;
  o.slice = float(id / 4 % 4);
  return o;
}

// The game fetches its snowflake texture as a volume over the array's two slices at w = slice / 3, the W filter point:
// slices 0 and 1 of a flake's four read the first slice, 2 and 3 the second. The renderer keeps each slice as a 2D
// texture of its own, g_Texture0 and g_Texture1.
float4 WeatherSnowPS(SnowInterpolators i) : SV_Target0 {
  const float4 t = i.slice < 1.5 ? SampleTexture0(i.uv) : SampleTexture1(i.uv);
  return Tested(float4(t.rgb, t.a * i.fade));
}
