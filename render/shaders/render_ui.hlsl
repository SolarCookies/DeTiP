// The user interface's shaders (ui/ui_draw.h), ported from the old game's native renderer (native_ui.hlsl), which
// ported each by hand from the game's own shaders (docs/re/ui.md section 5).
//
// Entry points, each the exact equivalent of one game shader:
//
//   UiPosVS              VS 0x820C97A8, XUI vertex mode 1 (position): shapes, strokes, rectangles, gradients
//   UiPosUvVS            VS 0x820C9A00, XUI vertex mode 2 (position and uv): images, nine grids, video
//   UiSolidPS            PS 0x820C9BD0, XUI PS 0: solid colour times the colour factor
//   UiTexturePS          PS 0x820C9CC0, XUI PS 1: texture times the colour factor
//   UiRadialPS           PS 0x820C9DD0, XUI PS 2: radial gradient ramp times the colour factor
//   UiVideo601PS         PS 0x8204C4A0, XuiVideo (movies up to 576 lines): BT.601 YCbCr planes to RGB
//   UiVideo709PS         PS 0x8204C6A0, XuiVideo (taller movies): BT.709
//   UiGlyphVS / UiGlyphPS  VS 0x820AC590 / PS 0x820AC7F8, the font cache glyphs (ui.md 7.4)
//   UiIconVS / UiIconPS    VS g_vsScreenIcon (vs.1.1) / PS g_psTexTimesColour, the button icons in text (ui.md 7.6)
//   UiPictureVS / UiIconPS a picture of our own placed as an XUI image, times the vertex colour
//
// Conventions.
//   * The constants are the game's registers as the game's code sets them for the draw: g_VS[n] is VS c(n), g_PS[n]
//     PS c(n), so these shaders read them where the game's shaders do.
//   * Pixel centres. The UI rasterises with Direct3D 9 pixel centres (PA_SU_VTX_CNTL PIX_CENTER clear, ui.md 2.1): a
//     vertex at x = 10 is the centre of pixel 10. Here that centre is at 10.5, so every position moves by half a
//     canvas pixel (g_Target.zw, in clip units) after the game's own arithmetic, which keeps the game's own half pixel
//     corrections (mode 1 and the font subtract 0.5) meaning what they mean on the Xbox 360.
//   * Clipping: XUI clips children to their parent's rect with up to four user clip planes in clip space (ui.md 3.3),
//     kept here as clip distances against the game's clip position.
//   * Textures: the game's s0, s1 and s2 at fragment slots 0, 1 and 2 (render_slots.hlsli), each with its border mode in
//     g_TextureBorders[k].x; the constants at uniform slot 0 of both stages.

#include "render_clip_planes.hlsli"
#include "render_slots.hlsli"

DETIP_TEXTURE(Texture2D<float4>, g_Texture0, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Texture1, 1);
DETIP_TEXTURE(Texture2D<float4>, g_Texture2, 2);

DETIP_UNIFORMS(UiConstants, 0) {
  float4 g_VS[12];          // VS c0..c11
  float4 g_PS[8];           // PS c0..c7
  float4 g_ClipPlanes[4];   // user clip planes 0..3 in clip space (PA_CL_UCP), unused ones (0, 0, 0, 1)
  float4 g_Target;          // x the horizontal scale on wide screens (1 at 16:9), y the anchor offset in clip x; zw half a guest pixel in clip units (1 / width, -1 / height)
  float4 g_AlphaTest;       // x reference (ALPHAREF / 255)
  uint4 g_Flags;            // x alpha function (RB_COLORCONTROL 0..2) when y is 1 (alpha test on)
  uint4 g_TextureBorders[3];  // x: the border mode of s0, s1, s2 (render_slots.hlsli, Bordered)
  float4 g_TargetY;         // x the vertical scale on displays narrower than 16:9 (1 at 16:9 and wider), y the anchor offset in clip y
};

struct UiVertex {
  float2 position : TEXCOORD0;
  float2 uv : TEXCOORD1;
  float2 extra : TEXCOORD2;  // the glyphs' background texture coordinate
  float4 colour : TEXCOORD3; // the icons' vertex colour (D3DCOLOR as R, G, B, A / 255)
};

struct UiInterpolators {
  float4 position : SV_Position;
  float4 uv : TEXCOORD0;        // o0
  float4 uv1 : TEXCOORD1;       // o1
  float4 colour : COLOR0;       // the glyph colour (VS c1)
  float4 clip : DETIP_CLIP_DISTANCES;
};

float4 Sample(uint slot, float2 uv) {
  float4 texel;
  switch (slot) {
    case 0: texel = DETIP_SAMPLE(g_Texture0, uv); break;
    case 1: texel = DETIP_SAMPLE(g_Texture1, uv); break;
    default: texel = DETIP_SAMPLE(g_Texture2, uv); break;
  }
  return Bordered(g_TextureBorders[slot].x, uv, texel);
}

// The game's clip position moved to target pixel centres, with the user clip distances; on a display wider than 16:9
// narrowed, on one narrower made shorter, so the 16:9 layout keeps its proportions, and moved to the edge its scene is
// anchored to (ui/ui_placement.h).
void Finish(float4 position, inout UiInterpolators o) {
  o.clip = float4(dot(g_ClipPlanes[0], position), dot(g_ClipPlanes[1], position), dot(g_ClipPlanes[2], position), dot(g_ClipPlanes[3], position));
  o.position = position + float4(g_Target.zw * position.w, 0.0, 0.0);
  o.position.x = o.position.x * g_Target.x + g_Target.y * o.position.w;
  o.position.y = o.position.y * g_TargetY.x + g_TargetY.y * o.position.w;
}

// The XUI vertex shaders' position: X, Y, W of the point through WorldViewProj (rows 0, 1 and 3; the z row is not
// read), in target pixels, then InvViewport (c4..c7) to clip space. `pixel` is the shader's own offset in pixels.
float4 XuiPosition(float2 p, float pixel) {
  const float x = dot(p, g_VS[0].xy) + pixel + g_VS[0].w;
  const float y = dot(p, g_VS[1].xy) + pixel + g_VS[1].w;
  const float w = dot(p, g_VS[3].xy) + g_VS[3].w;
  return float4(dot(float3(x, y, w), g_VS[4].xyw), dot(float3(x, y, w), g_VS[5].xyw), dot(float3(x, y, w), g_VS[6].xyw), dot(float3(x, y, w), g_VS[7].xyw));
}

// VS 0x820C97A8: mode 1 moves the point by half a pixel itself; the texture coordinate is the brush's
// LocalToTexTransform (c10, c11) of the point plus UVTrans (c9).
UiInterpolators UiPosVS(UiVertex v) {
  UiInterpolators o = (UiInterpolators)0;
  Finish(XuiPosition(v.position, -0.5), o);
  o.uv = float4(dot(v.position, g_VS[10].xy) + g_VS[10].w + g_VS[9].x, dot(v.position, g_VS[11].xy) + g_VS[11].w + g_VS[9].y, 0.0, 0.0);
  return o;
}

// VS 0x820C9A00: mode 2 takes the vertex uv; o1 is the uv minus ShadowOffset (c9), read by the glyph shadow shader.
UiInterpolators UiPosUvVS(UiVertex v) {
  UiInterpolators o = (UiInterpolators)0;
  Finish(XuiPosition(v.position, 0.0), o);
  o.uv = float4(v.uv, 0.0, 0.0);
  o.uv1 = float4(v.uv - g_VS[9].xy, 0.0, 0.0);
  return o;
}

// The fixed function alpha test, when the draw has it on.
void AlphaTest(float alpha) {
  if (g_Flags.y == 0) {
    return;
  }
  const float ref = g_AlphaTest.x;
  bool pass = true;
  switch (g_Flags.x) {
    case 0: pass = false; break;           // NEVER
    case 1: pass = alpha < ref; break;     // LESS
    case 2: pass = alpha == ref; break;    // EQUAL
    case 3: pass = alpha <= ref; break;    // LEQUAL
    case 4: pass = alpha > ref; break;     // GREATER
    case 5: pass = alpha != ref; break;    // NOTEQUAL
    case 6: pass = alpha >= ref; break;    // GEQUAL
    default: break;                        // ALWAYS
  }
  if (!pass) discard;
}

float4 Output(float4 colour) {
  AlphaTest(colour.a);
  return colour;
}

// PS 0: SolidColor (c0) times ColorFactor (c1).
float4 UiSolidPS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  return Output(g_PS[0] * g_PS[1]);
}

// PS 1: the texture times ColorFactor.
float4 UiTexturePS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  return Output(Sample(0, i.uv.xy) * g_PS[1]);
}

// drawPixelShaderDx9_TwoToneColourise (PS 0x82BF3EF0, the game's ps_2_0 source at 0x820FBDF8), for a texture drawn
// into a texture the game made (the pinata labels): the texture's red picks the first colour (c0) against the second
// (c1), its alpha masks them.
float4 UiTwoTonePS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  const float4 t = Sample(0, i.uv.xy);         // texld r0, t0, s0
  float4 colour = lerp(g_PS[1], g_PS[0], t.x);  // lrp r1, r0.x, c0, c1
  colour.a *= t.a;                              // mul r1.a, r1.a, r0.a
  return Output(colour);
}

// PS 2: the gradient ramp read at twice the distance from the brush centre (v = 0), times ColorFactor.
float4 UiRadialPS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  const float r = sqrt(abs(dot(i.uv.xy, i.uv.xy)));
  return Output(Sample(0, float2(r + r, 0.0)) * g_PS[1]);
}

// XuiVideo: studio range YCbCr planes (Y s0, U s1, V s2) to RGB, times ColorFactor (c0) with its alpha.
float4 VideoColour(float2 uv, float3 cr, float2 cb_cr_to_g, float cb) {
  const float y = Sample(0, uv).x - 0.0625;
  const float v = Sample(2, uv).x - 0.5;
  const float u = Sample(1, uv).x - 0.5;
  const float luma = y * 1.164382815361023;
  float3 rgb = float3(luma, luma + u * cb_cr_to_g.x, luma);
  rgb += float3(v * cr.x, v * cr.y, u * cb);
  return Output(float4(rgb * g_PS[0].rgb, g_PS[0].a));
}

// PS 0x8204C4A0 (BT.601): R = 1.164 Y' + 1.596 V', G = 1.164 Y' - 0.393 U' - 0.813 V', B = 1.164 Y' + 2.016 U'.
float4 UiVideo601PS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  return VideoColour(i.uv.xy, float3(1.5960273742675781, -0.8133906126022339, 0.0), float2(-0.3933164179325104, 0.0), 2.016238212585449);
}

// PS 0x8204C6A0 (BT.709): R = 1.164 Y' + 1.793 V', G = 1.164 Y' - 0.213 U' - 0.533 V', B = 1.164 Y' + 2.112 U'
// (the shader's own literals).
float4 UiVideo709PS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  return VideoColour(i.uv.xy, float3(1.7926523685455322, -0.5330039262771606, 0.0), float2(-0.21323828399181366, 0.0), 2.1124179363250732);
}

// VS 0x820AC590: the glyph quad through Transform (c3, c4, c6: a 2D affine in target pixels), then to clip space by
// PosScale (c0 = 2 / target size) with the half pixel; uv and background uv scaled by TexScale (c2); colour c1.
UiInterpolators UiGlyphVS(UiVertex v) {
  UiInterpolators o = (UiInterpolators)0;
  const float px = v.position.x * g_VS[3].x + v.position.y * g_VS[4].x + g_VS[6].x;
  const float py = v.position.x * g_VS[3].y + v.position.y * g_VS[4].y + g_VS[6].y;
  Finish(float4((px - 0.5) * g_VS[0].x - 1.0, 1.0 - (py - 0.5) * g_VS[0].y, 0.0, 1.0), o);
  o.uv = float4(v.uv * g_VS[2].xy, 0.0, 0.0);
  o.uv1 = float4(v.extra * g_VS[2].zw, 0.0, 0.0);
  o.colour = g_VS[1];
  return o;
}

// g_vsScreenIcon: the point through c0..c3 (m4x4), then onto the 1280 x 720 canvas by c5 = (1/640, 640, 1/360, 360)
// with c6 = (y offset, screenRatio) for the 4:3 squeeze; z and w as transformed (x and y are not divided by w).
UiInterpolators UiIconVS(UiVertex v) {
  UiInterpolators o = (UiInterpolators)0;
  const float4 p = float4(v.position, 0.0, 1.0);
  const float4 r = float4(dot(p, g_VS[0]), dot(p, g_VS[1]), dot(p, g_VS[2]), dot(p, g_VS[3]));
  const float x = (r.x - g_VS[5].y) * g_VS[5].x;
  const float y = (r.y - g_VS[5].w) * -g_VS[5].z * g_VS[6].y + g_VS[6].x;
  Finish(float4(x, y, r.z, r.w), o);
  o.uv = float4(v.uv, 0.0, 0.0);
  o.colour = v.colour;
  return o;
}

// A picture of our own in the UI pass: placed as XUI places an image (mode 2, through WorldViewProj and InvViewport),
// coloured by the vertex colour; drawn with UiIconPS.
UiInterpolators UiPictureVS(UiVertex v) {
  UiInterpolators o = (UiInterpolators)0;
  Finish(XuiPosition(v.position, 0.0), o);
  o.uv = float4(v.uv, 0.0, 0.0);
  o.colour = v.colour;
  return o;
}

// g_psTexTimesColour: the icon texture times the vertex colour.
float4 UiIconPS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  return Output(Sample(0, i.uv.xy) * i.colour);
}

// PS 0x820AC7F8: the glyph coverage from its cache channel (ChannelSelector c0), filtered by the 3 x 3 Kernel (c2, c3,
// c4: one register per column u - d, u, u + d, components x, y, z for v - d, v, v + d; d = 2 * TexInfo.x), the colour
// mixed toward the background texture by TexInfo.y, then the outline (TexInfo.z) or drop shadow (TexInfo.w) from
// DropShadow (c5) where a neighbour covers more than the centre. The output alpha is not saturated.
float GlyphTap(float2 uv) { return dot(Sample(0, uv), g_PS[0]); }

float4 UiGlyphPS(UiInterpolators i) : SV_Target0 {
  DETIP_CLIP_TO_PLANES(i.clip);
  const float d = g_PS[1].x + g_PS[1].x;
  const float2 uv = i.uv.xy;
  float taps[3][3];  // [column u - d, u, u + d][row v - d, v, v + d]
  [unroll] for (int c = 0; c < 3; ++c) {
    [unroll] for (int r = 0; r < 3; ++r) {
      taps[c][r] = GlyphTap(uv + float2(c - 1, r - 1) * d);
    }
  }
  const float3 kernel[3] = {g_PS[2].xyz, g_PS[3].xyz, g_PS[4].xyz};
  float weighted = 0.0;
  float total = 0.0;
  [unroll] for (int k = 0; k < 3; ++k) {
    weighted += dot(float3(taps[k][0], taps[k][1], taps[k][2]), kernel[k]);
    total += dot(kernel[k], 1.0);
  }
  float coverage = weighted * (1.0 / total);  // r2.z
  const float filtered = saturate(coverage);  // r2.x
  const float centre = taps[1][1];

  float3 colour = (Sample(1, i.uv1.xy).rgb - i.colour.rgb) * g_PS[1].y + i.colour.rgb;
  float edge = -1.0;
  if (g_PS[1].z > 9.99999975e-05) {
    edge = taps[0][0];  // the outline reads the (u - d, v - d) neighbour
  } else if (g_PS[1].w > 9.99999975e-05) {
    edge = max(max(max(taps[1][0], taps[0][0]), max(taps[2][0], taps[0][1])), max(max(taps[2][1], taps[0][2]), max(taps[1][2], taps[2][2])));
  }
  if (edge > centre) {
    coverage = edge * g_PS[5].w + filtered;
    colour = filtered * colour + (1.0 - filtered) * g_PS[5].rgb;
  }
  return Output(float4(colour, coverage * i.colour.a));
}
