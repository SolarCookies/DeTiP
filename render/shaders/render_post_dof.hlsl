// Ported from the old game's native renderer (native_post_dof.hlsl): the game's passes between the end of the 3D scene and the exposure: light volumes, depth of field,
// fog and darkness, the plain copy and the screen blur blend. Ported by hand from the assembled shaders
// (docs/re/post.md sections 4 and 6.2; the sources are kept in data/post_shaders; per shader notes in
// docs/re/post_shaders.md).
//
// Entry points:
//
//   NativeDofScreenVS            one triangle over the target, uv = pixel / size with (0, 0) at the top left, and the
//                                second uv set of drawScreenTriangleTwoUv (the haze noise coordinates, g_HazeNoise).
//                                Used by every pass below except the light volumes.
//   NativeLightVolumeVS          one light's screen rect (drawScreenRect), 6 vertices as a triangle list, from
//                                g_ScreenRect and g_ScreenSize. One draw per light.
//   NativeLightVolumePS          PS 0x82BF4090: per light falloff into R (blend ONE, ONE)
//   NativeDofDownsamplePS        PS 0x82BF4110: the far field weighted 4 tap downsample (H1, half size target)
//   NativeDofDownsampleHazePS    PS 0x82BF4120: the same after a horizontal noise shift (haze strength > 0)
//   NativeDofCompositePS         PS 0x82BF40F0: DOF blend, fog, horizon fog band, darkness tint and light pools
//   NativeDofCopyPS              PS 0x82BF3E50: oC0 = s0
//   NativeScreenBlurBlendPS      PS 0x82BF3EE0: s0 * c0.x + s1 * c0.y
//
// Conventions:
//   * Textures sit at the game's sampler slots: sN of the pass being drawn is fragment slot N (render_slots.hlsli), so
//     each pass binds its textures where the game did (see each entry). Its border mode is g_Samplers[N / 2].x for even
//     N, .z for odd N.
//   * Depth textures hold the game's reversed depth: 1 at the near plane, 0 at the far plane.
//   * Texel offsets of the game's fetches (OffsetX, OffsetY) are offsets in texels of the fetched texture.
//   * Xenos arithmetic is kept where it can change a result: rcpc (reciprocal clamped to the largest float) and the
//     rule that zero times anything, infinity included, is zero (XenosMul).
//   * Every pass draws with Z off, blend off, cull none, except the light volumes (blend ONE, ONE).

#define DETIP_SLOT_COUNT 8
#include "render_slot_select.hlsli"
#include "render_gbuffer.hlsli"
#include "render_light_cone.hlsli"

static const float kFloatMax = 3.402823466e+38;

// The game's constant registers, by pass. One instance per draw: the light fields change per light, the textures per
// pass; the rest can be filled once per frame. Values from docs/re/post.md (n, f near and far plane, p0..p3 the DOF
// parameters, W x H the game's screen).
DETIP_UNIFORMS(DofConstants, 0) {
  uint4 g_Samplers[4];            // the game's s0..s7 for this pass, (border mode, unused) pairs

  // Light volumes (post.md 4.1).
  float4 g_ScreenSize;            // native, light VS: (W, H, 0, 0), the game's screen in pixels
  float4 g_ScreenRect;            // native, light VS: the light's rect (min x, min y, max x, max y) in game pixels
  float4 g_LightDepth;            // light PS c2: (f*n, (f-n)/(f*n), 1/f, 1 - n/f); only y, z read
  float4 g_LightRayBias;          // light PS c8: (-1, -1, 0, 0)
  float4 g_LightRay;              // light PS c9: (tanY*aspect, -tanY, 1, 2)
  float4 g_LightViewToWorld[3];   // light PS c12..c14: rows of transpose(inverse(V))
  float4 g_LightFalloff;          // light PS c4, per light: (-1/(outer-inner), outer/(outer-inner)); outer r, inner r/2
  float4 g_LightCentre;           // light PS c25, per light: (world position, 0)

  // DOF downsample (post.md 4.2) and composite (4.3).
  float4 g_DofDepth;              // downsample and composite PS c2: (f, f-n, n, 1 - n/f)
  float4 g_DofFarRange;           // downsample PS c4: (p0 - n, 1/(p2 - p0), p3 - n, 1/(p1 - p3)); only z, w read
  float4 g_HazeStrength;          // haze downsample PS c5: (g_hazeStrength, 0, 0, 0)
  float4 g_HazeNoise;             // native, screen VS: (oU, oV, sU, sV), g_hazeNoiseOffsetU/V and g_hazeNoiseScaleU/V
  float4 g_FogColour;             // composite PS c1: (fogCol.rgb, fogOpacity)
  float4 g_FogRange;              // composite PS c3: (1/(f-n), 1/(fogFar-fogNear), fogNear/(fogFar-fogNear), f*n)
  float4 g_DofBlend;              // composite PS c4: (1/(p1-p3), p3/(p1-p3), 0, 0.7); only x, y read
  float4 g_DarknessTint;          // composite PS c5: (R*S/255, G*S/255, B*S/255, 1/3)
  float4 g_Darkness;              // composite PS c6: (A, 0, 0, A*N), darkness amount and light pool boost; native: y Moonlit Nights, z Sky and Fog
  float4 g_FogRayBias;            // composite PS c8: (0, 0, 0, 0)
  float4 g_FogRay;                // composite PS c9: (tanY*aspect, tanY, 1, 2)
  float4 g_FogViewToWorld[3];     // composite PS c10..c12: rows of transpose(rotationY(T*0.008) * inverse(V))
  float4 g_FogCamera;             // composite PS c14: (camPos, 1.5); only w read
  float4 g_CubeFog;               // composite PS c15: (cubeFog, 0, 0, 0); native: yzw Sky and Fog's sky hue (g_Darkness.z its strength)

  // Screen blur (post.md 6.2).
  float4 g_BlurBlend;             // blur blend PS c0: (strength * a, 1 - a, 1, 1)

  uint4 g_LightCone;              // native, light PS, per light: (the cone it shines in, render_light_cone.hlsli; 0, 0, 0)
};

struct DofInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 uv1 : TEXCOORD1;
};

// Xenos helpers.

float RcpClamped(float x) { return clamp(1.0 / x, -kFloatMax, kFloatMax); }
float4 RcpClamped(float4 x) { return float4(RcpClamped(x.x), RcpClamped(x.y), RcpClamped(x.z), RcpClamped(x.w)); }
float XenosMul(float a, float b) { return (a == 0.0 || b == 0.0) ? 0.0 : a * b; }

// Access by game sampler slot.

uint Border(uint n) {
  const uint4 pair = g_Samplers[n >> 1];
  return (n & 1) ? pair.z : pair.x;
}

float4 Fetch(uint n, float2 uv) {
  return Bordered(Border(n), uv, SampleSlot(n, uv));
}

float4 FetchOffset(uint n, float2 uv, int2 offset) {
  return Bordered(Border(n), uv, SampleSlotOffset(n, uv, offset));
}

// A point fetch whose position falls exactly on a texel edge (the DOF downsample's depth taps: a half size pixel centre
// plus or minus one source texel). Sampling there with a point sampler picks either neighbour depending on rounding,
// so the position is snapped to 1/256 of a texel (the sub texel precision of a texture unit) before taking the texel
// it falls in, and clamped to the edge. The sampler of the slot is not used.
float4 FetchPointOffset(uint n, float2 uv, float2 offset) {
  const float2 size = SlotSize(n);
  const float2 position = round((uv * size + offset) * 256.0) / 256.0;
  const int2 texel = clamp(int2(floor(position)), int2(0, 0), int2(size) - 1);
  return LoadSlot(n, texel, 0);
}

// Vertex shaders.

DofInterpolators NativeDofScreenVS(uint id : SV_VertexID) {
  // (0, 0), (2w, 0), (0, 2h) in pixels: clip (-1, 1), (3, 1), (-1, -3); uv (0, 0), (2, 0), (0, 2).
  const float2 uv = float2((id << 1) & 2, id & 2);
  DofInterpolators o;
  o.position = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
  o.uv = uv;
  // drawScreenTriangleTwoUv's second set: (oU, oV), (oU + 2 sU, oV), (oU, oV + sV + 2) at the three corners. The v
  // term really is sV + 2, not 2 sV (a slip in the game, kept). Linear over the triangle, so per pixel:
  // uv1 = (oU + sU * u, oV + (sV + 2) / 2 * v) with (u, v) = pixel centre / target size.
  o.uv1 = float2(g_HazeNoise.x + g_HazeNoise.z * uv.x, g_HazeNoise.y + (g_HazeNoise.w + 2.0) * 0.5 * uv.y);
  return o;
}

DofInterpolators NativeLightVolumeVS(uint id : SV_VertexID) {
  // drawScreenRect(min, max, front = 1, su = 1, sv = 1): a quad over the rect in game pixels, uv = position / (W, H),
  // at z = +100, which the game's ortho matrix maps to depth 0. Two triangles: corners 0 1 2, 2 1 3.
  static const uint kCorners[6] = {0, 1, 2, 2, 1, 3};
  const uint corner = kCorners[id];
  const float2 pixel = float2((corner & 1) ? g_ScreenRect.z : g_ScreenRect.x, (corner & 2) ? g_ScreenRect.w : g_ScreenRect.y);
  const float2 uv = pixel / g_ScreenSize.xy;
  DofInterpolators o;
  o.position = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
  o.uv = uv;
  o.uv1 = float2(0.0, 0.0);
  return o;
}

// PS 0x82BF4090, light volumes. s0 g_sceneDepthTex, reversed depth, point sampled (the game leaves it at wrap / wrap;
// the rect stays inside the screen). Out: the falloff in R, added (ONE, ONE) into a target cleared to 0 and clamped by
// its 8 bit format. The game's s1 is the depth of its second MSAA sample, whose falloff goes to G; the targets here hold
// one sample.

float LightFalloff(float2 ray, float depth) {
  const float z = RcpClamped(depth * g_LightDepth.y + g_LightDepth.z);  // view distance from the reversed depth
  const float4 view = float4(ray * z, -z, 1.0);
  const float3 world = float3(dot(view, g_LightViewToWorld[0]), dot(view, g_LightViewToWorld[1]), dot(view, g_LightViewToWorld[2]));
  const float3 delta = world - g_LightCentre.xyz;
  const float falloff = saturate(sqrt(dot(delta, delta)) * g_LightFalloff.x + g_LightFalloff.y);
  return g_LightCone.x == 0 ? falloff : falloff * LightCone(g_LightCone.x, normalize(delta));  // native: a mod's spot light
}

float4 NativeLightVolumePS(DofInterpolators i) : SV_Target0 {
  const float depth = Fetch(0, i.uv).x;  // reversed depth, g_sceneDepthTex
  const float2 ray = (i.uv * g_LightRay.w + g_LightRayBias.xy) * g_LightRay.xy;
  return float4(LightFalloff(ray, depth).xx, 1.0, 1.0);
}

// Native: the improved lighting's glow (docs/native_deferred.md 11.9, post/dof_work_frame.cpp). One improved light as a
// pool of the game's shape, softened (its falloff squared), in its own colour, which the falloff's z and w and the
// centre's w carry; added (ONE, ONE) into a target cleared to 0 that the composite reads at slot 7.
//
// A glowing model's light (g_LightRayBias.z 1) takes its hue from its own pixels, read at 13 points round where the
// model shows (g_ScreenSize.zw) within g_LightRayBias.w, at the light's own brightness: s1 the G-buffer's emissive
// (texture times the vertex factors, which the CPU does not know) where it has one; else the light's own colour. A
// pinata's light (g_LightRayBias.z -1) keeps its own colour and tints what it lights (docs/native_deferred.md 11.16).

// A white or pale glow is a flame's (a jack o lantern's carved face, whose emissive is a plain white texture tinted pale
// by its vertices; a candle): at night it glows warm, a candle's orange at the same brightness; a coloured glow (a bulb,
// lava, a coloured pattern) keeps its colour (docs/native_deferred.md 11.13).
float3 Candle(float3 e) {
  const float peak = max(max(e.r, e.g), e.b);
  const float least = min(min(e.r, e.g), e.b);
  const float saturation = (peak - least) / max(peak, 1e-4);
  return lerp(float3(1.0, 0.55, 0.2) * peak, e, saturate((saturation - 0.45) * 6.0));
}

// Whether a G-buffer pixel (s5, its normal's w the flags) has a flag of render_gbuffer.hlsli.
bool PixelFlag(float2 uv, uint flag) { return (uint(Fetch(5, uv).w + 0.5) & flag) != 0; }

float3 GlowingColour() {
  static const float2 kPoints[13] = {float2(0.0, 0.0), float2(0.5, 0.0), float2(-0.5, 0.0), float2(0.0, 0.5), float2(0.0, -0.5), float2(1.0, 0.0), float2(-1.0, 0.0), float2(0.0, 1.0), float2(0.0, -1.0), float2(0.7, 0.7), float2(-0.7, 0.7), float2(0.7, -0.7), float2(-0.7, -0.7)};
  const float2 radius = g_LightRayBias.w * float2(1.0, g_ScreenSize.x / g_ScreenSize.y);
  float3 sum = 0.0;
  float glowing = 0.0;
  [unroll] for (uint k = 0; k < 13; ++k) {
    const float2 at = g_ScreenSize.zw + kPoints[k] * radius;
    const float3 e = Fetch(1, at).rgb;
    const float bright = max(max(e.r, e.g), e.b);
    if (bright > 0.02 && !PixelFlag(at, kGBufferSelfLit)) {
      sum += e / bright;
      glowing += 1.0;
    }
  }
  const float3 own = float3(g_LightFalloff.z, g_LightFalloff.w, g_LightCentre.w);
  if (glowing == 0.0) {
    return own;
  }
  const float3 colour = Candle(sum / glowing);
  return colour / max(max(colour.r, colour.g), max(colour.b, 1e-4)) * max(max(own.r, own.g), own.b);
}

// The light lights the surface's own colour, s2 the G-buffer's base (black where nothing filled it: the sky, so it takes
// no light), brought up so a dark surface still shows its colour and held under 0.75 so a pale one (a rock) never goes
// white. g_LightRayBias.z 2: no pool but the whole screen's glowing pixels, the G-buffer's emissive (s1) kept bright
// through the night (Moonlit Nights: the lava, the signs, a pinata's glowing pattern), at g_LightFalloff.z's strength.
static const float kTintKeepsSurface = 0.3;  // how much of the surface's own colour a tinting light keeps
static const float kTintLeast = 0.35;        // the least brightness a tinting light finds, so the dark lawn shows it

// A glowing pixel as the night keeps it: only the bright glowing parts (bulbs, lava, a glowing pattern), not a whole sign's
// faint emissive, nor a character's self lighting (a sour pinata's, a ruffian's). A pinata's pattern is no flame: it keeps
// its own colour, and a wild one's its grey.
float3 KeptGlow(float2 uv) {
  if (PixelFlag(uv, kGBufferSelfLit)) {
    return 0.0;
  }
  const float3 emissive = Fetch(1, uv).rgb;
  const float3 e = PixelFlag(uv, kGBufferPinata) ? emissive : Candle(emissive);
  const float bright = saturate((max(max(e.r, e.g), e.b) - 0.3) * 2.5);
  return min(e * bright * g_LightFalloff.z, 1.0);
}

// What a pixel shows of a pool: its surface's colour by how near the light it is.
float3 PoolOn(float2 uv) {
  const float depth0 = Fetch(0, uv).x;  // reversed depth, g_sceneDepthTex
  const float2 ray = (uv * g_LightRay.w + g_LightRayBias.xy) * g_LightRay.xy;
  const float falloff = LightFalloff(ray, depth0);
  float3 base = Fetch(2, uv).rgb;
  // A surface drawn forward over the fills (fur shells, the race's grass, water containers: nearer than the fills' depth, s3,
  // bound when g_HazeStrength.y is set) takes the light in its own colour, the scene's colour before the transparent pass
  // (s4), not the G-buffer's base under it.
  // Only a surface well in front of the fills' (a water container, the race's grass, a pinata's fur against what is behind it):
  // grass and fur shells just over the surface they grow on keep that surface's colour.
  if (g_HazeStrength.y > 0.5) {
    const float fill = Fetch(3, uv).x;
    const float near = RcpClamped((1.0 - depth0) * -g_DofDepth.y + g_DofDepth.x) * g_FogRange.w;
    const float far = RcpClamped((1.0 - fill) * -g_DofDepth.y + g_DofDepth.x) * g_FogRange.w;
    if (far - near > 6.0) {
      base = Fetch(4, uv).rgb;
    }
  }
  float3 surface = min(sqrt(max(base, 0.0)) * 0.9, 0.75);
  // A light that tints (g_LightRayBias.z -1: a glowing pinata's) lights mostly the surface's brightness, brought up from
  // kTintLeast, so its colour shows on what it lights (the Sherbat's blue on the dark green lawn) instead of the surface's
  // own colour lit a little.
  // It leaves the pinatas alone, so its own pattern keeps its contrast instead of washing out in its own light.
  if (g_LightRayBias.z < -0.5) {
    if (PixelFlag(uv, kGBufferPinata)) {
      return 0.0;
    }
    const float bright = kTintLeast + (1.0 - kTintLeast) * dot(surface, float3(0.299, 0.587, 0.114));
    surface = lerp(bright.xxx, surface, kTintKeepsSurface);
  }
  return surface * (falloff * falloff);
}

// The target is half the picture's size each way, so the middle of its pixel is the corner where four of the picture's
// pixels meet. Read there, a point sample takes one of the four by its rounding, which over a faded fence's checker of
// fence and ground pixels drew stripes (docs/native_deferred.md 11.25): each of the four is lit, and their mean kept.
float4 NativeImprovedGlowPS(DofInterpolators i) : SV_Target0 {
  static const float2 kFour[4] = {float2(-0.5, -0.5), float2(0.5, -0.5), float2(-0.5, 0.5), float2(0.5, 0.5)};
  const float2 pixel = 1.0 / SlotSize(0);
  const bool whole_screen = g_LightRayBias.z > 1.5;
  float3 sum = 0.0;
  [unroll] for (uint k = 0; k < 4; ++k) {
    const float2 at = i.uv + kFour[k] * pixel;
    sum += whole_screen ? KeptGlow(at) : PoolOn(at);
  }
  float3 colour = 1.0;
  if (!whole_screen) {
    colour = g_LightRayBias.z > 0.5 ? GlowingColour() : float3(g_LightFalloff.z, g_LightFalloff.w, g_LightCentre.w);
  }
  return float4(colour * sum * 0.25, 1.0);
}

// PS 0x82BF4110 and 0x82BF4120, DOF downsample into a W/2 x H/2 target. s0 g_sceneColorTex (sample 0), fetched
// linear (the PS overrides the filter: bind a linear clamp sampler); s1 g_sceneDepthTex, reversed depth, point (the
// slot's sampler is unused); s2 g_fogNoiseTex (haze only, two signed channels in -1..1, min point, mag linear,
// wrap / wrap). Four taps one source texel diagonally off the pixel centre, each weighted by how far beyond p3 its
// depth lies; nearer pixels do not bleed into the blur.

float4 DofDownsample(float2 uv) {
  static const int2 kTaps[4] = {int2(-1, -1), int2(-1, 1), int2(1, -1), int2(1, 1)};
  float3 colour[4];
  float4 depth;  // reversed depth, g_sceneDepthTex
  [unroll] for (uint k = 0; k < 4; ++k) {
    colour[k] = FetchOffset(0, uv, kTaps[k]).rgb;
    depth[k] = FetchPointOffset(1, uv, float2(kTaps[k])).x;
  }
  // View distance: n / (1 - (1 - d)(1 - n/f)).
  const float4 z = RcpClamped((1.0 - depth) * -g_DofDepth.w + 1.0) * g_DofDepth.z;
  const float4 weight = saturate((z - g_DofFarRange.z) * g_DofFarRange.w);
  const float inverse = RcpClamped(dot(weight, 1.0));  // all weights 0: 0 * the largest float stays 0
  float3 sum = colour[0] * weight.x;
  sum = colour[1] * weight.y + sum;
  sum = colour[2] * weight.z + sum;
  sum = colour[3] * weight.w + sum;
  return float4(sum * inverse, 1.0);
}

float4 NativeDofDownsamplePS(DofInterpolators i) : SV_Target0 { return DofDownsample(i.uv); }

float4 NativeDofDownsampleHazePS(DofInterpolators i) : SV_Target0 {
  // The noise shifts the taps; c5 = (strength, 0, 0, 0), so only horizontally.
  const float2 noise = Fetch(2, i.uv1).xy;
  return DofDownsample(noise * g_HazeStrength.xy + i.uv);
}

// PS 0x82BF40F0, DOF, fog and darkness composite at W x H.
//   s0 g_sceneColorTex           colour, point
//   s2 g_sceneDepthTex           reversed depth, point
//   s4 g_downsampleTex[0]        the H1 downsample, linear (the PS overrides the filter: bind a linear clamp sampler)
//   s5 g_fogTurbulenceTex        fog wisps, linear, wrap in u, clamp in v
//   s6 g_screenMaskTex           the light volumes, R, point
// The game runs the body once for each of its two MSAA samples (s1 and s3 the second sample's colour and depth, G of s6
// its light volumes) and averages the two. The targets here hold one sample, so both would come out the same: the body
// runs once.

// The Xenos cube instruction: (tc, sc, 2 * major axis, face), faces +X 0, -X 1, +Y 2, -Y 3, +Z 4, -Z 5, Z winning
// ties over Y over X.
float4 XenosCube(float3 v) {
  const float3 a = abs(v);
  if (a.z >= a.x && a.z >= a.y) {
    return float4(-v.y, v.z < 0.0 ? -v.x : v.x, 2.0 * v.z, v.z < 0.0 ? 5.0 : 4.0);
  }
  if (a.y >= a.x) {
    return float4(v.y < 0.0 ? -v.z : v.z, v.x, 2.0 * v.y, v.y < 0.0 ? 3.0 : 2.0);
  }
  return float4(-v.y, v.x < 0.0 ? v.z : -v.z, 2.0 * v.x, v.x < 0.0 ? 1.0 : 0.0);
}

// One sample's geometry: the view distance from its depth and its rotated world space position (dir).
struct FogRay {
  float z;
  float3 dir;
};

FogRay MakeFogRay(float2 ndc, float depth) {
  FogRay r;
  r.z = RcpClamped((1.0 - depth) * -g_DofDepth.y + g_DofDepth.x) * g_FogRange.w;  // f*n / (f - (1 - d)(f - n))
  const float4 view = float4(ndc * r.z * g_FogRay.xy, -r.z, 1.0);
  r.dir = float3(dot(view, g_FogViewToWorld[0]), dot(view, g_FogViewToWorld[1]), dot(view, g_FogViewToWorld[2]));
  return r;
}

// The horizon band of the turbulence on the cube face dir points at: band * turbulence, 0 on face 2 (+Y). The face
// test is the caller's.
float FogBand(float3 dir, bool top) {
  const float4 cube = XenosCube(dir);
  const float scale = 1.0 / abs(cube.z);  // rcp, not clamped
  const float t = XenosMul(cube.x, scale) + g_FogCamera.w;  // face coordinates in 1..2
  const float s = XenosMul(cube.y, scale) + g_FogCamera.w;
  const float v = t * 7.0 - 9.65;
  const float band = saturate(v);
  const float turbulence = Fetch(5, float2(s * 2.0, v)).x;  // fetched unconditionally, the game predicates it
  return (top ? 0.0 : turbulence) * band;
}

// How far a pixel keeps its colour in the night's darkness: a mod's coat of metal leaves it in the scene's alpha, in fifteenths
// above 224 of 255 (models/model_coats.h kHeldAlpha). Only for a frame that has one (render_post_held.hlsl).
#if defined(DETIP_HELD_COLOURS)
float HeldColour(float alpha) {
  const float steps = round(alpha * 255.0) - 224.0;
  return steps >= 1.0 && steps <= 15.0 ? steps / 15.0 : 0.0;
}
#endif

float3 FogSample(float4 colour, float3 blur, float z, float band, float distance, bool up, float lightVolume, float3 glow) {
  // DOF: toward the blur by sat((z - p3)/(p1 - p3)), at most 0.7 (g_DofBlend.w; 0 with the Depth of Field option off).
  const float dof = min(saturate(z * g_DofBlend.x - g_DofBlend.y), g_DofBlend.w);
  float3 c = (blur - colour.rgb) * dof + colour.rgb;
  // Fog opacity: the band scaled by the cube fog height factor, at most 0.5, faded in with distance, over the base.
  float opacity = min(band * g_CubeFog.x, 0.5);
  opacity = saturate(opacity * distance + g_FogColour.w);
  opacity = up ? g_FogColour.w : opacity;
  const float fog = saturate(saturate(z * g_FogRange.y - g_FogRange.z) * opacity);
  // Native: Sky and Fog (docs/native_deferred.md 11.14): the fog takes the sky's light's hue at its own brightness.
  float3 fog_colour = g_FogColour.rgb;
  if (g_Darkness.z > 0.0) {
    const float luminance = dot(fog_colour, float3(0.299, 0.587, 0.114));
    // The hue a little richer than the sky's light, which is near white, so the tint reads.
    const float3 hue = lerp(1.0, g_CubeFog.yzw, 1.8);
    fog_colour = lerp(fog_colour, max(hue, 0.0) * luminance, saturate(0.7 * g_Darkness.z));
  }
  c = (fog_colour - c) * fog + c;
  // Darkness: toward the grey times the tint by A, undone inside the light pools, masked by the scene alpha.
  const float grey = dot(c, g_DarknessTint.www);
  float3 tint = g_Darkness.x * (grey * g_DarknessTint.rgb - c) + c;
  // Native: Moonlit Nights (docs/native_deferred.md 11.10, g_Darkness.y its strength). The night as a cool moon lights
  // it instead of the grey tint: the scene keeps its own shading and shadows, darker and bluer and a little less
  // saturated as the game's darkness grows, so the night stays readable and the lights below show in their colours.
  // Dusk and dawn keep the game's own warm look: the moon takes over only as the night deepens (its darkness from 0.35
  // to 0.9), blending from the game's tinted picture to the moonlit one.
  const float moon = g_Darkness.y;
  const float night = smoothstep(0.35, 0.9, g_Darkness.x) * step(1e-4, moon);
  if (moon > 0.0) {
    const float level = lerp(0.55, 0.25, saturate((moon - 0.5) * 2.0));
    const float3 moonlight = float3(0.36, 0.52, 1.0);
    const float3 muted = lerp(c, dot(c, float3(0.299, 0.587, 0.114)), 0.5);
    tint = lerp(tint, muted * level * moonlight + float3(0.0, 0.004, 0.012), night);
  }
#if defined(DETIP_HELD_COLOURS)
  // Native: a coat that keeps its colour is as dark as the night makes it, but in its own hue. No light is added to it.
  const float held = HeldColour(colour.a);
  if (held > 0.0) {
    const float3 luma = float3(0.299, 0.587, 0.114);
    tint = lerp(tint, c * (dot(tint, luma) / max(dot(c, luma), 1e-3)), held);
    colour.a = 1.0;
  }
#endif
  const float3 lit = (c - tint) * lightVolume + tint;
  // Native: under Moonlit Nights the scene alpha's mask is taken as solid wherever a surface drew (alpha from 0.25 up).
  // Alpha tested and alpha to mask draws (grass, leaves) write their texture's alpha, below 1 along a cut out's outline,
  // and the game's mild grey tint hides that; the moon's far deeper darkness would leave those outlines at day brightness,
  // a bright fringe round every blade and leaf (docs/native_deferred.md 11.17). Alpha 0 still escapes the night.
  const float mask = moon > 0.0 ? lerp(colour.a, saturate(colour.a * 4.0), night) : colour.a;
  c = (lit - c) * mask + c;
  c *= lightVolume * g_Darkness.w + 1.0;
  // Native: the improved lighting's glow (slot 7, black without it), after the darkness so the night keeps its look and
  // the lights show in their own colour: the glow pass already lit each surface's own colour (its G-buffer base) by the
  // light, so this adds it as much as the night is dark, screened in and held under 0.85 so it never washes to white.
  // Many overlapping glows roll off (g / (1 + g)) so they add up to a soft light, never a flood.
  const float3 soft = glow / (1.0 + max(max(glow.r, glow.g), glow.b));
  const float3 shown = min(soft * (moon > 0.0 ? night * 0.9 : g_Darkness.x), 0.5);
  return c + shown * (1.0 - saturate(c)) * (1.0 - 0.15 * dot(saturate(c), float3(0.299, 0.587, 0.114)));
}

float4 NativeDofCompositePS(DofInterpolators i) : SV_Target0 {
  const float4 colour = Fetch(0, i.uv);
  const float depth = Fetch(2, i.uv).x;  // reversed depth, g_sceneDepthTex
  const float3 blur = Fetch(4, i.uv).rgb;
  const float lightVolume = Fetch(6, i.uv).x;
  const float3 glow = Fetch(7, i.uv).rgb;  // native: the improved lighting's glow, black without it

  float2 ndc = i.uv * g_FogRay.w - g_FogRay.z;
  ndc.y = -ndc.y;
  ndc += g_FogRayBias.xy;
  const FogRay ray = MakeFogRay(ndc, depth);
  const float squared = dot(ray.dir, ray.dir);
  const bool top = XenosCube(ray.dir).w == 2.0;
  const bool up = XenosMul(ray.dir.y, rsqrt(squared)) - 0.7 > 0.0;       // rsq, not clamped
  const float distance = saturate(squared * 0.000028571 - 1.7142857);  // sat((|dir|^2 - 60000) / 35000)
  return float4(FogSample(colour, blur, ray.z, FogBand(ray.dir, top), distance, up, lightVolume, glow), 0.0);
}

// PS 0x82BF3E50, the plain copy when DOF is off. s0 g_sceneColorTex, sampled at texel centres (point clamp).
float4 NativeDofCopyPS(DofInterpolators i) : SV_Target0 { return Fetch(0, i.uv); }

// PS 0x82BF3EE0, the screen blur blend. s0 g_downsampleTex[1] (quarter size blur), s1 g_sceneColorTex, both linear
// clamp. All four channels.
float4 NativeScreenBlurBlendPS(DofInterpolators i) : SV_Target0 {
  const float4 blurred = Fetch(0, i.uv) * g_BlurBlend.x;
  return Fetch(1, i.uv) * g_BlurBlend.y + blurred;
}
