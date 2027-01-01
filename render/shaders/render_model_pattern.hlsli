// A pinata's pattern (docs/native_fabric_variants.md 4), for the entries of render_model.hlsl that draw a custom variant:
// the part picture, whose grey is a part's number, over one of the draw's colour textures, the palette that gives each part
// its colour, and the pictures of what else the parts do: the pinata's own face shows through, they glow, they are metal.

#ifndef RENDER_MODEL_PATTERN_HLSLI
#define RENDER_MODEL_PATTERN_HLSLI

#include "render_slot_select.hlsli"

// kPattern* bits (models/model_patterns.h): the replaced texture's addressing.
static const uint kPatternClampU = 1;
static const uint kPatternClampV = 2;

// models::PatternMode (models/pattern_look.h): how an extra picture is read.
static const uint kPatternModeMask = 1;
static const uint kPatternModeColour = 2;
static const uint kPatternModeFull = 3;

// What the chrome the metal reflects is brought up by, so its mean over all directions, 0.167 in its own colours, is a
// little over full light (docs/native_fabric_variants.md 4.4).
static const float kPatternChromeScale = 7.5;

// PatternConstants (models/model_patterns.h), row for row, at fragment uniform slot 1.
DETIP_UNIFORMS(PatternConstants, 1) {
  uint4 g_PatternTexture;      // x the part picture's slot, y the UV set, z its levels, w the kPattern* bits
  uint4 g_PatternMaps;         // x the features' slot, y their mode, z the slot of the maps, w the glow's mode and, 8 bits up, the metal's
  float4 g_PatternSize;        // xy the part picture's size in texels
  float4 g_PatternLook;        // x how far the pattern has come in, y how much of the model's own glow stays, z the glow, w the metal
  uint4 g_PatternColours[64];  // the colour of each of the 256 greys, four RGBA8 a row
};

// The colour of the part a texel is.
float3 PatternPartColour(float grey) {
  const uint part = uint(grey * 255.0 + 0.5);
  const uint colour = g_PatternColours[part >> 2][part & 3u];
  return float3(colour & 0xFFu, (colour >> 8) & 0xFFu, (colour >> 16) & 0xFFu) / 255.0;
}

// A UV brought into the picture, and a texel at most one off its edge: wrapped, or held to the edge.
float PatternInside(float uv, uint clamped) { return (g_PatternTexture.w & clamped) ? saturate(uv) : frac(uv); }

int PatternTexel(int texel, int size, uint clamped) {
  if (g_PatternTexture.w & clamped) {
    return clamp(texel, 0, size - 1);
  }
  return texel < 0 ? texel + size : texel >= size ? texel - size : texel;
}

int2 PatternTexel(int2 texel, int2 size) { return int2(PatternTexel(texel.x, size.x, kPatternClampU), PatternTexel(texel.y, size.y, kPatternClampV)); }

// The greys of four neighbouring texels, `low` the upper left and `high` the lower right.
float4 PatternGreys(Texture2D<float4> parts, int2 low, int2 high, int level) {
  return float4(parts.Load(int3(low, level)).x, parts.Load(int3(high.x, low.y, level)).x, parts.Load(int3(low.x, high.y, level)).x, parts.Load(int3(high, level)).x);
}

#define DETIP_OP_PATTERN_GREYS(t, s) PatternGreys(t, low, high, level)
float4 PatternSlotGreys(uint slot, int2 low, int2 high, int level) { DETIP_SLOT_SWITCH(slot, DETIP_OP_PATTERN_GREYS) }

// The pattern's colour at a UV. The part picture is never filtered, as a number between two parts' would be a third part:
// the four greys round the point are read and their colours blended instead, so the edges between parts are smooth.
// `blended` false reads the one texel the point is in (a fur's shells: up to 16 of them, whose edges do not show).
float3 PatternColour(float2 uv, bool blended) {
  const float2 dx = ddx(uv) * g_PatternSize.xy;
  const float2 dy = ddy(uv) * g_PatternSize.xy;
  const float texels = max(max(dot(dx, dx), dot(dy, dy)), 1.0);  // squared, a pixel's step over the picture
  const int level = min(int(0.5 * log2(texels) + 0.5), int(g_PatternTexture.z) - 1);
  const int2 size = max(int2(g_PatternSize.xy) >> level, 1);
  const float2 at = float2(PatternInside(uv.x, kPatternClampU), PatternInside(uv.y, kPatternClampV)) * float2(size);
  if (!blended) {
    return PatternPartColour(LoadSlot(g_PatternTexture.x, PatternTexel(int2(at), size), level).x);
  }
  const float2 first = floor(at - 0.5);
  const float2 share = at - 0.5 - first;
  const float4 greys = PatternSlotGreys(g_PatternTexture.x, PatternTexel(int2(first), size), PatternTexel(int2(first) + 1, size), level);
  const float3 top = lerp(PatternPartColour(greys.x), PatternPartColour(greys.y), share.x);
  const float3 bottom = lerp(PatternPartColour(greys.z), PatternPartColour(greys.w), share.x);
  return lerp(top, bottom, share.y);
}

// A part's colour shaded as the game shades its fur: `from` is the fur's own colour, `to` what the game makes of it (the
// root under its vertex colour, the tip), and the part's colour goes as much darker, or as far towards white.
float3 PatternShade(float3 colour, float3 from, float3 to) {
  const float3 luma = float3(0.299, 0.587, 0.114);
  const float a = dot(from, luma);
  const float b = dot(to, luma);
  return b >= a ? lerp(colour, 1.0, saturate((b - a) / max(1.0 - a, 1e-3))) : colour * (b / max(a, 1e-3));
}

// A part's colour with the pinata's own eyes and mouth over it, or the pattern's own; `own` the model's colour there.
float3 PatternFace(float3 part, float3 own, float2 uv) {
  if (g_PatternMaps.y == 0) {
    return part;
  }
  const float4 features = SampleSlot(g_PatternMaps.x, uv);
  return g_PatternMaps.y == kPatternModeColour ? lerp(part, features.rgb, features.a) : lerp(part, own, features.r);
}

// The pattern at the point being drawn, read once (ReadPattern) for the colour, the metal and the glow that follow it.
static float3 patternPart;  // the part's colour
static float4 patternMaps;  // rgb the glow, a the metal

void ReadPattern(float2 uv, bool blended) {
  patternPart = PatternColour(uv, blended);
  patternMaps = g_PatternMaps.w != 0 ? SampleSlot(g_PatternMaps.z, uv) : 0.0;
}

// What the pattern glows, in its part's colour or in the glow's own (whose alpha its picture has multiplied in).
float3 PatternGlow() {
  const uint mode = g_PatternMaps.w & 0xFFu;
  return mode == 0 ? 0.0 : (mode == kPatternModeColour ? patternMaps.rgb : patternPart * patternMaps.r) * g_PatternLook.z;
}

// How much of a metal the point is.
float PatternMetal() {
  const uint mode = g_PatternMaps.w >> 8;
  return mode == 0 ? 0.0 : g_PatternLook.w * (mode == kPatternModeFull ? 1.0 : patternMaps.a);
}

#endif
