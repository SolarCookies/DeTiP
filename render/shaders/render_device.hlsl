// The game's own draws on its device (device/device_work.h, docs/native_device_draw.md): the small set of vertex and
// pixel shaders the game's screen space and effect helpers set by hand (the D3D device's SetVertexShader and
// SetPixelShader with the shaders made at start up, drawVertexShaderDx9Init and drawPixelShaderDx9Init), each ported
// from its assembled form (docs/re/post.md 2, docs/re/effects.md 5).
//
// Entry points:
//
//   DeviceScreenQuadVS   VS g_vsScreenQuad 0x82BF2354 (vs.1.1): oPos = v0 * c0..c3, oT0.xy = the uv
//   DeviceCopyPS         PS g_psCopy 0x82BF3E50: oC0 = s0
//   DeviceSprite2dVS     VS g_vsSprite2d 0x82BF2344: oPos = (v0 * c0..c3) * c4..c7, oT0.xy = the uv (the 2.5D
//                        sprites: a view space billboard built on the CPU, then the projection's rows)
//   DeviceTexC0PS        PS g_psTexC0 0x82BF3E90: oC0 = s0 * c0
//   DeviceAvatarShatterVS VS g_vsAvatarShatter 0x82BF23C4 (vs.1.1): r0 = (v0.xyz * c4.w + c4.xyz, v0.w),
//                        oPos = r0 * c0..c3, oT0.xy = the uv (the disintegrate effect's pieces: v0 is the position in
//                        its box, read from three unsigned normalised 10 bit fields, w 1; c4 the box's corner and side)
//   DeviceFlatDistortWorldVS  VS g_vsFlatDistortWorld 0x82BF26B4: oPos = v0 * c0..c3, o0 the uv, o1 the clip position
//                        with y negated, o2 and o3 the two colours (the flat effects: heat and water distortion)
//   DeviceFlatDistortWorldPS  PS g_psFlatDistortWorld 0x82BF4130: n = s0.rgb * 2 - 1; the screen uv (o1 / o1.w) * 0.5
//                        + 0.5 moved by n * c0.x, its u less c5.x and at most c5.y; oC0.rgb = s1(that).rgb * colour0.rgb
//                        + s2(o0).rgb * colour1.rgb, oC0.a = s0.a * colour0.a (s1 the scene's colour)
//   DeviceFlatDistortScreenVS VS g_vsFlatDistortScreen 0x82BF26C4: as the world one, o1 = the clip position * 0.5 + 0.5
//                        with y turned over (1 - y), no divide
//   DeviceFlatDistortScreenPS PS g_psFlatDistortScreen 0x82BF4140: as the world one, the screen uv o1.xy + n.xy * c0.x
//                        (no clamp)
//   DeviceLightPillarVS  VS g_vsLightPillar 0x82BF26A4 (vs.1.1): oPos = v0 * c0..c3, oT0 the uv, oD0 the colour with its
//                        alpha times the facing: v0 with y 0 turned by c0..c2 (m3x3), normalised, dotted with (0, 0, -1)
//                        (the reform effect's shafts, brightest where they face the camera)
//   DeviceLightPillarPS  PS g_psLightPillar 0x82BF4050: t = s0(uv + c0.xy), t.a *= c0.z, oC0 = t * oD0
//   DeviceLightShaftVS   VS 0x82BF2704 (vs_2_0): oPos = v0 * c0..c3, oT0 = v0 * c8..c11 with oT0.z = v1.x (the
//                        volumetric light shafts: slices through the spot light's frustum, c8..c11 the light's view,
//                        projection and texture scale, v1.x 1 on the far face and 0 on the near one)
//   DeviceLightShaftPS   PS 0x82BF40A0 (xps_3_0): uv = oT0.xy / oT0.w, oC0.rgb = s0(uv).rgb * oT0.z * c0.rgb,
//                        oC0.a = 0 (tfetch2D r1.xyz_ leaves r1.w 0)
//
// The vertex every program reads is the game's g_declScreenPos3ColorUv (0x82BF2CCC) in host form: a position, a colour
// and a uv. The game's depth is reversed where the draw's viewport ran the depth the other way, as the console's
// viewport did (minZ above maxZ). The fixed function alpha test is done at the end of the pixel shaders, switched by
// g_Flags.

#include "render_slots.hlsli"

DETIP_TEXTURE(Texture2D<float4>, g_Texture0, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Texture1, 1);
DETIP_TEXTURE(Texture2D<float4>, g_Texture2, 2);

// g_Flags.x bits.
static const uint kFlagReversedDepth = 1;
static const uint kFlagAlphaTest = 2;  // g_Flags.y: the compare (Compare, D3DCMPFUNC's order)

DETIP_UNIFORMS(DeviceConstants, 0) {
  row_major float4x4 g_VertexRows;  // VS c0..c3 as the game set them: oPos.x = dot(v0, c0) and so on
  row_major float4x4 g_VertexRowsC4;  // VS c4..c7
  float4 g_PixelC0;                 // PS c0
  float4 g_AlphaReference;          // x: the alpha test's reference (ALPHAREF)
  uint4 g_Flags;                    // x: kFlag* bits; y: the alpha test's compare
  uint4 g_Texture0Border;           // x: s0's border mode (render_slots.hlsli, Bordered)
  float4 g_PixelC5;                 // PS c5
  row_major float4x4 g_VertexRowsC8;  // VS c8..c11
};

struct DeviceVertex {
  float3 position : TEXCOORD0;
  float4 colour : TEXCOORD1;  // the vertex colour as red, green, blue, alpha / 255
  float2 uv : TEXCOORD2;
  float4 colour1 : TEXCOORD3;  // the second colour (g_declPos3UvColor2's COLOR1), zero for the other declarations
};

struct DeviceInterpolators {
  float4 position : SV_Position;
  float4 colour : COLOR0;
  float2 uv : TEXCOORD0;
};

// A clip space position for the target: the game's depth, turned around where its viewport ran it the other way.
float4 TargetPosition(float4 clip) {
  if (g_Flags.x & kFlagReversedDepth) {
    clip.z = clip.w - clip.z;
  }
  return clip;
}

float4 SampleTexture0(float2 uv) { return Bordered(g_Texture0Border.x, uv, DETIP_SAMPLE(g_Texture0, uv)); }

// The fixed function alpha test, when the draw has it on.
float4 Tested(float4 colour) {
  if (g_Flags.x & kFlagAlphaTest) {
    const float ref = g_AlphaReference.x;
    bool pass = true;
    switch (g_Flags.y) {
      case 0: pass = false; break;
      case 1: pass = colour.a < ref; break;
      case 2: pass = colour.a == ref; break;
      case 3: pass = colour.a <= ref; break;
      case 4: pass = colour.a > ref; break;
      case 5: pass = colour.a != ref; break;
      case 6: pass = colour.a >= ref; break;
      default: break;
    }
    if (!pass) discard;
  }
  return colour;
}

DeviceInterpolators DeviceScreenQuadVS(DeviceVertex v) {
  DeviceInterpolators o;
  o.position = TargetPosition(mul(g_VertexRows, float4(v.position, 1.0)));
  o.colour = v.colour;
  o.uv = v.uv;
  return o;
}

float4 DeviceCopyPS(DeviceInterpolators i) : SV_Target0 { return Tested(SampleTexture0(i.uv)); }

DeviceInterpolators DeviceSprite2dVS(DeviceVertex v) {
  DeviceInterpolators o;
  const float4 view = mul(g_VertexRows, float4(v.position, 1.0));
  o.position = TargetPosition(mul(g_VertexRowsC4, view));
  o.colour = v.colour;
  o.uv = v.uv;
  return o;
}

float4 DeviceTexC0PS(DeviceInterpolators i) : SV_Target0 { return Tested(SampleTexture0(i.uv) * g_PixelC0); }

DeviceInterpolators DeviceAvatarShatterVS(DeviceVertex v) {
  DeviceInterpolators o;
  const float4 c4 = g_VertexRowsC4[0];
  o.position = TargetPosition(mul(g_VertexRows, float4(v.position * c4.w + c4.xyz, 1.0)));
  o.colour = v.colour;
  o.uv = v.uv;
  return o;
}

// The flat effects' interpolators: the uv, where on the screen the scene is read (o1), the two colours.
struct FlatInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 screen : TEXCOORD1;
  float4 colour0 : COLOR0;
  float4 colour1 : COLOR1;
};

FlatInterpolators FlatVertex(DeviceVertex v, out float4 clip) {
  FlatInterpolators o;
  clip = mul(g_VertexRows, float4(v.position, 1.0));
  o.position = TargetPosition(clip);
  o.uv = v.uv;
  o.colour0 = v.colour;
  o.colour1 = v.colour1;
  o.screen = clip;
  return o;
}

FlatInterpolators DeviceFlatDistortWorldVS(DeviceVertex v) {
  float4 clip;
  FlatInterpolators o = FlatVertex(v, clip);
  o.screen = float4(clip.x, -clip.y, clip.z, clip.w);
  return o;
}

FlatInterpolators DeviceFlatDistortScreenVS(DeviceVertex v) {
  float4 clip;
  FlatInterpolators o = FlatVertex(v, clip);
  float4 screen = clip * 0.5 + 0.5;
  screen.y = 1.0 - screen.y;
  o.screen = screen;
  return o;
}

// The colour both flat pixel shaders write: the scene read at `sceneUv` times colour0, plus s2 times colour1; the alpha
// s0's times colour0's.
float4 FlatColour(FlatInterpolators i, float4 distortion, float2 sceneUv) {
  const float3 scene = DETIP_SAMPLE(g_Texture1, sceneUv).rgb;
  const float3 tint = DETIP_SAMPLE(g_Texture2, i.uv).rgb * i.colour1.rgb;
  return Tested(float4(scene * i.colour0.rgb + tint, distortion.a * i.colour0.a));
}

float4 DeviceFlatDistortWorldPS(FlatInterpolators i) : SV_Target0 {
  const float4 distortion = SampleTexture0(i.uv);
  const float3 n = distortion.rgb * 2.0 - 1.0;
  float4 uv = i.screen * (1.0 / i.screen.w);
  uv = uv * 0.5 + 0.5;
  uv.xy = n.xy * g_PixelC0.x + uv.xy;
  uv.x = min(uv.x - g_PixelC5.x, g_PixelC5.y);
  return FlatColour(i, distortion, uv.xy);
}

float4 DeviceFlatDistortScreenPS(FlatInterpolators i) : SV_Target0 {
  const float4 distortion = SampleTexture0(i.uv);
  const float3 n = distortion.rgb * 2.0 - 1.0;
  return FlatColour(i, distortion, n.xy * g_PixelC0.x + i.screen.xy);
}

// The reform effect's light shafts: the facing fades a shaft's sides. A vs.1.1 colour output is saturated.
DeviceInterpolators DeviceLightPillarVS(DeviceVertex v) {
  DeviceInterpolators o;
  o.position = TargetPosition(mul(g_VertexRows, float4(v.position, 1.0)));
  o.uv = v.uv;
  const float3 flat = float3(v.position.x, 0.0, v.position.z);
  const float3 turned = float3(dot(flat, g_VertexRows[0].xyz), dot(flat, g_VertexRows[1].xyz), dot(flat, g_VertexRows[2].xyz));
  const float facing = dot(turned * rsqrt(dot(turned, turned)), float3(0.0, 0.0, -1.0));
  o.colour = saturate(float4(v.colour.rgb, v.colour.a * facing));
  return o;
}

float4 DeviceLightPillarPS(DeviceInterpolators i) : SV_Target0 {
  float4 texel = SampleTexture0(i.uv + g_PixelC0.xy);
  texel.a *= g_PixelC0.z;
  return Tested(texel * i.colour);
}

struct ShaftInterpolators {
  float4 position : SV_Position;
  float4 projected : TEXCOORD0;  // the light's texture coordinates before the divide, z the vertex's texcoord
};

// The volumetric light shafts: each slice lights the scene with the light's colour texture where the slice cuts it,
// brighter towards the far face.
ShaftInterpolators DeviceLightShaftVS(DeviceVertex v) {
  ShaftInterpolators o;
  const float4 position = float4(v.position, 1.0);
  o.position = TargetPosition(mul(g_VertexRows, position));
  o.projected = mul(g_VertexRowsC8, position);
  o.projected.z = v.uv.x;
  return o;
}

float4 DeviceLightShaftPS(ShaftInterpolators i) : SV_Target0 {
  const float2 uv = i.projected.xy * (1.0 / i.projected.w);
  const float3 texel = SampleTexture0(uv).rgb;
  return float4(texel * i.projected.z * g_PixelC0.rgb, 0.0);
}
