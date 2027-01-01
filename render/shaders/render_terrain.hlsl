// The garden ground (the terrain, terrain/terrain_work.h), ported from the old game's native_terrain.hlsl, which was
// ported by hand from the game's Xenon microcode assembly
// (docs/re/terrain.md 3 and 5, docs/re/terrain_shaders.md; the sources are kept in data/terrain_shaders/).
//
// Entry points, each the exact equivalent of one game shader:
//
//   TerrainGroundVS / TerrainGroundPS                ground colour, VS 0x82BF25D4 / PS 0x82BF3F50
//   TerrainGroundGBufferPS                           native: the ground colour's surface for the deferred renderer
//                                                    (both once more with the mods' packets, render_terrain_surfaces.hlsl)
//   TerrainScreenMaskVS / TerrainScreenMaskPS        screen mask, terrain draw, VS 0x82BF2454 / PS 0x82BF3F40
//   TerrainIceVS / TerrainIcePS                      ice overlay, VS 0x82BF25E4 / PS 0x82BF3F60
//   TerrainLongGrassFinsVS / TerrainLongGrassFinsPS  long grass fins, VS 0x82BF25A4 / PS 0x82BF3FA0
//   TerrainReflectionDepthVS                         reflection depth, VS 0x82BF24D4 (no pixel shader)
//   TerrainLongGrassPatchVS / TerrainLongGrassPatchPS  long grass patch meshes, VS 0x82BF25B4 / PS 0x82BF3FB0
//   TerrainPerimeterVS / TerrainPerimeterPS          perimeter meshes, colour, VS 0x82BF2474 / PS 0x82BF3F70
//   TerrainPerimeterGBufferPS                        native: a perimeter mesh's surface for the deferred renderer
//   TerrainPerimeterMaskVS / TerrainPerimeterMaskPS  screen mask, perimeter meshes, VS 0x82BF2444 / PS 0x82BF3F30
//   TerrainPerimeterReflectionDepthVS                reflection depth, perimeter meshes, VS 0x82BF2484 (no pixel shader)
//   TerrainShellVS / TerrainPerimeterShellVS         grass shells, VS 0x82BF2534 (terrain) / VS 0x82BF2524 (perimeter)
//   TerrainShellBasePS                               grass shell layer 0, PS 0x82BF4010 (terrain and perimeter)
//   TerrainShellPS / TerrainPerimeterShellPS         grass shell layers above 0, PS 0x82BF3FE0 / PS 0x82BF3FF0
//   TerrainShellBaseLitPS, TerrainShellLitPS, TerrainPerimeterShellLitPS
//                                                    native: the shells with the improved lighting's point lights and
//                                                    the ray traced bounce
//   TerrainWaterVS / TerrainWaterPS                  water, VS 0x82BF2564 / PS 0x82BF3FD0
//
// Mesh entries (long grass patches, perimeter, water) take the mesh's own vertex declaration (docs/re/terrain_draw.md
// 2.3) in host formats: FLOAT3 and DEC3N as float3, UBYTE4N and D3DCOLOR as float4, FLOAT1 as float, FLOAT16_2 as
// float2.
//
// Geometry. The game draws the terrain as 256 Xenos tessellated quad patches and interpolates each vertex from four
// patch corners. Here the terrain vertex shaders take the ground position (x, z) directly, from a regular grid the
// native code generates, and do everything after the interpolation exactly as the game: the vertex sits at
// (x, 0, z, 1) before the height is fetched.
//
// Conventions.
//   * Matrices are the game's constant rows: row i is register c(n+i) and mul(M, p) is the game's dp4 per row.
//   * Each texture binding has a slot of its own among those an entry reads (render_slot_select.hlsli), the same for both
//     stages: the field textures slots 0 and 1, the environment cube slot 15. Its border mode is in the constants.
//   * The main scene's depth is reversed (1 near, 0 far) in the vertex shaders (ClipPosition), as the models' is, since the
//     pass' viewport stays 0 to 1.
//   * Texel offsets of the game's fetches (OffsetX, OffsetY) are the same texel offsets here.
//   * Xenos arithmetic is kept where it can change a result: clamped reciprocals (rcpc, rsqc never return infinity)
//     and the multiply rule that zero times anything, infinity included, is zero (XenosMul).

#include "render_alpha_to_mask.hlsli"
#include "render_gbuffer.hlsli"
#include "render_lighting.hlsli"
#include "render_ray_bounce_common.hlsli"

// The field textures are always slots 0 and 1, and the vertex stage reads nothing else (but for the grass shells with the
// mods' packets, render_terrain_surfaces.hlsli). The water's ray traced entry
// (TerrainWaterRayPS, built only with ray queries) reads the water's textures in slots 2 to 7, so it takes eight slots and
// the ray scene's texture array goes in slot 8 (a stage has 16). The ground with the mods' packets (DETIP_GROUND_SURFACES,
// render_terrain_surfaces.hlsl) reads its 13 in slots 0 to 12 and the packets' textures in the last three, where the
// others have the cube, which it does not read.
#if defined(DETIP_STAGE_VERTEX)
#define DETIP_SLOT_COUNT 2
#elif defined(DETIP_RAY_QUERIES)
#define DETIP_SLOT_COUNT 8
#elif defined(DETIP_GROUND_SURFACES)
#define DETIP_SLOT_COUNT 13
#else
#define DETIP_SLOT_COUNT 15
#endif
#include "render_slot_select.hlsli"

#if !defined(DETIP_GROUND_SURFACES)
DETIP_TEXTURE(TextureCube<float4>, g_EnvironmentCubeMap, 15);
#endif

// TerrainWaterRayPS (docs/native_sdl_raytracing.md 16): the ray scene's texture array, its material rows and triangle UVs
// after the 16 texture slots, and the top level structure after them.
#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
DETIP_TEXTURE(Texture2DArray<float4>, g_RayAtlas, 8);
DETIP_STORAGE(g_RayMaterials, 16);
DETIP_STORAGE(g_RayUvs, 17);
[[vk::binding(18, 2)]] RaytracingAccelerationStructure g_Scene : register(t18, space2);
#include "render_ray_reflect.hlsli"
#endif

// g_Flags.x bits.
static const uint kFlagToneMap = 1;    // PS bool b132: the game's 1.5 x / (x + 1) tone curve (ground, fins)
static const uint kFlagWhiteLine = 2;  // PS bool b128: the white boundary line in the ground (ground)
static const uint kFlagAlphaTest = 4;  // native: fixed function alpha test emulation (fins, patches, decal, shells)
static const uint kFlagAlphaToMask = 8;  // native: alpha to mask emulation without MSAA (fins, patches); g_Flags.y holds the control byte
static const uint kFlagScreenSpaceReflection = 16;  // native: the water traces the reflected models in screen space (water)
static const uint kFlagReversedDepth = 32;  // native: the pass' depth is reversed (every entry but the reflection's)
static const uint kFlagReflectView = 64;  // native: a test's view of the traced reflection alone (TerrainWaterRayPS, DETIP_REFLECT_VIEW)

// One constant buffer for every terrain entry; each pass fills the fields its entries read. The register in the
// comment is the game's for that entry.
DETIP_UNIFORMS(TerrainConstants, 0) {
  row_major float4x4 g_ViewProjection;    // VS c0..c3, every entry; the reflection camera for the reflection depth
  row_major float3x4 g_ScreenProjection;  // ground, ice VS c4..c6: world to screen mask coordinates (x, y, w)
  row_major float4x4 g_ShadowUv0;         // inner sun shadow cascade, world to map UV: mask VS c8..c11, fins VS c12..c15
  row_major float4x4 g_ShadowUv1;         // outer cascade: mask VS c4..c7, fins VS c16..c19
  float4 g_ShadowDepth0;                  // mask PS c16, fins PS c16: world to inner cascade depth (dp4 plane)
  float4 g_ShadowDepth1;                  // mask PS c17, fins PS c17: world to outer cascade depth
  float4 g_HeightDecode;                  // VS c255, ground PS c255, ice PS c255: (72, 31, width/2-1, 1/width)
  float4 g_ShadowFade;                    // mask PS c255: xyz the cursor, w the radius round it the shadow fades in over (0 by day)
  float4 g_CameraPosition;                // ground PS c0, ice PS c0: xyz camera position
  float4 g_Ambient;                       // ground PS c1, fins PS c1: rgb ambient light
  float4 g_SunDirection;                  // ground PS c2, ice PS c2, fins VS c20: xyz direction the sunlight travels
  float4 g_SunColour;                     // ground PS c3, fins PS c3: rgb sun colour
  float4 g_ScreenOffset;                  // ground PS c10: xy added to the projected screen mask UV
  float4 g_ExtraDirection;                // ground PS c33: xyz direction of the second light
  float4 g_ExtraColour;                   // ground PS c34: rgb second light colour
  float4 g_DriedTint;                     // ground PS c245: rgb dried soil colour, w its weight (0 unless mode 4)
  float4 g_WhiteLineFilter;               // ground PS c251: x, y facing ramp (x + y N.V), z distance squared scale, w base width
  float4 g_WhiteLine;                     // ground PS c254: x -distance from centre, y unused, z brightness, w half thickness
  float4 g_IceEdge;                       // ice PS c245: x start (0.9), y sharpness (10), z 1/(width/2), w unused
  float4 g_IceAbsorption;                 // ice PS c246: x scale, y exponent per unit, z specular scale, w specular power
  float4 g_IceRefraction;                 // ice PS c247: x height scale, y height offset, z first step, w eta (1/index)
  float4 g_IceTiling;                     // ice PS c248: x normal map, y height map, z unused, w alpha map UV scale
  float4 g_IceColour;                     // ice PS c249: rgb deep ice colour, w eta squared
  float4 g_FinDirection;                  // fins VS c5: x +1 for fins along X, -1 for fins along Z
  float4 g_Wind;                          // fins VS c6: x wind time
  float4 g_FinGrid;                       // fins VS c21: x first index of the ground copy (16641), w 1/width
  float4 g_AlphaTest;                     // native: x reference of the alpha test emulation
  uint4 g_Flags;                          // x: kFlag* bits; y: alpha to mask control (RB_COLORCONTROL top byte, 0xAA)
  uint4 g_Borders[9];                     // the border mode of each texture binding below, four a row
  // Appended for the patch, perimeter, shell and water entries. Fields above are reused where the game's value
  // is the same: g_ViewProjection (VS c0..c3 of every entry), g_ScreenProjection (perimeter VS c4..c6, shells VS c7..c9,
  // water VS c4..c6: all the same screen projection), g_ShadowUv0 / g_ShadowUv1 (patches VS c12..c15 / c16..c19,
  // perimeter mask VS c8..c11 / c4..c7), g_HeightDecode (shells VS c240), g_Wind (patches VS c6.x, the same scene time as the fins), g_ExtraDirection (water PS c25: the same
  // xyz as ground PS c33, both from the normalised sun direction).
  float4 g_PatchCorners;                  // patches VS c247: (0, 1/n, n, 1e-5), n vertices per corner copy (record+28)
  float4 g_PatchTint;                     // patches PS c252: x 1 when sceneType is 33, else 0
  float4 g_PerimeterKill;                 // perimeter VS c8: x half side of the kill square, 0.505 * width
  float4 g_ShellLayer;                    // shells VS c4 and PS c0, layer L: (0, 0.08 (L+1), L*L*0.0044444*0.0006, L/15)
  float4 g_ShellWind;                     // shells VS c6: x 1.5 * snapshot scene time
  float4 g_ShellPerimeterMix;             // perimeter shells PS c253: x L * 0.0363636
  float4 g_WaterScroll;                   // water VS c8: xy, zw bump map scroll offsets
  float4 g_WaterSpecular;                 // water PS c24: x glint threshold, y glint scale, z normal y scale, w unused
  float4 g_WaterAspect;                   // water PS c27: x scene copy V scale, y V offset
  float4 g_ClipPlane;                     // reflection prime: the user clip plane, world (0, 1, 0, 3) keeps y >= -3 (native: SV_ClipDistance)
  uint4 g_Deferred;                       // native: x the deferred renderer's light row for the ground's fill (TerrainGroundGBufferPS), y the bases with mods' packets and those that glow (render_terrain_surfaces.hlsli), for every entry that shows them
  uint4 g_BounceResultSize;               // native, shells' Lit entries: xy the ray traced bounce's result's size (0: no bounce this frame)
};

// The texture bindings, in terrain_work.h Binding's order: (slot, border mode). A binding is in the same slot in every entry
// that reads it (terrain_work.h kBindingSlots), so the slot is known here and each fetch compiles to that one texture: with
// the slot in the constants every fetch was a switch over them all, a sixth of the opaque pass on a phone.
uint2 BindingOf(uint binding, uint slot) { return uint2(slot, g_Borders[binding >> 2][binding & 3]); }
static const uint2 g_FieldA = BindingOf(0, 0);                // VS tf16, PS tf16, mask PS tf2: 129x129, R height, G dried, B grass, A mud
static const uint2 g_FieldB = BindingOf(1, 1);                // ice VS tf17, ground PS tf7, ice PS tf7: 129x129, R sand, G snow
static const uint2 g_SoilDiffuse = BindingOf(2, 2);           // ground PS tf0 (textureAid)
static const uint2 g_DepthRamp = BindingOf(3, 3);             // ground PS tf1 (layerAid): colour by depth below the water line
static const uint2 g_GrassColour = BindingOf(4, 4);           // ground PS tf2, fins PS tf1 (grassTextureAid)
static const uint2 g_SoilNormal = BindingOf(5, 5);            // ground PS tf3 (normalMapAid)
static const uint2 g_ScreenMask = BindingOf(6, 6);            // ground PS tf4: the resolved screen mask
static const uint2 g_ParallaxHeight = BindingOf(7, 7);        // ground PS tf5 (heightMapAid): parallax height and specular mask
static const uint2 g_Occlusion = BindingOf(8, 8);             // ground PS tf6 (occMapAid)
static const uint2 g_SandDiffuse = BindingOf(9, 9);           // ground PS tf12
static const uint2 g_SandNormal = BindingOf(10, 10);          // ground PS tf13
static const uint2 g_SnowDiffuse = BindingOf(11, 11);         // ground PS tf14
static const uint2 g_SnowNormal = BindingOf(12, 12);          // ground PS tf15
static const uint2 g_ShadowMap0 = BindingOf(13, 2);           // inner cascade: mask PS tf1, fins PS tf4
static const uint2 g_ShadowMap1 = BindingOf(14, 3);           // outer cascade: mask PS tf0, fins PS tf5
static const uint2 g_IceEarth = BindingOf(15, 2);             // ice PS tf0 (+140): what is seen through the ice
static const uint2 g_IceNormal = BindingOf(16, 3);            // ice PS tf1 (normalMapAid)
static const uint2 g_IceHeight = BindingOf(17, 4);            // ice PS tf2 (+144): height of the ground under the ice
static const uint2 g_IceAlpha = BindingOf(18, 5);             // ice PS tf3 (+148, snowicealpha)
static const uint2 g_FinAlpha = BindingOf(19, 5);             // fins PS tf0, patches PS tf0 (longGrassTextureAid)
static const uint2 g_PatchTexture = BindingOf(20, 6);         // patches PS tf2: the patch mesh's own texture (+52 + 4i)
static const uint2 g_PerimeterColour = BindingOf(21, 3);      // perimeter PS tf8 (+236 + 16i, or soil +8)
static const uint2 g_PerimeterNormal = BindingOf(22, 9);      // perimeter PS tf9 (+240 + 16i, or +28)
static const uint2 g_PerimeterOcclusion = BindingOf(23, 10);  // perimeter PS tf10 (+244 + 16i, or +44)
static const uint2 g_PerimeterHeight = BindingOf(24, 11);     // perimeter PS tf11 (+248 + 16i, or +40)
static const uint2 g_ShellFur = BindingOf(25, 2);             // shells PS tf0: grass fur (+16), frame L
static const uint2 g_ShellTip = BindingOf(26, 3);             // shells PS tf3: grass tip (+24) for terrain shells, the record's perimeter colour for perimeter shells
static const uint2 g_WaterBump0 = BindingOf(27, 2);           // water PS tf0 (+32)
static const uint2 g_WaterBump1 = BindingOf(28, 3);           // water PS tf1 (+36)
static const uint2 g_SceneColour = BindingOf(29, 4);          // water PS tf2: scene colour copy, linear, clamp (the fallback fetch)
static const uint2 g_SceneColourPoint = BindingOf(30, 5);     // water PS tf2 again, point, clamp (the fetch that overrides to point)
static const uint2 g_EnvironmentCube = BindingOf(31, 15);     // water PS tf4: always slot 15, the cube
static const uint2 g_Reflection = BindingOf(32, 6);           // water PS tf5: reflection (downsample 0), point, clamp (every fetch overrides to point)
static const uint2 g_SceneDepth = BindingOf(33, 7);           // water PS tf6: scene depth, point, wrap

// ---------------------------------------------------------------------------------------------------------------
// Xenos arithmetic and texture helpers

static const float kFloatMax = 3.402823466e+38;

// rcpc: 1/x with infinities clamped to the largest float.
float RcpClamped(float x) { return clamp(1.0 / x, -kFloatMax, kFloatMax); }

// rsqc: 1/sqrt(x) with infinity clamped to the largest float.
float RsqClamped(float x) { return min(rsqrt(x), kFloatMax); }

// Xenos multiply: zero times anything (infinity and NaN included) is zero.
float XenosMul(float a, float b) { return (a == 0.0 || b == 0.0) ? 0.0 : a * b; }
float3 XenosMul(float a, float3 b) { return float3(XenosMul(a, b.x), XenosMul(a, b.y), XenosMul(a, b.z)); }

// A clip space position for the pass: the game's depth, turned around where the pass' is reversed.
float4 PassPosition(float4 clip) {
  if (g_Flags.x & kFlagReversedDepth) {
    clip.z = clip.w - clip.z;
  }
  return clip;
}

// A world point's clip space position for the pass.
float4 ClipPosition(float4 world) { return PassPosition(mul(g_ViewProjection, world)); }

// The game's tone curve: 1.5 x / (x + 1) per channel, with the clamped reciprocal.
float3 ToneMap(float3 c) {
  c = c * float3(RcpClamped(c.x + 1.0), RcpClamped(c.y + 1.0), RcpClamped(c.z + 1.0));
  return c * 1.5;
}

float4 Sample2D(uint2 b, float2 uv) { return Bordered(b.y, uv, SampleSlot(b.x, uv)); }
float4 Sample2DOffset(uint2 b, float2 uv, int2 offset) { return Bordered(b.y, uv, SampleSlotOffset(b.x, uv, offset)); }
float4 Sample2DBias(uint2 b, float2 uv, float bias) { return Bordered(b.y, uv, SampleSlotBias(b.x, uv, bias)); }
float4 Sample2DGrad(uint2 b, float2 uv, float2 dx, float2 dy) { return Bordered(b.y, uv, SampleSlotGrad(b.x, uv, dx, dy)); }
// Vertex fetches (UseComputedLOD=false) and the shadow map taps read the top level. A tap's border is the one of the
// texel it lands on, so the offset moves the coordinate the border is judged by.
float4 Sample2DLevel(uint2 b, float2 uv, int2 offset) {
  const float4 sampled = SampleSlotLevelOffset(b.x, uv, offset);
  if (b.y == 0) {
    return sampled;
  }
  return Bordered(b.y, uv + float2(offset) / SlotSize(b.x), sampled);
}
#if !defined(DETIP_GROUND_SURFACES)
float4 SampleCube(uint2 b, float3 direction) { return DETIP_SAMPLE(g_EnvironmentCubeMap, direction); }
#else
float4 SampleCube(uint2 b, float3 direction) { return 0.0; }  // only the water reads it
#endif

// The shells' order of the same tone curve: the 1.5 scale first, then the clamped reciprocal.
float3 ToneMapScaleFirst(float3 c) {
  const float3 r = float3(RcpClamped(c.x + 1.0), RcpClamped(c.y + 1.0), RcpClamped(c.z + 1.0));
  return (c * 1.5) * r;
}

// pow as the game writes it, exp(p * log(x)) with Xenos log: 0 for x = 0 (log gives minus infinity) and 0 for a
// negative x (log gives NaN, and the max with 0 that follows every use keeps the 0).
float PowerOrZero(float x, float p) { return x > 0.0 ? exp2(log2(x) * p) : 0.0; }

// Fixed function alpha test emulation, the same rule as the fins: passes when alpha >= g_AlphaTest.x.
void AlphaTest(float alpha) {
  if (g_Flags.x & kFlagAlphaTest) {
    clip(alpha - g_AlphaTest.x);
  }
}

// Alpha to mask without MSAA (render_alpha_to_mask.hlsli), control byte g_Flags.y. The fins and patches draw with
// blend ONE / ZERO, so the pixel is written whole or dropped; their 0xAA is a plain alpha test at 0.5.
void TerrainAlphaToMask(float alpha, float2 pixel) { AlphaToMask((g_Flags.x & kFlagAlphaToMask) ? kAlphaToMaskCut : kAlphaToMaskOff, g_Flags.y, alpha, pixel); }

// ---------------------------------------------------------------------------------------------------------------
// Ground colour and ice overlay vertex stage (VS 0x82BF25D4, VS 0x82BF25E4)

// One vertex of the native grid: the ground position x, z in world units.
struct TerrainGridVertex {
  float2 position : TEXCOORD0;
};

// The interpolators of the ground and ice vertex shaders, register for register (o0..o6).
struct GroundInterpolators {
  float4 position : SV_Position;
  float4 normal : TEXCOORD0;    // o0: xyz unit surface normal; w 1/length before normalising (unused by the PS)
  float4 tangentX : TEXCOORD1;  // o1: xyz unit vector to the +X neighbour; w its 1/length (unused)
  float4 tangentZ : TEXCOORD2;  // o2: xyz unit vector to the +Z neighbour; w field A alpha (mud, unused)
  float3 screen : TEXCOORD3;    // o3: screen mask coordinates before the divide (x, y, w)
  float4 world : TEXCOORD4;     // o4: world position, w = 1
  float4 uv : TEXCOORD5;        // o5: xy tiled material UV (field UV * 4), zw field UV
  float4 extra : TEXCOORD6;     // o6: x depth ramp weight, y height, z neighbour grass sum / 3, w dried weight (x, z, w unused by the PS)
};

// The terrain vertex: (x, 0, z, 1) on the grid, height from field A, flat beyond the garden's edge.
struct TerrainPoint {
  float4 world;   // r2
  float2 uv;      // r0.xy: field UV
  float4 fieldA;  // r1: field A at the vertex
};

TerrainPoint TerrainVertexHeight(float2 xz) {
  TerrainPoint t;
  t.world = float4(xz.x, 0.0, xz.y, 1.0);
  t.uv = t.world.xz * g_HeightDecode.w + 0.5;  // mad r0.xy, r2.xzzz, c255.w, c21.y
  t.fieldA = Sample2DLevel(g_FieldA, t.uv, int2(0, 0));
  return t;
}

// The kill export (VsExportMode=kill). The game leaves PA_CL_CLIP_CNTL.VTX_KILL_OR clear, so the hardware removes a
// primitive only when every one of its vertices is killed (Xenia notes this mode for this game's grass). A NaN
// position would remove a triangle as soon as one vertex is killed, which cuts holes wherever killed and kept vertices
// meet. Instead the vertex shader writes 1 per killed vertex into an interpolant: it stays 1 over a triangle only
// when all three vertices wrote 1, and the pixel shader discards those pixels (KillPrimitive).
float VertexKill(bool killed) { return killed ? 1.0 : 0.0; }

// The threshold leaves out only a sub pixel neighbourhood of a killed corner of a triangle that is kept.
void KillPrimitive(float kill) {
  if (kill > 0.9999) discard;
}

// The unit vectors to the +X and +Z neighbours (4 units, one field texel) and the surface normal, with the rsq of each
// length, as the ground and shell vertex shaders compute them (each written as the game does: neighbour minus vertex).
struct TerrainFrame {
  float3 tangentX;
  float tangentXRsq;
  float3 tangentZ;
  float tangentZRsq;
  float3 normal;
  float normalRsq;
};

TerrainFrame TerrainNormalFrame(float3 p, float2 neighbourHeight) {
  TerrainFrame f;
  float3 tx = float3(p.x + 4.0, neighbourHeight.x, p.z) - p;
  f.tangentXRsq = RsqClamped(dot(tx, tx));
  f.tangentX = tx * f.tangentXRsq;
  float3 tz = float3(p.x, neighbourHeight.y, p.z + 4.0) - p;
  f.tangentZRsq = RsqClamped(dot(tz, tz));
  f.tangentZ = tz * f.tangentZRsq;
  float3 n = f.tangentZ.yzx * f.tangentX.zxy;
  n = f.tangentZ.zxy * -f.tangentX.yzx + n;  // cross(tz, tx): points up
  f.normalRsq = RsqClamped(dot(n, n));
  f.normal = n * f.normalRsq;
  return f;
}

GroundInterpolators GroundVertexStage(float2 xz) {
  TerrainPoint t = TerrainVertexHeight(xz);
  float4 p = t.world;
  // Neighbours one texel (4 units) along +X and +Z: x holds R (height), z holds B (grass).
  const float4 ax = Sample2DLevel(g_FieldA, t.uv, int2(1, 0));
  const float4 az = Sample2DLevel(g_FieldA, t.uv, int2(0, 1));

  // The sum of the two neighbours' grass divided by 3 (the centre is not included).
  const float grassAverage = (ax.z + az.z) * 0.33333333;

  // Height R*72-31, and 0 for the vertex and both neighbours beyond width/2-1 on either axis.
  float2 neighbourHeight;
  if (max(abs(p.x), abs(p.z)) - g_HeightDecode.z > 0.0) {
    p.y = 0.0;
    neighbourHeight = 0.0;
  } else {
    p.y = t.fieldA.x * g_HeightDecode.x - g_HeightDecode.y;
    neighbourHeight = float2(ax.x, az.x) * g_HeightDecode.x - g_HeightDecode.y;
  }

  GroundInterpolators o;
  o.position = ClipPosition(p);

  const TerrainFrame f = TerrainNormalFrame(p.xyz, neighbourHeight);
  o.normal = float4(f.normal, f.normalRsq);
  o.tangentX = float4(f.tangentX, f.tangentXRsq);
  o.tangentZ = float4(f.tangentZ, t.fieldA.w);
  o.world = p;
  o.uv = float4(t.uv * 4.0, t.uv);
  o.extra.y = p.y;
  o.extra.x = saturate(min(p.y * -0.3, 0.7));             // underwater depth ramp weight
  o.extra.z = grassAverage;
  o.extra.w = saturate(saturate(t.fieldA.y - 0.2) * 1.25);  // dried weight from field A green
  o.screen = mul(g_ScreenProjection, p);

  // The game also kills where 1-grassAverage <= 0, which never happens (grassAverage is at most 2/3), so the port
  // leaves that kill out.
  return o;
}

GroundInterpolators TerrainGroundVS(TerrainGridVertex v) { return GroundVertexStage(v.position); }

// The ice VS is the ground VS plus one fetch of field B (vertex sampler 17) whose snow channel it writes to the kill
// export (seqs oPts.z: kill where there is no snow). The ground VS's own kill test then writes the same export again
// and the last write is the one that counts, so the snow test has no effect and the two shaders are equivalent.
GroundInterpolators TerrainIceVS(TerrainGridVertex v) { return GroundVertexStage(v.position); }

// ---------------------------------------------------------------------------------------------------------------
// Ground colour pixel shader (PS 0x82BF3F50)

#if defined(DETIP_GROUND_SURFACES)
#include "render_terrain_surfaces.hlsli"
#endif

// Dry grass palette: (grass + kDryGrassOffset) * kDryGrassScale where the ground is not wet.
static const float3 kDryGrassOffset = float3(0.5373, 0.4510, 0.3529);  // c20.rgb
static const float3 kDryGrassScale = float3(0.6196, 0.5333, 0.4118);   // c21.rgb

// One white line test: 1 when the tiled UV point is within the half thickness of the line square.
float WhiteLineInside(float2 tiledUv) {
  const float2 q = tiledUv * 0.25 - 0.5;           // back to field UV centred on the garden: -0.5..0.5
  const float d = g_WhiteLine.x + max(abs(q.x), abs(q.y));
  return g_WhiteLine.w >= abs(d) ? 1.0 : 0.0;
}

// The ground's surface at a pixel, before its light (TerrainGroundPS's first part, shared with the deferred
// renderer's fill, TerrainGroundGBufferPS).
struct GroundSurface {
  float3 albedo;
  float3 n;               // not normalised, as in the game
  float3 view;            // the unit vector to the eye
  float parallaxHeight;   // also the specular's mask
  float4 mask;            // the screen mask: x sun shadow, y object occlusion, z grass length, w dried
  float occlusion;        // n4.w: the occlusion map, toward 1 under water and grass
#if defined(DETIP_GROUND_SURFACES)
  float3 glow;            // what the mods' sand and snow give out of their own (render_terrain_surfaces.hlsli)
  float3 grass_glow;      // what the mods' grass that stands there gives out at its tips
#endif
};

GroundSurface GroundSurfaceOf(GroundInterpolators i) {
  const float3 normal = i.normal.xyz;      // r0
  const float3 tangentX = i.tangentX.xyz;  // r1
  const float3 tangentZ = i.tangentZ.xyz;  // r2
  const float4 world = i.world;            // r4

  const float2 fieldUv = world.xz * g_HeightDecode.w + 0.5;      // r9
  const float parallaxHeight = Sample2D(g_ParallaxHeight, i.uv.xy).x;  // r1.w: also the specular mask

  // Sand (x) and snow (y) from field B: the centre and the four neighbours one texel away, times 0.2.
  const float2 b0 = Sample2D(g_FieldB, fieldUv).xy;
  const float2 b1 = Sample2DOffset(g_FieldB, fieldUv, int2(1, 0)).xy;
  const float2 b2 = Sample2DOffset(g_FieldB, fieldUv, int2(-1, 0)).xy;
  const float2 b3 = Sample2DOffset(g_FieldB, fieldUv, int2(0, 1)).xy;
  const float2 b4 = Sample2DOffset(g_FieldB, fieldUv, int2(0, -1)).xy;

  // Field A at the vertex shader's field UV: x height, w mud (the wetness the watering can leaves).
  const float4 fieldA = Sample2D(g_FieldA, i.uv.zw);

  // View vector, in world space and in the tangent frame.
  const float3 toEye = g_CameraPosition.xyz - world.xyz;  // r7
  float3 viewTangent = float3(dot(tangentX, toEye), dot(tangentZ, toEye), dot(normal, toEye));
  viewTangent *= RsqClamped(abs(dot(viewTangent, viewTangent)));
  const float eyeRsq = RsqClamped(abs(dot(toEye, toEye)));  // r7.w
  const float3 view = toEye * eyeRsq;
  // The facing term replaces the tangent space view x: c251.x + c251.y * saturate(N.V). It scales both the parallax
  // offset along U and the white line filter width.
  const float facing = saturate(dot(normal, view)) * g_WhiteLineFilter.y + g_WhiteLineFilter.x;  // r8.x

  const float2 layers = ((((b0 + b1) + b2) + b3) + b4) * 0.2;  // r10.xy
  const float sand = layers.x;
  const float snow = layers.y;

  // Parallax: offset (0.02h-0.01) along (facing, tangent space view y) in the tiled UV.
  const float parallax = parallaxHeight * 0.02 + -0.01;  // r3.w
  const float2 uv = float2(parallax * facing + i.uv.x, parallax * viewTangent.y + i.uv.y);  // r5.zw
  const float2 uvDx = ddx(uv);
  const float2 uvDy = ddy(uv);

  // The white boundary line: a square at |field UV| = distance. Near it (within twice the half thickness), the centre
  // test plus 0.4 of four tests spread along the view direction by a width that grows with distance squared.
  float whiteLine = 0.0;  // r8.w
  {
    const float2 q = uv * 0.25 - 0.5;
    const float d = g_WhiteLine.x + max(abs(q.x), abs(q.y));
    if (g_WhiteLine.w * 2.0 - abs(d) > 0.0) {
      const float eyeDistance = 1.0 / eyeRsq;  // rcp (not clamped)
      float width = facing * (eyeDistance * eyeDistance);
      width = g_WhiteLineFilter.z * width;
      width = g_WhiteLineFilter.w + width;
      const float2 spread = width * view.xz;  // r8.xy
      float4 taps;
      taps.x = WhiteLineInside(uv + float2(spread.x, 0.0));
      taps.y = WhiteLineInside(uv - float2(spread.x, 0.0));
      taps.z = WhiteLineInside(uv + float2(0.0, spread.y));
      taps.w = WhiteLineInside(uv - float2(0.0, spread.y));
      whiteLine = saturate(dot(taps, 0.4) + WhiteLineInside(uv));
    }
  }

  const float height = fieldA.x * g_HeightDecode.x - g_HeightDecode.y;  // r6.x
  const float rampCoord = height * -0.1;                                  // r3.w
  const float2 screenUv = i.screen.xy * RcpClamped(i.screen.z) + g_ScreenOffset.xy;
  const float depthWeight = saturate(min(height * -0.3, 0.7));            // r6.x

  float3 grass = Sample2DBias(g_GrassColour, uv, 2.0).xyz;              // r10
#if defined(DETIP_GROUND_SURFACES)
  const float3 gameGrass = grass;
  grass = GrassRootWithSurfaces(grass, fieldUv);
  float3 sandGlow = 0.0;
  float3 snowGlow = 0.0;
#endif
  const float3 ramp = Sample2D(g_DepthRamp, float2(0.5, rampCoord)).xyz;  // r8
  // Screen mask: x sun shadow, y object occlusion, z grass length, w dried (docs/re/terrain.md 5.1).
  const float4 mask = Sample2D(g_ScreenMask, screenUv);                 // r3
  float3 soil = Sample2D(g_SoilDiffuse, uv).xyz;                        // r11
  float2 soilNormal = Sample2D(g_SoilNormal, uv).xy;                    // r9.xy
  float occlusion = Sample2D(g_Occlusion, uv).x;                        // r5.x

  // Sand and snow layers: lerp diffuse and normal toward them, occlusion toward 1. The fetches sit in the branch in
  // the game; gradients taken before the branch keep the same filtering.
  if (sand > 0.0) {
    float3 sandDiffuse = Sample2DGrad(g_SandDiffuse, uv, uvDx, uvDy).xyz;
    float2 sandNormal = Sample2DGrad(g_SandNormal, uv, uvDx, uvDy).xy;
#if defined(DETIP_GROUND_SURFACES)
    CoverSurfaces(kBaseSand, 0, fieldUv, uv, uvDx, uvDy, SampleSlotLevel(g_SandDiffuse.x, float2(0.5, 0.5), 16.0).rgb, sandDiffuse, sandNormal, sandGlow);
#endif
    soil = sand * (sandDiffuse - soil) + soil;
    soilNormal = sand * (sandNormal - soilNormal) + soilNormal;
    occlusion = sand * (1.0 - occlusion) + occlusion;
  }
  if (snow > 0.0) {
    float3 snowDiffuse = Sample2DGrad(g_SnowDiffuse, uv, uvDx, uvDy).xyz;
    float2 snowNormal = Sample2DGrad(g_SnowNormal, uv, uvDx, uvDy).xy;
#if defined(DETIP_GROUND_SURFACES)
    CoverSurfaces(kBaseSnow, 1, fieldUv, uv, uvDx, uvDy, SampleSlotLevel(g_SnowDiffuse.x, float2(0.5, 0.5), 16.0).rgb, snowDiffuse, snowNormal, snowGlow);
#endif
    soil = snow * (snowDiffuse - soil) + soil;
    soilNormal = snow * (snowNormal - soilNormal) + soilNormal;
    occlusion = snow * (1.0 - occlusion) + occlusion;
  }

  // Dried soil tint by the mask's dried amount.
  const float dried = mask.w * g_DriedTint.w;
  if (dried > 0.0) {
    soil = dried * (g_DriedTint.rgb - soil) + soil;
  }

  // Wet ground is darker (down to half); the grass takes the dry palette unless the ground is wet (mud >= 0.2).
  const float wetDarken = -fieldA.w * 0.5 + 1.0;  // r6.w
  soil *= wetDarken;
  if (wetDarken - 0.9 > 0.0) {
    grass = (grass + kDryGrassOffset) * kDryGrassScale;
  }
  if (g_Flags.x & kFlagWhiteLine) {
    soil = whiteLine * g_WhiteLine.z + soil;
  }

  // Albedo: soil to grass by grass length, then toward the depth ramp below the water line.
  float3 albedo = (grass - soil) * mask.z + soil;
  albedo = (ramp - albedo) * depthWeight + albedo;

  // Normal map (two channels, z rebuilt), flattened under water and under grass; occlusion goes to 1 with it.
  float4 n4;
  n4.xy = soilNormal * 2.0 + -1.0;
  n4.z = sqrt(abs(dot(n4.xy, -n4.xy) + 1.0));
  n4.w = occlusion;
  const float underwater = saturate(i.extra.y * -0.3);
  n4 = (float4(0.0, 0.0, 1.0, 1.0) - n4) * underwater + n4;
  n4 = (float4(0.0, 0.0, 1.0, 1.0) - n4) * mask.z + n4;
  float3 n = n4.x * tangentX;
  n = n4.y * tangentZ + n;
  n = n4.z * normal + n;  // not normalised, as in the game

  GroundSurface s;
  s.albedo = albedo;
  s.n = n;
  s.view = view;
  s.parallaxHeight = parallaxHeight;
  s.mask = mask;
  s.occlusion = n4.w;
#if defined(DETIP_GROUND_SURFACES)
  // The glow of each layer as far as the layer shows: snow over sand, grass over both, mud, dried ground and water over
  // all.
  const float bare = (1.0 - saturate(dried)) * (1.0 - depthWeight);
  s.glow = lerp(sandGlow * saturate(sand), snowGlow, saturate(snow)) * (wetDarken * (1.0 - mask.z) * bare);
  s.grass_glow = GrassGlow(kBaseGrass, kMapGrassGlow, gameGrass, fieldUv, 1.0) * mask.z;
  s.grass_glow = (s.grass_glow + GrassGlow(kBaseLongGrass, kMapLongGrassGlow, gameGrass, fieldUv, 1.0) * kLongGrassGlowOnGround) * bare;
#endif
  return s;
}

float4 TerrainGroundPS(GroundInterpolators i) : SV_Target0 {
  const GroundSurface s = GroundSurfaceOf(i);
  const float3 n = s.n;
  const float4 mask = s.mask;

  // Specular: pow(saturate(R.(-V)), 32), R the sun direction reflected about n, masked by the parallax height texture,
  // removed under grass and in shadow, coloured by saturate(2 * sun colour).
  const float3 sunDirection = g_SunDirection.xyz;
  const float3 reflected = (dot(n, sunDirection) + dot(n, sunDirection)) * n - sunDirection;
  float specular = exp2(log2(abs(saturate(dot(reflected, -s.view)))) * 32.0);
  specular = specular * s.parallaxHeight;
  specular = (0.0 - specular) * mask.z + specular;

  const float4 open = 1.0 - mask;  // x unshadowed, y not occluded
  float3 light = saturate(dot(n, -sunDirection)) * open.x;
  light = g_ExtraColour.rgb * saturate(dot(n, -g_ExtraDirection.xyz)) + light;
  specular *= open.x;
  light *= g_SunColour.rgb;  // the second light is scaled by the sun colour too
  light = specular * saturate(g_SunColour.rgb * 2.0) + light;
  light += g_Ambient.rgb;

  float3 colour = s.albedo * light;
  colour *= open.y;
  colour *= s.occlusion;
#if defined(DETIP_GROUND_SURFACES)
  colour += s.glow + s.grass_glow * kGlowAtRoots;
#endif
  if (g_Flags.x & kFlagToneMap) {
    colour = ToneMap(colour);
  }
  return float4(colour, 1.0);
}

// The deferred renderer's fill of the ground (render_gbuffer.hlsli, docs/native_deferred.md 2.2): the ground's surface
// for the lighting pass (render_deferred.hlsl), which adds the ground's own light. The base folds in what multiplies
// the whole light (the mask's object occlusion and the occlusion map); the specular target keeps the specular's strength
// (the parallax height off where grass covers) and the screen mask's unshadowed, which the sun's light and the specular
// are multiplied by and the second light and the ambient are not. The normal keeps its length in the exponent's place.
GBufferTargets TerrainGroundGBufferPS(GroundInterpolators i) {
  const GroundSurface s = GroundSurfaceOf(i);
  const float4 open = 1.0 - s.mask;
  const float length_n = length(s.n);
  GBufferTargets o;
  o.base = float4(s.albedo * open.y * s.occlusion, 1.0);
  o.normal = float4(OctahedralEncode(s.n / length_n), length_n, GBufferFlags((g_Flags.x & kFlagToneMap) != 0, g_Deferred.x));
  o.specular = float4((0.0 - s.parallaxHeight) * s.mask.z + s.parallaxHeight, open.x, 0.0, 0.0);
  o.rim = 0.0;
#if defined(DETIP_GROUND_SURFACES)
  // Added by DeferredLightGroundGlowPS. The grass stands in no G-buffer, so the ground under it has its glow at the tips:
  // the night is lifted where the ground glows (render_post_dof.hlsl KeptGlow).
  o.emissive = float4(s.glow + s.grass_glow, 0.0);
#else
  o.emissive = 0.0;
#endif
  return o;
}

// ---------------------------------------------------------------------------------------------------------------
// Ice overlay pixel shader (PS 0x82BF3F60). Blended INVSRCALPHA / SRCALPHA: alpha is how much of the ground stays.

float4 TerrainIcePS(GroundInterpolators i) : SV_Target0 {
  const float3 normal = i.normal.xyz;      // r0
  const float3 tangentX = i.tangentX.xyz;  // r1
  const float3 tangentZ = i.tangentZ.xyz;  // r2
  const float4 world = i.world;            // r4
  const float2 fieldUv = i.uv.zw;          // r5.zw

  const float2 iceNormal = Sample2D(g_IceNormal, fieldUv * g_IceTiling.x).xy;
  const float iceAlpha = Sample2D(g_IceAlpha, fieldUv * g_IceTiling.w).x;
  // Snow from field B: the centre and four neighbours, times 0.2.
  const float snowCentre = Sample2D(g_FieldB, fieldUv).y;
  float4 snowTaps;
  snowTaps.x = Sample2DOffset(g_FieldB, fieldUv, int2(1, 0)).y;
  snowTaps.y = Sample2DOffset(g_FieldB, fieldUv, int2(-1, 0)).y;
  snowTaps.z = Sample2DOffset(g_FieldB, fieldUv, int2(0, 1)).y;
  snowTaps.w = Sample2DOffset(g_FieldB, fieldUv, int2(0, -1)).y;

  // Eye to point, normalised.
  float3 eyeRay = world.xyz - g_CameraPosition.xyz;  // r7
  eyeRay *= RsqClamped(dot(eyeRay, eyeRay));

  // Fade toward the garden edge: saturate((max(|x|, |z|) * c245.z-0.9) * 10).
  float edge = max(abs(world.x), abs(world.z)) * g_IceEdge.z;
  edge = edge - g_IceEdge.x;
  edge = saturate(edge * g_IceEdge.y);

  float snow = dot(snowTaps, 0.2);
  snow = snowCentre * 0.2 + snow;
  const float notSnow = 1.0 - snow;                       // r9.x
  const float alpha = notSnow + (edge + iceAlpha);        // r0.w
  // The game kills here (kills_eq r9.x where the snow is complete, kills_eq r0.w where the alpha is 0). Neither is kept:
  // the field's snow is exactly 1 only in whole cells, so the kills cut the ice into blocks along the field's cells
  // (ReTiP found the second one; with it alone gone, the first still left blocks).

  // Bumped normal from the ice normal map; z is 1-x*x-y*y without a square root, as in the game.
  float3 bump;
  bump.xy = iceNormal * 2.0 + -1.0;
  bump.z = dot(bump.xy, -bump.xy) + 1.0;
  float3 n = bump.x * tangentX;
  n = bump.y * tangentZ + n;
  n = bump.z * normal + n;

  // Specular: the sun direction mirrored about n, against the eye ray.
  const float eyeDotN = dot(eyeRay, n);                   // r6.x
  float3 sunReflected = dot(n, -g_SunDirection.xyz);
  float k = eyeDotN * eyeDotN;
  k = k - 1.0;
  sunReflected = sunReflected + sunReflected;
  k = g_IceColour.w * k;                                  // eta^2 (cos^2-1)
  sunReflected = sunReflected * n + g_SunDirection.xyz;
  const float specularBase = saturate(dot(sunReflected, -eyeRay));
  k = 1.0 + k;
  k = sqrt(k);
  float refractScale = g_IceRefraction.w * eyeDotN;
  refractScale = refractScale - k;
  float specularLog = log2(abs(specularBase));
  float3 refracted = normal * refractScale;               // the refraction uses the interpolated normal
  specularLog = XenosMul(g_IceAbsorption.w, specularLog);
  refracted = g_IceRefraction.w * eyeRay + refracted;
  const float refractedLengthSq = dot(refracted, refracted);
  const float3 specular = saturate(exp2(specularLog) * g_IceAbsorption.z);

  // March the refracted ray through the ice height field in field UV units (y scaled by 1/width too).
  float3 p = float3(fieldUv.x, world.y * g_HeightDecode.w, fieldUv.y);
  refracted *= RsqClamped(refractedLengthSq);
  refracted *= g_HeightDecode.w;
  const float3 start = p;
  const float firstStep = XenosMul(g_IceRefraction.z, 1.0 / refracted.y);  // rcp (not clamped)
  p = XenosMul(firstStep, refracted) + p;
  float2 heightUv = 0.0;
  [unroll] for (int step = 0; step < 7; ++step) {
    heightUv = p.xz * g_IceTiling.y;
    const float ground = Sample2D(g_IceHeight, heightUv).x * g_IceRefraction.x + g_IceRefraction.y;
    const float above = p.y > ground ? 1.0 : 0.0;
    p = above * refracted + p;
  }
  // The colour is fetched where the last height test was made (before its step).
  float3 colour = Sample2D(g_IceEarth, heightUv).xyz;

  // Absorption: saturate(c246.x * 2^(distance * c246.y)) toward the deep ice colour.
  const float3 travel = start - p;
  float absorption = sqrt(dot(travel, travel));
  absorption = absorption * g_IceAbsorption.y;
  absorption = exp2(absorption);
  absorption = saturate(g_IceAbsorption.x * absorption);
  colour = saturate(absorption * (g_IceColour.rgb - colour) + colour);
  colour = saturate(colour + specular);
  return float4(colour, alpha);
}

// ---------------------------------------------------------------------------------------------------------------
// Screen mask, terrain draw (VS 0x82BF2454 / PS 0x82BF3F40). Writes x sun shadow, y the same shadow (masked off for
// the terrain draw), z grass length, w dried.

struct MaskInterpolators {
  float4 position : SV_Position;
  float3 world : TEXCOORD0;   // o0: world position
  float4 shadow : TEXCOORD1;  // o1: xy outer cascade UV, zw inner cascade UV (both divided by w)
  float2 fieldUv : TEXCOORD2; // o2: field UV
};

MaskInterpolators TerrainScreenMaskVS(TerrainGridVertex v) {
  TerrainPoint t = TerrainVertexHeight(v.position);
  float4 p = t.world;
  if (max(abs(p.x), abs(p.z)) - g_HeightDecode.z > 0.0) {
    p.y = 0.0;
  } else {
    p.y = t.fieldA.x * g_HeightDecode.x - g_HeightDecode.y;
  }

  MaskInterpolators o;
  o.fieldUv = t.uv;
  o.position = ClipPosition(p);
  o.world = p.xyz;
  const float4 outer = mul(g_ShadowUv1, p);
  o.shadow.xy = outer.xy * RcpClamped(outer.w);
  const float4 inner = mul(g_ShadowUv0, p);
  o.shadow.zw = inner.xy * RcpClamped(inner.w);
  return o;
}

// How much of the shadow shows at a point: at night it fades out within a radius (c255.w) around the cursor (c255.xyz),
// saturate(distance / radius). In the game the vector half of one instruction writes the offset to xyz while its scalar
// half writes 1 / c255.w to y of the same register, and the length is taken afterwards, so y of the offset is replaced
// by 1 / c255.w (the horizontal distance, in effect).
// By day the radius is 0 and the shadow shows whole. The game gets there through 1 / 0 clamped to the largest float,
// squared; a PC driver may give any result for the infinity that makes, and a NaN would take the sun shadow off the
// whole ground, so the day has its own answer here.
float ScreenMaskShadowFade(float3 worldPosition) {
  if (g_ShadowFade.w <= 1e-6) {
    return 1.0;
  }
  const float invFade = 1.0 / g_ShadowFade.w;
  float3 offset = worldPosition - g_ShadowFade.xyz;
  offset.y = invFade;
  return saturate(length(offset) * invFade);
}

// The screen mask shadow term shared by the terrain and perimeter mask pixel shaders (PS 0x82BF3F40, PS 0x82BF3F30):
// shadowUv.xy outer cascade UV, shadowUv.zw inner cascade UV. Returns 0.2 * fade per shadowed tap.
float ScreenMaskShadow(float3 worldPosition, float4 shadowUv) {
  const float4 world = float4(worldPosition, 1.0);

  // The inner cascade when its UV is inside [0, 1], else the outer one: the depth of the point and five taps.
  const float4 outside = saturate(shadowUv.zwzw) - shadowUv.zwzw;
  float depth;
  float centre;
  float4 taps;  // +X, -X, +Y, -Y
  if (dot(outside, outside) == 0.0) {
    depth = dot(world, g_ShadowDepth0);
    centre = Sample2DLevel(g_ShadowMap0, shadowUv.zw, int2(0, 0)).x;
    taps.x = Sample2DLevel(g_ShadowMap0, shadowUv.zw, int2(1, 0)).x;
    taps.y = Sample2DLevel(g_ShadowMap0, shadowUv.zw, int2(-1, 0)).x;
    taps.z = Sample2DLevel(g_ShadowMap0, shadowUv.zw, int2(0, 1)).x;
    taps.w = Sample2DLevel(g_ShadowMap0, shadowUv.zw, int2(0, -1)).x;
  } else {
    depth = dot(world, g_ShadowDepth1);
    centre = Sample2DLevel(g_ShadowMap1, shadowUv.xy, int2(0, 0)).x;
    taps.x = Sample2DLevel(g_ShadowMap1, shadowUv.xy, int2(1, 0)).x;
    taps.y = Sample2DLevel(g_ShadowMap1, shadowUv.xy, int2(-1, 0)).x;
    taps.z = Sample2DLevel(g_ShadowMap1, shadowUv.xy, int2(0, 1)).x;
    taps.w = Sample2DLevel(g_ShadowMap1, shadowUv.xy, int2(0, -1)).x;
  }

  const float fade = ScreenMaskShadowFade(worldPosition);

  // Shadowed taps (the point is deeper than the stored depth), 0.2 each.
  const float4 shadowedTaps = select(depth > taps, 1.0, 0.0);
  const float shadowed = dot(shadowedTaps, shadowedTaps) + (depth > centre ? 1.0 : 0.0);
  const float strength = 0.2 * fade;
  return shadowed * strength;
}

float4 TerrainScreenMaskPS(MaskInterpolators i) : SV_Target0 {
  const float2 grassDried = Sample2D(g_FieldA, i.fieldUv).zy;  // r4.xy: field A blue (grass), green (dried)
  return float4(ScreenMaskShadow(i.world, i.shadow).xx, grassDried);
}

// ---------------------------------------------------------------------------------------------------------------
// Reflection depth, terrain (VS 0x82BF24D4). Unlike the other terrain shaders this one uses a fixed 1/512 for the
// field UV and does not flatten the ground beyond the garden's edge.

// The reflection pass primes its stencil with the ground above the water plane; the game clips with a user clip plane
// (render_SetUserClipPlanes), here a clip distance.
struct ReflectionPrimeOutput {
  float4 position : SV_Position;
  float clip : SV_ClipDistance0;
};

ReflectionPrimeOutput ReflectionPrime(float4 world) {
  ReflectionPrimeOutput o;
  o.position = ClipPosition(world);
  o.clip = dot(world, g_ClipPlane);
  return o;
}

ReflectionPrimeOutput TerrainReflectionDepthVS(TerrainGridVertex v) {
  float4 p = float4(v.position.x, 0.0, v.position.y, 1.0);
  const float2 uv = p.xz * 0.001953125 + 0.5;
  p.y = Sample2DLevel(g_FieldA, uv, int2(0, 0)).x * g_HeightDecode.x - g_HeightDecode.y;
  return ReflectionPrime(p);
}

// ---------------------------------------------------------------------------------------------------------------
// Long grass fins (VS 0x82BF25A4 / PS 0x82BF3FA0)
//
// The fin vertex buffer holds the 129x129 grid twice: indices below g_FinGrid.x are the raised top edge of the fins,
// indices from g_FinGrid.x on are the ground copy (the game fetches index-16641 from the one grid; here the native
// code binds the grid twice in a row so SV_VertexID, the index of the indexed draw, selects the copy the same way).

struct FinVertex {
  float3 position : TEXCOORD0;  // FLOAT3: ground position
  float3 normal : TEXCOORD1;    // DEC3N
  float4 texcoord0 : TEXCOORD2; // UBYTE4N: x * z * 15 raise, z sway amplitude, w brightness (dry palette when 1)
  float2 texcoord1 : TEXCOORD3; // FLOAT16_2: not read
};

struct FinInterpolators {
  float4 position : SV_Position;
  float4 uv : TEXCOORD0;      // o0: xy field UV, z fin texture U (0.1 * x or z), w fin texture V (0 top, 1 ground)
  float4 shadow : TEXCOORD1;  // o1: xy inner cascade UV, zw outer cascade UV
  float4 light : TEXCOORD2;   // o2: x sun N.L, y 1 outside the inner cascade, z brightness-0.999, w top brightening
  float4 world : TEXCOORD3;   // o3: world position after the sway
};

FinInterpolators TerrainLongGrassFinsVS(FinVertex v, uint index : SV_VertexID) {
  const float4 position = float4(v.position, 1.0);
  const float groundCopy = float(index) >= g_FinGrid.x ? 1.0 : 0.0;  // sge r5.x, r0.x, c21.x
  const float raise = 1.0 - groundCopy;                               // r3.y

  FinInterpolators o;
  // Fin texture U runs along the fin: 0.1 x for fins along X (c5.x = 1), 0.1 z for fins along Z (c5.x = -1).
  const float2 alongX = float2(g_FinDirection.x >= 0.0 ? 1.0 : 0.0, -g_FinDirection.x >= 0.0 ? 1.0 : 0.0);
  const float2 u = (position.xz * 0.1) * alongX;
  o.uv.w = 1.0 - raise;
  o.uv.z = u.x + u.y;

  // Raise the top edge by 15 * texcoord.x * texcoord.z and sway it on a circle of radius texcoord.z.
  float4 p;
  p.y = raise * (15.0 * (v.texcoord0.x * v.texcoord0.z)) + position.y;
  p.w = position.w;
  const float amplitude = raise * v.texcoord0.z;
  float phase = (position.x + position.z + g_Wind.x) * 0.1591549431 + 0.5;
  phase = frac(phase) * 6.283185308 - 3.141592654;
  const float2 sway = float2(sin(phase), cos(phase)) * amplitude;
  p.xz = position.xz + sway.yx;

  o.position = ClipPosition(p);
  o.uv.xy = position.xz * g_FinGrid.w + 0.5;
  o.light.x = saturate(dot(v.normal, -g_SunDirection.xyz));
  o.light.w = 0.1 * raise;
  const float2 inner = float2(dot(p, g_ShadowUv0[0]), dot(p, g_ShadowUv0[1]));
  o.shadow = float4(inner, dot(p, g_ShadowUv1[0]), dot(p, g_ShadowUv1[1]));
  const float2 outside = saturate(inner) - inner;
  o.light.z = v.texcoord0.w - 0.999;
  o.light.y = dot(outside, outside) + 0.0 != 0.0 ? 1.0 : 0.0;
  o.world = p;
  return o;
}

// Dry fin palette: grass * kDryFinScale + kDryFinOffset.
static const float3 kDryFinScale = float3(0.6196, 0.5333, 0.4118);   // c12.rgb
static const float3 kDryFinOffset = float3(0.3329, 0.2405, 0.1453);  // c13.rgb

float4 TerrainLongGrassFinsPS(FinInterpolators i) : SV_Target0 {
  // Sun shadow: one tap of the inner cascade when the vertex shader found the point inside it, else the outer one.
  float depth;
  float stored;
  if (i.light.y == 0.0) {
    depth = dot(i.world, g_ShadowDepth0);
    stored = Sample2DLevel(g_ShadowMap0, i.shadow.xy, int2(0, 0)).x;
  } else {
    depth = dot(i.world, g_ShadowDepth1);
    stored = Sample2DLevel(g_ShadowMap1, i.shadow.zw, int2(0, 0)).x;
  }
  const float finAlpha = Sample2D(g_FinAlpha, i.uv.zw).w;
  float3 colour = Sample2D(g_GrassColour, i.uv.xy).xyz;
#if defined(DETIP_GROUND_SURFACES)
  const float3 glow = GrassGlow(kBaseLongGrass, kMapLongGrassGlow, colour, i.uv.xy, saturate(i.light.w * 10.0));
  colour = LongGrassWithSurfaces(colour, i.uv.xy);
#endif

  const float lit = stored > depth ? 1.0 : 0.0;
  if (i.light.z > 0.0) {
    colour = colour * kDryFinScale + kDryFinOffset;
  }
  colour = colour + i.light.w;
  const float sun = i.light.x * lit;
  const float3 light = sun * g_SunColour.rgb + g_Ambient.rgb;
  colour = colour * light;
#if defined(DETIP_GROUND_SURFACES)
  colour += glow;
#endif
  const float alpha = saturate(finAlpha * 3.0);
  if (g_Flags.x & kFlagToneMap) {
    colour = ToneMap(colour);
  }
  if (g_Flags.x & kFlagAlphaTest) {
    clip(alpha - g_AlphaTest.x);
  }
  TerrainAlphaToMask(alpha, i.position.xy);
  return float4(colour, alpha);
}

// ---------------------------------------------------------------------------------------------------------------
// Long grass patch meshes (VS 0x82BF25B4 / PS 0x82BF3FB0, draw D2)
//
// The patch mesh vertex buffer holds n vertices (n = g_PatchCorners.z, record+28) along the ground and the index buffer
// addresses four copies of it: index = corner * n + vertex, corner 0..3 the quad corner. The game fetches vertex
// index - floor(index / n) * n; here the native code binds the record's vertex buffer four times in a row (4n vertices)
// so the input is the same vertex, and SV_VertexID (the index of the indexed draw) gives the corner. Same declaration
// as the fins (0x82BF2CAC), so the vertex is a FinVertex: texcoord0.z the fin height and sway amplitude, texcoord0.w
// the tint weight; texcoord0.x, texcoord0.y and texcoord1 are not read.

// The game's corner table c240..c243, read as (c.z, c.x, c.y) = (top, texture U, texture V before the height scale).
static const float3 kPatchCorner[4] = {
  float3(0.0, 0.0, 1.0),  // c240 = (0, 1, 0, 0): bottom, U 0
  float3(1.0, 0.0, 0.0),  // c241 = (0, 0, 1, 0): top, U 0
  float3(1.0, 1.0, 0.0),  // c242 = (1, 0, 1, 0): top, U 1
  float3(0.0, 1.0, 1.0),  // c243 = (1, 1, 0, 0): bottom, U 1
};

struct PatchInterpolators {
  float4 position : SV_Position;
  float4 uv : TEXCOORD0;      // o0: xy field UV (fixed 1/512), zw fin texture UV (U corner, V corner * height)
  float4 shadow : TEXCOORD1;  // o1: xy inner cascade UV, zw outer cascade UV (both divided by w)
  float4 light : TEXCOORD2;   // o2: x sun N.L, y 1 outside the inner cascade, z tint weight, w top brightening
  float4 world : TEXCOORD3;   // o3: world position after the sway
  float raise : TEXCOORD4;    // o4.x: top * height (0 on the ground corners)
};

PatchInterpolators TerrainLongGrassPatchVS(FinVertex v, uint index : SV_VertexID) {
  // floors r1.x = index / n + 1e-5; movas a0.x, r1.x
  const uint corner = uint(floor(float(index) * g_PatchCorners.y + g_PatchCorners.w));
  const float3 c = kPatchCorner[min(corner, 3u)];
  const float raise = c.x * v.texcoord0.z;  // r3.y

  PatchInterpolators o;
  o.uv.zw = float2(c.y, c.z * v.texcoord0.z);
  float4 p = float4(v.position, 1.0);
  p.y = raise * 15.0 + v.position.y;
  o.raise = raise;

  // Sway the raised corners on a circle of radius raise: x += cos(phase), z += sin(phase).
  float phase = v.position.x + v.position.z;
  phase = phase + g_Wind.x;
  phase = phase * 0.1591549431 + 0.5;
  phase = frac(phase) * 6.283185308 - 3.141592654;
  const float2 sway = float2(sin(phase), cos(phase)) * raise;
  p.z = p.z + sway.x;
  p.x = p.x + sway.y;

  o.position = ClipPosition(p);
  o.uv.xy = v.position.xz * 0.001953125 + 0.5;
  o.light.x = saturate(dot(v.normal, -g_SunDirection.xyz));
  o.light.w = raise * 0.1;
  const float4 inner = mul(g_ShadowUv0, p);
  const float2 innerUv = inner.xy * RcpClamped(inner.w);
  const float4 outer = mul(g_ShadowUv1, p);
  o.shadow = float4(innerUv, outer.xy * RcpClamped(outer.w));
  const float2 outside = saturate(innerUv) - innerUv;
  o.light.y = dot(outside, outside) + 0.0 == 0.0 ? 0.0 : 1.0;
  o.world = p;
  o.light.z = v.texcoord0.w;
  return o;
}

float4 TerrainLongGrassPatchPS(PatchInterpolators i) : SV_Target0 {
  // Sun shadow: one tap of the inner cascade when the vertex shader found the point inside it, else the outer one.
  float depth;
  float stored;
  if (i.light.y == 0.0) {
    depth = dot(i.world, g_ShadowDepth0);
    stored = Sample2DLevel(g_ShadowMap0, i.shadow.xy, int2(0, 0)).x;
  } else {
    depth = dot(i.world, g_ShadowDepth1);
    stored = Sample2DLevel(g_ShadowMap1, i.shadow.zw, int2(0, 0)).x;
  }
  const float finAlpha = Sample2D(g_FinAlpha, i.uv.zw).w;
  float3 grass = Sample2D(g_GrassColour, i.uv.xy).xyz;   // r0
  float3 patch = Sample2D(g_PatchTexture, i.uv.xy).xyz;  // r4

  // The tint weight is texcoord0.w, or 1 - texcoord0.w in scene type 33.
  float tint = i.light.z;
  if (g_PatchTint.x > 0.0) {
    tint = 1.0 - tint;
  }
  const float lit = stored > depth ? 1.0 : 0.0;

  // With a tint: both colours move from the dry grass palette by c252.x (so they become dry grass outside scene type
  // 33 and keep their own colours in it), then the base goes from the grass toward the patch texture by the tint.
  float3 base;
  if (tint > 0.0) {
    const float3 dry = (grass + kDryGrassOffset) * kDryGrassScale;  // c11, c12
    patch = (patch - dry) * g_PatchTint.x + dry;
    grass = (grass - dry) * g_PatchTint.x + dry;
    base = (patch - grass) * tint + grass;
  } else {
    base = grass;
  }
  // Toward the (tinted) grass colour at the tips: saturate(1.8 * raise - 0.3).
  const float tipWeight = saturate(-0.3 + 1.8 * i.raise);
  float3 colour = (grass - base) * tipWeight + base;
#if defined(DETIP_GROUND_SURFACES)
  const float3 glow = GrassGlow(kBaseLongGrass, kMapLongGrassGlow, colour, i.uv.xy, saturate(i.raise));
  colour = LongGrassWithSurfaces(colour, i.uv.xy);
#endif
  colour = colour + i.light.w;
  const float sun = i.light.x * lit;
  const float3 light = sun * g_SunColour.rgb + g_Ambient.rgb;
  colour = colour * light;
#if defined(DETIP_GROUND_SURFACES)
  colour += glow;
#endif
  const float alpha = saturate(finAlpha * 3.0);
  if (g_Flags.x & kFlagToneMap) {
    colour = ToneMap(colour);
  }
  AlphaTest(alpha);
  TerrainAlphaToMask(alpha, i.position.xy);
  return float4(colour, alpha);
}

// ---------------------------------------------------------------------------------------------------------------
// Perimeter meshes: colour (VS 0x82BF2474 / PS 0x82BF3F70, draw D5), screen mask (VS 0x82BF2444 / PS 0x82BF3F30,
// draw M2), reflection stencil prime (VS 0x82BF2484, draw R2).

// Vertex declaration 0x82BF2CB4 (stride 40) in host formats.
struct PerimeterVertex {
  float3 position : TEXCOORD0;   // FLOAT3
  float3 normal : TEXCOORD1;     // DEC3N
  float3 binormal : TEXCOORD2;   // DEC3N: the tangent frame axis paired with the normal map x
  float3 tangent : TEXCOORD3;    // DEC3N: paired with the normal map y
  float texcoord0 : TEXCOORD4;   // FLOAT1: weight of the perimeter textures over the ground ones
  float texcoord1 : TEXCOORD5;   // FLOAT1: grass amount
  float2 texcoord2 : TEXCOORD6;  // FLOAT16_2: material UV
  float4 colour : TEXCOORD7;     // D3DCOLOR: vertex colour
};

// Stale literals the perimeter colour VS reads without defining them: the ground VS (D3) defined c20 = (0, 1, 2, 3)
// and c28 = (0.3, 0.7, 0, 1/3), and nothing rewrites them before D5 (docs/re/terrain_draw.md 8.5).
static const float kStaleC20y = 1.0;
static const float2 kStaleC28xy = float2(0.3, 0.7);

struct PerimeterInterpolators {
  float4 position : SV_Position;
  float4 normal : TEXCOORD0;    // o0: normal; w 1, the fetch's w, which the PS writes to the output alpha
  float3 binormal : TEXCOORD1;  // o1
  float3 tangent : TEXCOORD2;   // o2
  float3 screen : TEXCOORD3;    // o3: screen mask coordinates before the divide (x, y, w)
  float4 world : TEXCOORD4;     // o4: world position, w 1
  float2 uv : TEXCOORD5;        // o5: tiled material UV, texcoord2 * 4
  float4 extra : TEXCOORD6;     // o6: x depth ramp weight (unused by the PS), y 0, z grass amount, w perimeter weight
  float4 colour : TEXCOORD7;    // o7: vertex colour
  float kill : TEXCOORD8;       // the kill export (VertexKill)
};

PerimeterInterpolators TerrainPerimeterVS(PerimeterVertex v) {
  const float4 p = float4(v.position, 1.0);
  PerimeterInterpolators o;
  o.position = ClipPosition(p);

  // Kill (VsExportMode=kill) the vertices outside the square max(|x|, |z|) < c8.x whose grass amount is at least 1.
  const float inside = g_PerimeterKill.x > max(abs(p.x), abs(p.z)) ? 1.0 : 0.0;
  const float keep = inside * 4.0 + (1.0 - v.texcoord1);

  o.normal = float4(v.normal, 1.0);
  o.binormal = v.binormal;
  o.tangent = v.tangent;
  o.world = p;
  o.uv = v.texcoord2 * 4.0;
  o.extra.x = min(min(v.normal.y, kStaleC20y) * -kStaleC28xy.x, kStaleC28xy.y);
  o.extra.y = 0.0;
  o.extra.z = v.texcoord1;
  o.extra.w = v.texcoord0;
  o.colour = v.colour;
  o.screen = mul(g_ScreenProjection, p);
  o.kill = VertexKill(-keep >= 0.0);
  return o;
}

// A perimeter mesh's surface at a pixel, before its light (TerrainPerimeterPS's first part, shared with the deferred
// renderer's fill, TerrainPerimeterGBufferPS).
struct PerimeterSurface {
  float3 albedo;
  float3 n;            // not normalised, as in the game
  float3 view;         // the unit vector to the eye
  float height;        // the blended parallax height: the specular's mask
  float grassAmount;   // removes the specular
  float4 mask;         // the screen mask: x sun shadow, y object occlusion, z grass length, w dried
  float occlusion;
};

PerimeterSurface PerimeterSurfaceOf(PerimeterInterpolators i) {
  const float3 normal = i.normal.xyz;       // r0
  const float3 binormal = i.binormal;       // r1
  const float3 tangent = i.tangent;         // r2
  const float grassAmount = i.extra.z;      // r6.z
  const float perimeterWeight = i.extra.w;  // r6.w

  const float groundHeight = Sample2D(g_ParallaxHeight, i.uv).x;      // r5.z
  const float perimeterHeight = Sample2D(g_PerimeterHeight, i.uv).x;  // r5.w

  // View vector in the tangent frame (binormal, tangent, normal) and in world space.
  const float3 toEye = g_CameraPosition.xyz - i.world.xyz;  // r7
  float3 viewTangent = float3(dot(binormal, toEye), dot(tangent, toEye), dot(normal, toEye));
  viewTangent *= RsqClamped(abs(dot(viewTangent, viewTangent)));
  const float3 view = toEye * RsqClamped(abs(dot(toEye, toEye)));

  // Parallax by the height blended toward the perimeter height map; the blended height is also the specular mask.
  const float height = perimeterWeight * (perimeterHeight - groundHeight) + groundHeight;  // r1.w
  const float parallax = height * 0.02 + -0.01;
  const float2 uv = parallax * viewTangent.xy + i.uv;  // r5.zw
  const float2 uvDx = ddx(uv);
  const float2 uvDy = ddy(uv);
  const float2 screenUv = i.screen.xy * RcpClamped(i.screen.z) + g_ScreenOffset.xy;

  float3 grass = Sample2DBias(g_GrassColour, uv, 2.0).xyz;  // r10
  // Screen mask: x sun shadow, y object occlusion, z grass length, w dried.
  const float4 mask = Sample2D(g_ScreenMask, screenUv);     // r3
  float3 albedo = Sample2D(g_SoilDiffuse, uv).xyz;          // r11
  float2 normalMap = Sample2D(g_SoilNormal, uv).xy;         // r9.xy
  float occlusion = Sample2D(g_Occlusion, uv).x;            // r5.x

  // The perimeter texture set over the ground one by texcoord0. The fetches sit in the branch in the game; gradients
  // taken before the branch keep the same filtering.
  if (perimeterWeight > 0.0) {
    const float3 perimeterColour = Sample2DGrad(g_PerimeterColour, uv, uvDx, uvDy).xyz;
    const float2 perimeterNormal = Sample2DGrad(g_PerimeterNormal, uv, uvDx, uvDy).xy;
    const float perimeterOcclusion = Sample2DGrad(g_PerimeterOcclusion, uv, uvDx, uvDy).x;
    albedo = perimeterWeight * (perimeterColour - albedo) + albedo;
    normalMap = perimeterWeight * (perimeterNormal - normalMap) + normalMap;
    occlusion = perimeterWeight * (perimeterOcclusion - occlusion) + occlusion;
  }

  // The dry grass palette is always taken here: the test is 1 - 0.9 > 0 (r6.w is replaced by 1 before it).
  grass = (grass + kDryGrassOffset) * kDryGrassScale;  // c20, c21
  albedo = (grass - albedo) * grassAmount + albedo;
  albedo = albedo * i.colour.rgb;

  // Normal map (two channels, z = 1 - x*x - y*y without a square root), not normalised after the blend.
  float3 bump;
  bump.xy = normalMap * 2.0 + -1.0;
  bump.z = dot(bump.xy, -bump.xy) + 1.0;
  float3 n = bump.x * binormal;
  n = bump.y * tangent + n;
  n = bump.z * normal + n;

  PerimeterSurface s;
  s.albedo = albedo;
  s.n = n;
  s.view = view;
  s.height = height;
  s.grassAmount = grassAmount;
  s.mask = mask;
  s.occlusion = occlusion;
  return s;
}

float4 TerrainPerimeterPS(PerimeterInterpolators i) : SV_Target0 {
  const PerimeterSurface s = PerimeterSurfaceOf(i);
  const float3 n = s.n;

  // Specular: pow(saturate(R.(-V)), 32), R the sun direction reflected about n, masked by the blended height and
  // removed by the grass amount.
  const float3 sunDirection = g_SunDirection.xyz;
  const float3 reflected = (dot(n, sunDirection) + dot(n, sunDirection)) * n - sunDirection;
  float specular = exp2(log2(abs(saturate(dot(reflected, -s.view)))) * 32.0);
  specular = specular * s.height;
  specular = (0.0 - specular) * s.grassAmount + specular;

  const float4 open = 1.0 - s.mask;  // x unshadowed, y not occluded
  float3 light = saturate(dot(n, -sunDirection)) * open.x;
  light = g_ExtraColour.rgb * saturate(dot(n, -g_ExtraDirection.xyz)) + light;
  specular *= open.x;
  light *= g_SunColour.rgb;  // the second light is scaled by the sun colour too
  light = specular * saturate(g_SunColour.rgb * 2.0) + light;
  light += g_Ambient.rgb;

  float3 colour = s.albedo * light;
  colour *= open.y;
  colour *= s.occlusion;
  if (g_Flags.x & kFlagToneMap) {
    colour = ToneMap(colour);
  }
  KillPrimitive(i.kill);
  return float4(colour, i.normal.w);
}

// The deferred renderer's fill of a perimeter mesh, as the ground's (TerrainGroundGBufferPS): its light is the ground's
// (the lighting pass's GroundLight, the same maths as TerrainPerimeterPS), so it takes the ground's light row. The base
// folds in the mask's object occlusion and the occlusion map; the specular target keeps the specular's strength (the
// blended height off where grass covers) and the screen mask's unshadowed.
// Unlike the colour draw it keeps the triangles the vertex shader kills (outside the garden's square under full grass):
// the console left those to the grass shells' bottom layer, which covers them whole (its alpha is the grass amount, 1
// there), so the picture is the same, and the G-buffer has the land under that grass as it has the garden's ground
// under its own. With the grass off (Grass Layers Off) the land shows instead of the holes the forward path leaves.
GBufferTargets TerrainPerimeterGBufferPS(PerimeterInterpolators i) {
  const PerimeterSurface s = PerimeterSurfaceOf(i);
  const float4 open = 1.0 - s.mask;
  const float length_n = length(s.n);
  GBufferTargets o;
  o.base = float4(s.albedo * open.y * s.occlusion, i.normal.w);
  o.normal = float4(OctahedralEncode(s.n / length_n), length_n, GBufferFlags((g_Flags.x & kFlagToneMap) != 0, g_Deferred.x));
  o.specular = float4((0.0 - s.height) * s.grassAmount + s.height, open.x, 0.0, 0.0);
  o.rim = 0.0;
  o.emissive = 0.0;
  return o;
}

// Screen mask, perimeter meshes. The VS is vs.1.1 text: its rcp is the plain reciprocal, not the clamped one.
struct PerimeterMaskInterpolators {
  float4 position : SV_Position;
  float4 world : TEXCOORD0;   // oT0: xyz world position, w grass amount (texcoord1)
  float4 shadow : TEXCOORD1;  // oT1: xy outer cascade UV, zw inner cascade UV (both divided by w)
  float weight : TEXCOORD2;   // oT2.x: perimeter weight (texcoord0)
};

PerimeterMaskInterpolators TerrainPerimeterMaskVS(PerimeterVertex v) {
  const float4 p = float4(v.position, 1.0);
  PerimeterMaskInterpolators o;
  o.position = ClipPosition(p);
  o.world = float4(v.position, v.texcoord1);
  const float4 outer = mul(g_ShadowUv1, p);  // c4..c7
  o.shadow.xy = outer.xy * (1.0 / outer.w);
  const float4 inner = mul(g_ShadowUv0, p);  // c8..c11
  o.shadow.zw = inner.xy * (1.0 / inner.w);
  o.weight = v.texcoord0;
  return o;
}

// As the terrain mask PS, with z and w from the mesh: z the grass amount (texcoord1), w the perimeter weight
// (texcoord0) where the terrain writes the dried field.
float4 TerrainPerimeterMaskPS(PerimeterMaskInterpolators i) : SV_Target0 {
  return float4(ScreenMaskShadow(i.world.xyz, i.shadow).xx, i.world.w, i.weight);
}

// Reflection stencil prime, perimeter meshes: position only, no pixel shader.
ReflectionPrimeOutput TerrainPerimeterReflectionDepthVS(PerimeterVertex v) { return ReflectionPrime(float4(v.position, 1.0)); }

// ---------------------------------------------------------------------------------------------------------------
// Grass shells (draw D7), one draw per layer L = 0..11 with g_ShellLayer and g_ShellFur for that layer:
//   terrain:   TerrainShellVS with TerrainShellBasePS (L = 0) or TerrainShellPS (L > 0)
//   perimeter: TerrainPerimeterShellVS with TerrainShellBasePS (L = 0) or TerrainPerimeterShellPS (L > 0)

struct ShellInterpolators {
  float4 position : SV_Position;
  float4 uv : TEXCOORD0;      // o0: xy grass colour UV, zw fur UV
  float4 screen : TEXCOORD1;  // o1: xy screen mask coordinates, z 1 above the layer threshold (unused), w sun N.L
  float3 extra : TEXCOORD2;   // o2: x dried - 0.999 or perimeter weight (unused), y grass (unused), z screen mask w
  float kill : TEXCOORD3;     // the kill export (VertexKill)
  // Native, for the improved lighting's point lights (the Lit entries below); the game's entries leave them unread.
  float3 world : TEXCOORD4;   // the layer's point
  float3 normal : TEXCOORD5;  // the ground's normal there
#if defined(DETIP_GROUND_SURFACES)
  // The mods' grass at the layer's height (ShellSurfacesAt).
  float4 tint : TEXCOORD6;
  float3 glow : TEXCOORD7;
#endif
};

// The sway of a layer: sin(phase) with phase from (x + z) * 0.3 + c6.x; scaled by c4.z and added to the UV.
float ShellSway(float2 xz) {
  float phase = (xz.x + xz.y) * 0.3 + g_ShellWind.x;
  phase = phase * 0.1591549431 + 0.5;
  phase = frac(phase) * 6.283185308 - 3.141592654;
  return sin(phase);
}

#if defined(DETIP_GROUND_SURFACES)
// The layer's place among the 11 above the roots, 1 the tips.
float ShellHeight() { return saturate(g_ShellLayer.w * (15.0 / 11.0)); }
#endif

ShellInterpolators TerrainShellVS(TerrainGridVertex v) {
  TerrainPoint t = TerrainVertexHeight(v.position);  // field UV with c240.w, the same 1/width as g_HeightDecode.w
  float4 p = t.world;
  const float4 ax = Sample2DLevel(g_FieldA, t.uv, int2(1, 0));
  const float4 az = Sample2DLevel(g_FieldA, t.uv, int2(0, 1));

  // Height R*72-31 (c240), 0 for the vertex and both neighbours beyond width/2-1 on either axis.
  float2 neighbourHeight;
  if (max(abs(p.x), abs(p.z)) - g_HeightDecode.z > 0.0) {
    p.y = 0.0;
    neighbourHeight = 0.0;
  } else {
    p.y = t.fieldA.x * g_HeightDecode.x - g_HeightDecode.y;
    neighbourHeight = float2(ax.x, az.x) * g_HeightDecode.x - g_HeightDecode.y;
  }

  // Grass: the centre and both neighbours, divided by 3.
  const float grass = ((t.fieldA.z + ax.z) + az.z) * 0.3333333;
  const TerrainFrame f = TerrainNormalFrame(p.xyz, neighbourHeight);

  ShellInterpolators o;
  // The layer surface: the ground point moved along the normal by c4.y.
  const float4 shell = float4(f.normal * g_ShellLayer.y + p.xyz, 1.0);
  o.screen.z = -g_ShellLayer.w > -grass ? 1.0 : 0.0;
  o.position = ClipPosition(shell);

  const float2 uv = ShellSway(p.xz) * g_ShellLayer.z + t.uv;
  const float2 furUv = uv * 6.0;
  o.uv.zw = furUv;
  o.uv.xy = furUv * 0.16666667;
  const float3 screen = mul(g_ScreenProjection, p);  // of the ground point, not the layer point
  o.screen.xy = screen.xy;
  o.extra.z = screen.z;
  o.screen.w = max(dot(f.normal, -g_SunDirection.xyz), 0.0);
  o.extra.x = t.fieldA.y - 0.999;
  o.extra.y = grass;
  // Kill (VsExportMode=kill) the vertices without grass.
  o.kill = VertexKill(grass == 0.0);
  o.world = shell.xyz;
  o.normal = f.normal;
#if defined(DETIP_GROUND_SURFACES)
  ShellSurfacesAt(t.uv, ShellHeight(), o.tint, o.glow);
#endif
  return o;
}

ShellInterpolators TerrainPerimeterShellVS(PerimeterVertex v) {
  const float4 p = float4(v.position, 1.0);
  ShellInterpolators o;
  const float4 shell = float4(v.normal * g_ShellLayer.y + v.position, p.w);
  o.screen.z = -g_ShellLayer.w > -v.texcoord1 ? 1.0 : 0.0;
  o.position = ClipPosition(shell);

  // The grass colour UV is the field UV (literal 1/512) without the sway; the fur UV is the mesh UV with it.
  o.uv.xy = p.xz * 0.001953125 + 0.5;
  o.uv.zw = (ShellSway(p.xz) * g_ShellLayer.z + v.texcoord2) * 6.0;
  const float3 screen = mul(g_ScreenProjection, p);
  o.screen.xy = screen.xy;
  o.extra.z = screen.z;
  o.screen.w = max(dot(v.normal, -g_SunDirection.xyz), 0.0);
  o.extra.x = v.texcoord0;
  o.extra.y = v.texcoord1;
  // Kill (VsExportMode=kill) the vertices without grass.
  o.kill = VertexKill(v.texcoord1 == 0.0);
  o.world = shell.xyz;
  o.normal = v.normal;
#if defined(DETIP_GROUND_SURFACES)
  o.tint = 0.0;  // the mods' grass stays within the garden
  o.glow = 0.0;
#endif
  return o;
}

// Shell light: N.L * (1 - shadow)^2 * sun colour + ambient.
float3 ShellLight(ShellInterpolators i, float unshadowed) {
  float sun = i.screen.w * unshadowed;
  sun = sun * unshadowed;
  return sun * g_SunColour.rgb + g_Ambient.rgb;
}

// The improved lighting's point lights on a shell's point (render_lighting.hlsli PointLightsAt), for the Lit entries the
// deferred renderer's forward step draws the grass with when they are on. The game's own entries never read them.
#if defined(DETIP_GROUND_SURFACES)
DETIP_STORAGE(g_PointLights, 13);  // after the 13 texture slots, all the shells read there
DETIP_STORAGE(g_BounceResult, 14);
#else
DETIP_STORAGE(g_PointLights, 15);  // after the 15 texture slots the shells use; the cube (also 15) only the water reads
DETIP_STORAGE(g_BounceResult, 16);  // the ray traced bounce's result for the fill's pixels (docs/native_sdl_raytracing.md 14)
#endif

float3 ShellPointLights(ShellInterpolators i) {
  return PointLightsAt(g_PointLights, i.position.xy, i.world, normalize(i.normal)) * PointLightsByDay(g_SunColour.rgb);
}

// The ray traced bounce on a layer: the ground's own under it, as the lighting pass added it to the ground the grass
// grows on (render_deferred.hlsl). A layer always stands on the ground, so it is never read from the probes: at the low
// views over the lawn the layers stand well off the ground behind them on the screen, and reading the probes there cost
// milliseconds.
float3 ShellBounce(ShellInterpolators i) {
  return BounceResultAt(g_BounceResult, g_BounceResultSize.xy, i.position.xy).rgb;
}

// The light a shell takes: the game's, and with `lit` the point lights and, on a frame with it, the ray traced bounce
// too (a literal false compiles to the game's).
float3 ShellLightOf(ShellInterpolators i, float unshadowed, bool lit) {
  float3 light = ShellLight(i, unshadowed);
  if (lit) {
    light += ShellPointLights(i);
    if (g_BounceResultSize.x != 0) {
      light += ShellBounce(i);
    }
  }
  return light;
}

// Layer 0, terrain and perimeter: the grass colour toward the tip texture by the dried amount, alpha the grass length.
float4 ShellBase(ShellInterpolators i, bool lit) {
  const float2 screenUv = i.screen.xy * RcpClamped(i.extra.z);
  const float3 game = Sample2DBias(g_GrassColour, i.uv.xy, 2.0).xyz;
  float3 colour = game;  // r0
#if defined(DETIP_GROUND_SURFACES)
  colour = ShellWithTint(game, i.tint);
#endif
  const float4 mask = Sample2D(g_ScreenMask, screenUv);           // r3: x shadow, y occlusion, z grass, w dried
  const float3 tip = Sample2D(g_ShellTip, i.uv.xy).xyz;           // r4

  const float tipWeight = saturate(-0.05 + mask.w);
  colour = (tip - colour) * tipWeight + colour;
  const float2 open = 1.0 - mask.xy;
  colour = colour * open.y;
  colour = colour * ShellLightOf(i, open.x, lit);
#if defined(DETIP_GROUND_SURFACES)
  colour += ShellGlow(game, i.glow, tipWeight);
#endif
  if (g_Flags.x & kFlagToneMap) {
    colour = ToneMapScaleFirst(colour);
  }
  const float alpha = mask.z;
  AlphaTest(alpha);
  KillPrimitive(i.kill);
  return float4(colour, alpha);
}

float4 TerrainShellBasePS(ShellInterpolators i) : SV_Target0 { return ShellBase(i, false); }
float4 TerrainShellBaseLitPS(ShellInterpolators i) : SV_Target0 { return ShellBase(i, true); }

// The shared tail of the layer shaders above 0: brighter by layer, alpha 2 * fur * (1 - occlusion) * grass^2 (not
// saturated), light, tone map. `game` is the game's grass picture there.
float4 ShellLayerColour(ShellInterpolators i, float3 game, float3 colour, float fur, float4 mask, bool lit) {
  colour = 0.05 * g_ShellLayer.w + colour;
  const float2 open = 1.0 - mask.xy;
  float alpha = 2.0 * fur;
  colour = colour * open.y;
  alpha = alpha * open.y;
  alpha = alpha * (mask.z * mask.z);
  colour = colour * ShellLightOf(i, open.x, lit);
#if defined(DETIP_GROUND_SURFACES)
  colour += ShellGlow(game, i.glow, mask.w);
#endif
  if (g_Flags.x & kFlagToneMap) {
    colour = ToneMapScaleFirst(colour);
  }
  AlphaTest(alpha);
  return float4(colour, alpha);
}

// Layers above 0, terrain: the grass colour toward its dry palette by the dried amount.
float4 ShellLayer(ShellInterpolators i, bool lit) {
  const float2 screenUv = i.screen.xy * RcpClamped(i.extra.z);
  const float fur = Sample2D(g_ShellFur, i.uv.zw).w;
  const float3 game = Sample2DBias(g_GrassColour, i.uv.xy, 2.0).xyz;
  float3 grass = game;
#if defined(DETIP_GROUND_SURFACES)
  grass = ShellWithTint(game, i.tint);
#endif
  const float4 mask = Sample2D(g_ScreenMask, screenUv);
  const float3 dry = grass * kDryFinScale + kDryFinOffset;  // c11, c12
  const float3 colour = (dry - grass) * mask.w + grass;
  KillPrimitive(i.kill);
  return ShellLayerColour(i, game, colour, fur, mask, lit);
}

float4 TerrainShellPS(ShellInterpolators i) : SV_Target0 { return ShellLayer(i, false); }
float4 TerrainShellLitPS(ShellInterpolators i) : SV_Target0 { return ShellLayer(i, true); }

// Layers above 0, perimeter: the grass colour toward the record's colour texture by the dried amount, then back toward
// the grass colour by c253.x, which grows with the layer.
float4 PerimeterShellLayer(ShellInterpolators i, bool lit) {
  const float2 screenUv = i.screen.xy * RcpClamped(i.extra.z);
  const float fur = Sample2D(g_ShellFur, i.uv.zw).w;
  const float3 grass = Sample2DBias(g_GrassColour, i.uv.xy, 2.0).xyz;
  const float4 mask = Sample2D(g_ScreenMask, screenUv);
  const float3 tint = Sample2D(g_ShellTip, i.uv.xy).xyz;
  const float driedWeight = saturate(0.0 + mask.w);
  const float3 base = (tint - grass) * driedWeight + grass;
  const float3 colour = (grass - base) * g_ShellPerimeterMix.x + base;
  KillPrimitive(i.kill);
  return ShellLayerColour(i, grass, colour, fur, mask, lit);
}

float4 TerrainPerimeterShellPS(ShellInterpolators i) : SV_Target0 { return PerimeterShellLayer(i, false); }
float4 TerrainPerimeterShellLitPS(ShellInterpolators i) : SV_Target0 { return PerimeterShellLayer(i, true); }

// ---------------------------------------------------------------------------------------------------------------
// Water (VS 0x82BF2564 / PS 0x82BF3FD0, draws W1 and W2): the quad at y = -3 and the water meshes. The VS is vs.1.1
// text.

// Vertex declaration 0x82BF2CA4 (stride 12); the quad of draw W1 uses the same layout.
struct WaterVertex {
  float3 position : TEXCOORD0;  // FLOAT3
};

struct WaterInterpolators {
  float4 position : SV_Position;
  float2 bump0 : TEXCOORD0;   // oT0: first bump map UV
  float2 bump1 : TEXCOORD1;   // oT1: second bump map UV
  float3 world : TEXCOORD2;   // oT2: world position
  float4 screen : TEXCOORD3;  // oT3: screen coordinates before the divide (x, y, w, w)
  float4 clip : TEXCOORD4;    // oT4: the clip position
};

WaterInterpolators TerrainWaterVS(WaterVertex v) {
  const float4 p = float4(v.position, 1.0);
  WaterInterpolators o;
  o.clip = mul(g_ViewProjection, p);
  o.position = PassPosition(o.clip);
  const float4 uv = (p.xz * 0.001953125).xyxy + g_WaterScroll;
  o.bump0 = uv.xy * 8.0;
  o.bump1 = uv.zw * 12.0;
  o.world = v.position;
  o.screen = mul(g_ScreenProjection, p).xyzz;
  return o;
}

// PS c15 is always (0, 0, 0, 0) at the water draws: it would move the reflection vector along the normal.
static const float kWaterReflectionNormalOffset = 0.0;
static const float3 kWaterSceneTint = float3(0.8, 0.95, 0.95);     // c13: refracted scene colour
static const float3 kWaterReflectionTint = float3(0.8, 0.8, 0.9);  // c21: reflection colour

// The light direction reflected about n, against the eye ray, to the power 24 (0 when facing away).
float WaterSpecular(float3 n, float3 lightDirection, float3 eyeRay) {
  const float3 reflected = (2.0 * dot(n, -lightDirection)) * n + lightDirection;
  return max(PowerOrZero(dot(-eyeRay, reflected), 24.0), 0.0);
}

// The glint of one light: (s - c24.x)^2 where s is above c24.x, else 0.
float WaterGlint(float3 n, float3 lightDirection, float3 eyeRay) {
  const float s = WaterSpecular(n, lightDirection, eyeRay);
  const float above = s > g_WaterSpecular.x ? 1.0 : 0.0;
  float g = s * above;
  g = -above * g_WaterSpecular.x + g;
  return g * g;
}

static const int kWaterTraceSteps = 64;
static const int kWaterTraceRefinements = 5;
// How deep a surface of the scene depth counts as, a fraction of its distance (and at least the step that reached it).
static const float kWaterTraceThickness = 0.05;

// A world point's coordinates in the scene colour and depth copies, as the water projects its own.
float2 WaterTraceUv(float3 p) {
  const float3 screen = mul(g_ScreenProjection, float4(p, 1.0));
  return screen.xy / screen.z;
}

float2 WaterCopyUv(float2 uv) { return float2(uv.x, (uv.y + g_WaterAspect.y) * g_WaterAspect.x); }

// The scene depth is stored reversed: its z / w is 1 minus the stored value; the sky is at 1.
float WaterSceneDepth(float2 uv) { return 1.0 - Sample2DLevel(g_SceneDepth, WaterCopyUv(uv), int2(0, 0)).x; }

// Whether a world point lies behind the scene depth at its own screen position.
bool WaterTraceBehind(float3 p) {
  const float4 clip = mul(g_ViewProjection, float4(p, 1.0));
  return clip.z / clip.w > WaterSceneDepth(WaterTraceUv(p));
}

// Halves the interval from a point in front of the scene depth to one behind it, towards where the ray passes behind.
void WaterTraceRefine(inout float3 front, inout float3 behind) {
  [unroll] for (int r = 0; r < kWaterTraceRefinements; ++r) {
    const float3 mid = (front + behind) * 0.5;
    if (WaterTraceBehind(mid)) {
      behind = mid;
    } else {
      front = mid;
    }
  }
}

// The scene colour at a world point, moved by the bump offset, with a confidence that fades at the screen edges and
// towards the end of the march (the step that found it).
float4 WaterTraceColour(float3 p, float2 bumpOffset, int step) {
  const float2 uv = WaterTraceUv(p) + bumpOffset;
  const float edge = saturate(min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y)) * 12.0);
  const float reach = saturate(float(kWaterTraceSteps - step) / 8.0);
  return float4(Sample2DLevel(g_SceneColour, WaterCopyUv(uv), int2(0, 0)).xyz, edge * reach);
}

// The scene's reflection in the water, traced in screen space (native).
// The game draws the mirrored models into the reflection target; natively that target holds only the mirrored sky and
// clouds, and the models come from here: the ray mirrored in the water plane is marched from the water point, each step
// projected as the water's own coordinates are, until it passes behind the scene depth the water already reads, by no
// more than the surface's thickness. The hit returns the scene colour there, moved by the bump offset the game gives its
// reflection lookups, with a confidence in w that fades at the screen edges and towards the end of the march; w is 0
// for a miss and for the sky.
//
// A ray that passes further behind a surface than its thickness goes behind an occluder (a post, a sign, a bamboo
// stalk) and what it would reflect there is hidden from the screen. Should it stay hidden to the end of the march, it
// takes the scene just in front of the occluder's edge, where it went behind, rather than the sky the reflection target
// holds: as a miss those rays drew the sky's bright grey in stripes and blocks the shape of every thin object behind
// the water.
float4 WaterScreenSpaceReflection(float3 origin, float3 direction, float2 bumpOffset) {
  // z / w is a + b / w: the view projection's z row is a times its w row plus b, as for any perspective projection.
  const float3 wRow = g_ViewProjection[3].xyz;
  const float a = dot(g_ViewProjection[2].xyz, wRow) / dot(wRow, wRow);
  const float b = g_ViewProjection[2].w - a * g_ViewProjection[3].w;

  float stepLength = 0.25;  // world units, growing by 10 % a step: about 1100 units in all
  float3 previous = origin;
  float previousW = mul(g_ViewProjection, float4(origin, 1.0)).w;
  bool hidden = false;  // behind an occluder since the step that went behind it
  int hiddenStep = 0;
  float3 hiddenFront = origin, hiddenBehind = origin;
  for (int s = 0; s < kWaterTraceSteps; ++s) {
    const float3 p = previous + direction * stepLength;
    stepLength *= 1.1;
    const float4 clip = mul(g_ViewProjection, float4(p, 1.0));
    const float3 screen = mul(g_ScreenProjection, float4(p, 1.0));
    if (clip.w <= 0.0 || screen.z <= 0.0) {
      break;
    }
    const float2 uv = screen.xy / screen.z;
    if (any(uv < 0.0) || any(uv > 1.0)) {
      break;
    }
    const float sceneDepth = WaterSceneDepth(uv);
    const bool behind = s > 0 && clip.z / clip.w > sceneDepth && sceneDepth < 1.0;
    if (behind) {
      const float depthBehind = clip.w - b / (sceneDepth - a);
      if (depthBehind <= max(clip.w - previousW, clip.w * kWaterTraceThickness)) {
        // The surface lies between the last two points.
        float3 front = previous, hit = p;
        WaterTraceRefine(front, hit);
        return WaterTraceColour(hit, bumpOffset, s);
      }
      if (!hidden) {
        hidden = true;
        hiddenStep = s;
        hiddenFront = previous;
        hiddenBehind = p;
      }
    } else {
      hidden = false;
    }
    previous = p;
    previousW = clip.w;
  }
  if (hidden) {
    WaterTraceRefine(hiddenFront, hiddenBehind);
    return WaterTraceColour(hiddenFront, bumpOffset, hiddenStep);
  }
  return float4(0.0, 0.0, 0.0, 0.0);
}

#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
// The scene's reflection in the water, traced through the ray scene (TerrainWaterRayPS, docs/native_sdl_raytracing.md 16):
// the ray mirrored in the water plane, as the screen space trace marches it. Where what it hits shows on the screen at
// the hit (in front of nothing nearer there), its colour is the screen's, moved by the bump offset the game gives its
// reflection lookups, as the screen space trace returns it; elsewhere (off the screen, or hidden behind something nearer)
// its surface's colour lit by the sun through a shadow ray. w is 1 for a hit and 0 for a miss, which keeps the sky the
// reflection target holds.
float4 WaterRayReflection(float3 origin, float3 direction, float2 bumpOffset) {
  const ReflectHit hit = ReflectTrace(origin, direction, kReflectReach);
  if (!hit.hit) {
    return float4(0.0, 0.0, 0.0, 0.0);
  }
  const float3 p = origin + direction * hit.distance;
  const float3 lit_at = origin + direction * max(hit.distance - 0.05 - 0.002 * hit.distance, 0.0);
  float3 colour = ReflectAlbedo(hit) * ReflectLightAt(lit_at, g_SunDirection.xyz, g_SunColour.rgb, g_Ambient.rgb);

  // The screen's colour where the hit shows there: its depth against the scene depth the water reads (z / w is a + b / w,
  // as WaterScreenSpaceReflection works it out).
  const float4 clip = mul(g_ViewProjection, float4(p, 1.0));
  const float3 screen = mul(g_ScreenProjection, float4(p, 1.0));
  if (clip.w > 0.0 && screen.z > 0.0) {
    const float2 uv = screen.xy / screen.z;
    if (all(uv >= 0.0) && all(uv <= 1.0)) {
      const float3 wRow = g_ViewProjection[3].xyz;
      const float a = dot(g_ViewProjection[2].xyz, wRow) / dot(wRow, wRow);
      const float b = g_ViewProjection[2].w - a * g_ViewProjection[3].w;
      const float sceneDepth = WaterSceneDepth(uv);
      const float sceneW = sceneDepth < 1.0 ? b / (sceneDepth - a) : 1e30;
      if (abs(clip.w - sceneW) <= max(clip.w * kWaterTraceThickness, 0.5)) {
        const float4 shown = WaterTraceColour(p, bumpOffset, 0);
        colour = lerp(colour, shown.xyz, shown.w);
      }
    }
  }
  return float4(colour, 1.0);
}
#endif

// The water's colour (TerrainWaterPS), and with `traced` (a literal: false compiles to the game's) its reflection traced
// through the ray scene in place of the screen space trace (TerrainWaterRayPS).
float4 WaterColour(WaterInterpolators i, bool traced) {
  float3 bump0 = Sample2D(g_WaterBump0, i.bump0).xyz;
  float3 bump1 = Sample2D(g_WaterBump1, i.bump1).xyz;
  const float waterDepth = i.clip.z * RcpClamped(i.clip.w);  // r8.z

  // The two bump maps summed and normalised (tangent space, z up); n is the same in world space (y up).
  bump0 = bump0 * 2.0 + -1.0;
  bump1 = bump1 * 2.0 + -1.0;
  float3 bump = bump1 + bump0;
  bump *= RsqClamped(dot(bump, bump));
  float3 n = bump.xzy;                         // r0
  const float2 refractOffset = bump.xy * 0.1;  // r1.xy

  // Eye ray (camera to point) and its reflection about a softened normal, for the environment cube.
  float3 eyeRay = i.world - g_CameraPosition.xyz;  // r2
  eyeRay *= RsqClamped(dot(eyeRay, eyeRay));
  float3 soft = n * 0.3;
  soft = float3(0.0, 1.0, 0.0) * 0.7 + soft;
  soft *= RsqClamped(dot(soft, soft));
  const float eyeDotSoft = dot(eyeRay, soft);
  float3 reflected = -(eyeDotSoft + eyeDotSoft) * soft + eyeRay;
  reflected *= RsqClamped(dot(reflected, reflected));
  reflected = soft * kWaterReflectionNormalOffset + reflected;
  // The game's cube / rcp / mad 1.5 / tfetchCube sequence is a cube map fetch along this direction.
  const float4 environment = SampleCube(g_EnvironmentCube, reflected);  // r6

  // Fresnel: Schlick with F0 0.02037, then min(1 - (1 - F)^4, 0.5).
  const float facing = saturate(dot(n, -eyeRay));
  const float k = 1.0 - facing;
  float k5 = k * k;
  k5 = k5 * k5;
  k5 = k5 * k;
  float fresnel = 0.97963 * k5 + 0.02037;
  fresnel = 1.0 - fresnel;
  fresnel = fresnel * fresnel;
  fresnel = fresnel * fresnel;
  fresnel = min(1.0 - fresnel, 0.5);

  // Sun specular: 0.4 * the specular of the bump normal, plus the glints of the sun and the second light with the
  // normal's y scaled by c24.z (a rougher normal), renormalised.
  float glint = 0.4 * WaterSpecular(n, g_SunDirection.xyz, eyeRay);
  n.y = g_WaterSpecular.z * n.y;
  n *= RsqClamped(dot(n, n));
  glint = WaterGlint(n, g_SunDirection.xyz, eyeRay) * g_WaterSpecular.y + glint;
  glint = WaterGlint(n, g_ExtraDirection.xyz, eyeRay) * g_WaterSpecular.y + glint;

  // Screen coordinates, refracted by the bump and folded at u = 0.5 so the scene is read from the pixel's own half of
  // the screen: on the left half both lookups fold, on the right half only the scene lookups.
  const float2 screenUv = i.screen.xy * RcpClamped(i.screen.w);                // r1.xy
  float2 reflectionUv = i.screen.xy * RcpClamped(i.screen.w) + refractOffset;  // r4.xy
  const float fromCentre = 0.5 - reflectionUv.x;                               // r0.y
  float2 sceneUv;                                                              // r9.xy
  if (screenUv.x - 0.5 >= 0.0) {
    sceneUv = float2(0.5 + abs(fromCentre), reflectionUv.y);
  } else {
    reflectionUv.x = 0.5 - abs(fromCentre);
    sceneUv = reflectionUv;
  }
  sceneUv.y = (sceneUv.y + g_WaterAspect.y) * g_WaterAspect.x;

  float3 scene = Sample2DLevel(g_SceneColourPoint, sceneUv, int2(0, 0)).xyz;  // r0
  const float sceneDepth = Sample2DLevel(g_SceneDepth, sceneUv, int2(0, 0)).x;  // r8.x
  const float4 tap00 = Sample2DLevel(g_Reflection, reflectionUv, int2(0, 0));
  const float4 tap10 = Sample2DLevel(g_Reflection, reflectionUv, int2(1, 0));
  const float4 tap11 = Sample2DLevel(g_Reflection, reflectionUv, int2(1, 1));
  const float4 tap01 = Sample2DLevel(g_Reflection, reflectionUv, int2(0, 1));
  // Four tap box of the reflection; w is minus the smallest alpha of the four.
  float4 reflection;
  reflection.xyz = (((tap01.xyz + tap00.xyz) + tap10.xyz) + tap11.xyz) * 0.25;
  reflection.w = max(max(-tap10.w, -tap11.w), max(-tap01.w, -tap00.w));

  // Unless (1 - scene depth) - water depth > 0 at the refracted point, read both at the unrefracted coordinates
  // instead: the scene through its linear sampler, the reflection as one tap with its own alpha.
  if (!((1.0 - sceneDepth) - waterDepth > 0.0)) {
    scene = Sample2DLevel(g_SceneColour, screenUv, int2(0, 0)).xyz;
    reflection = Sample2DLevel(g_Reflection, screenUv, int2(0, 0));
  }

  // Natively traced models, over what the reflection target holds (the sky): where the trace hits, the models count as
  // reflected (a positive alpha, as the game's model pixels write).
  const float3 mirrorRay = float3(eyeRay.x, -eyeRay.y, eyeRay.z);
#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
  if (traced) {
    const float4 rayTraced = WaterRayReflection(i.world + mirrorRay * 0.05, mirrorRay, refractOffset);
    if (g_Flags.x & kFlagReflectView) {
      return float4(rayTraced.w > 0.0 ? rayTraced.xyz : float3(0.0, 0.0, 1.0), 1.0);
    }
    if (rayTraced.w > 0.0) {
      reflection.xyz = rayTraced.xyz;
      reflection.w = -1.0;
    }
  } else
#endif
  if (g_Flags.x & kFlagScreenSpaceReflection) {
    const float4 screenTraced = WaterScreenSpaceReflection(i.world + mirrorRay * 0.05, mirrorRay, refractOffset);
    if (screenTraced.w > 0.0) {
      reflection.xyz = lerp(reflection.xyz, screenTraced.xyz, screenTraced.w);
      reflection.w = -1.0;
    }
  }

  scene = scene * kWaterSceneTint;
  // The environment at half strength. The reflection replaces it where the cube's alpha is 0 and where every
  // reflection tap has a positive alpha (w < 0 above); elsewhere the environment goes over the reflection by
  // min(cube alpha, 0.5).
  float3 mirror = environment.xyz * 0.5;
  if (environment.w == 0.0) {
    mirror = reflection.xyz;
  }
  const float environmentWeight = min(environment.w, 0.5);
  if (-reflection.w > 0.0) {
    mirror = reflection.xyz;
  } else {
    mirror = (mirror - reflection.xyz) * environmentWeight + reflection.xyz;
  }
  mirror = mirror * kWaterReflectionTint;
  float3 colour = (mirror - scene) * fresnel + scene;
  colour = g_SunColour.rgb * glint + colour;
  return float4(colour, 1.0);
}

float4 TerrainWaterPS(WaterInterpolators i) : SV_Target0 { return WaterColour(i, false); }

#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
float4 TerrainWaterRayPS(WaterInterpolators i) : SV_Target0 { return WaterColour(i, true); }
#endif
