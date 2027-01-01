// The models' shaders (models/model_work.h), after the old game's native_model.hlsl: the game's one material system as a
// single shader with switches (docs/re/shaders.md 5 and 6, docs/re/material_table.md): the lighting core every lit model
// material shares, from the decompiled dual shadow technique, and each texture role of the material table, set per draw.
//
// Resources (render_slots.hlsli): the constants at uniform slot 0 of both stages, the bones at vertex slot 1; the draw's textures at fragment
// slots 0 to 7, each role's in the slot kRoleSlots gives it; the sun's shadow maps
// at 8 and 9, the environment cube at 10, a room's projected light textures at 11 and 12 and its cube shadow map at 13;
// the blend shape targets' deltas as storage buffers 0 to 7 of the vertex stage.
//
// Matrices are the game's: D3DX style row vectors (v * M), uploaded as stored. Bones are the rows ndRigidIndex writes
// (docs/re/models.md 6.1): rows 3k to 3k + 2 hold the first three columns of bone k's matrix.
//
// A model is lit by the sun (with the sky's light and the dual shadow of draw mode 2) or, in a room, by the room's
// point lights (draw modes 5 and 6, RoomLight below). Not brought over: the tessellated surfaces' displacement, and the
// old game's mod materials and native lights.
//
// render_model_pattern.hlsl includes this file with DETIP_MODEL_PATTERN defined and draws a pinata in a pattern's colours (a
// mod's custom variant, docs/native_fabric_variants.md 4). The parts it adds here are left out of the game's own entries
// before they are compiled, so those stay byte for byte what they are without them. render_model_coat.hlsl does the same
// with DETIP_MODEL_COAT for a model in a mod's coat (the same document, 16.3), and render_model_plain.hlsl with
// DETIP_MODEL_PLAIN for a plain draw, which leaves parts out.

#include "render_alpha_to_mask.hlsli"
#include "render_clip_planes.hlsli"
#include "render_gbuffer.hlsli"
#include "render_lighting.hlsli"
#include "render_ray_bounce_common.hlsli"
#include "render_ray_read.hlsli"

#define DETIP_SLOT_COUNT 8
#include "render_slot_select.hlsli"
#if defined(DETIP_MODEL_PLAIN)
static const bool kPlain = true;  // no alpha test, no clip planes, the sun alone, no grayscale remap (render_model_plain.hlsl)
#else
static const bool kPlain = false;
#endif
#if defined(DETIP_MODEL_PATTERN)
#include "render_model_pattern.hlsli"
#endif
#if defined(DETIP_MODEL_COAT)
#include "render_model_coat.hlsli"
#endif

DETIP_TEXTURE(Texture2D<float4>, g_InnerShadowMap, 8);
DETIP_TEXTURE(Texture2D<float4>, g_OuterShadowMap, 9);
DETIP_TEXTURE(TextureCube<float4>, g_EnvironmentCube, 10);
DETIP_TEXTURE(Texture2D<float4>, g_Projector0, 11);  // a room's projected light textures
DETIP_TEXTURE(Texture2D<float4>, g_Projector1, 12);
DETIP_TEXTURE(Texture2D<float4>, g_CubeShadowMap, 13);  // mode 5's second light's cube shadow, its faces side by side
DETIP_TEXTURE(TextureCube<float4>, g_GoboCube, 14);      // mode 5's second light's gobo when it is a cube texture

// ModelRayPS: the ray traced bounce's probes and the fill's result (docs/native_sdl_raytracing.md 14), and the ray traced
// lighting's history (15), after the fragment stage's 15 textures. A buffer the frame does not have is stood in for by
// one it does; g_RayLight.z says which are read.
DETIP_STORAGE(g_BounceProbes, 15);
DETIP_STORAGE(g_BounceResult, 16);
DETIP_STORAGE(g_RayHistory, 17);

// ModelReflectPS and ModelGBufferReflectPS, built only with ray queries (docs/native_sdl_raytracing.md 16): the ray
// scene's texture array after the 15 textures, its material rows and triangle UVs after it, and the top level structure.
#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
DETIP_TEXTURE(Texture2DArray<float4>, g_RayAtlas, 15);
DETIP_STORAGE(g_RayMaterials, 16);
DETIP_STORAGE(g_RayUvs, 17);
[[vk::binding(18, 2)]] RaytracingAccelerationStructure g_Scene : register(t18, space2);
#endif

DETIP_STORAGE(g_Deltas0, 0);
DETIP_STORAGE(g_Deltas1, 1);
DETIP_STORAGE(g_Deltas2, 2);
DETIP_STORAGE(g_Deltas3, 3);
DETIP_STORAGE(g_Deltas4, 4);
DETIP_STORAGE(g_Deltas5, 5);
DETIP_STORAGE(g_Deltas6, 6);
DETIP_STORAGE(g_Deltas7, 7);

static const uint kMaxBones = 80;   // models/model_work.h
static const uint kBoneGroups = 3;  // models/model_vertex.h

// ModelSkinning.
static const uint kSkinRigid = 1;
static const uint kSkinWeighted = 2;
static const uint kSkinWeightedDirect = 3;

// kModelFlag* bits (models/model_work.h).
static const uint kFlagToneMap = 1;
static const uint kFlagShadowFade = 2;
static const uint kFlagReversedDepth = 4;
static const uint kFlagDualShadow = 8;
static const uint kFlagSpot = kRoomSpot;  // the room's bits (16 to 512, and 4096): render_lighting.hlsli
static const uint kFlagDualSpot = kRoomDualSpot;
static const uint kFlagSingleShadow = 1024;  // draw mode 1: the sun's shadow in one map (the inner rows)
static const uint kFlagPinata = 2048;        // native: a pinata's model (Paper Light), not a garden prop that skins alike
static const uint kFlagEmitsAlbedo = 16384;  // native: the white light test's emitter, glowing in its albedo's colours
static const uint kFlagGlowsOwn = 32768;     // native: glows in its own colour (the cursor's tops under Ray Traced Lights)
static const uint kFlagSelfLit = 65536;      // native: the emissive is the game's self lighting, not a glow
static const float kOwnGlow = 0.6;           // and how much (models/model_work.h kOwnGlow)

// MaterialFeature and AlphaSource (models/model_materials.h).
static const uint kFeatureEnvCube = 8;
static const uint kFeatureFurShell = 64;
static const uint kFeatureGrayscale = 128;  // the shader has the grayscale remap (PS b0, docs/re/shaders.md 5.10)
static const uint kFeatureSpecular = 256;   // the shader adds the sun's specular (many pinata shaders have none)
static const uint kAlphaColour0 = 1;
static const uint kAlphaMaskZ = 2;
static const uint kAlphaConstant = 3;
static const uint kAlphaAlbedoTimesColour0 = 5;
static const uint kAlphaMaskTimesColour0 = 6;
static const uint kAlphaMaskX = 7;
static const uint kAlphaEmissive = 8;  // the emissive texture's w

// PixelMaterial::factors: bit source * 4 + product (sources colour 0, colour 1, specular scale).
static const uint kProductLit = 0;
static const uint kProductSpecular = 1;
static const uint kProductRamp = 2;
static const uint kProductUnlit = 3;

// kMaterial* bits (models/model_work.h).
static const uint kMaterialEnvironment = 1;     // PS b1: the instance reflects the environment
static const uint kMaterialDisplacement = 2;    // the draw has colour displacement rows
static const uint kMaterialAlbedoSpecular = 4;  // the albedo multiplies the specular too (and the environment with it)

// ModelRole.
static const uint kRoleAlbedo = 0;
static const uint kRoleNormal = 1;
static const uint kRoleRamp = 2;
static const uint kRoleEnvCube = 3;
static const uint kRoleUv1Multiply = 4;
static const uint kRoleColourMultiply = 5;
static const uint kRoleSpecularMask = 6;
static const uint kRoleEmissive = 7;
static const uint kRoleAlphaMask = 8;
static const uint kRoleAlbedoMultiply = 9;
static const uint kRoleAlbedoLayer = 10;
static const uint kRoleRampMask = 11;
static const uint kRoleFurMask = 12;
static const uint kRoleFurRoot = 13;
static const uint kRoleFurTip = 14;
static const uint kRoleFurLength = 15;
static const uint kRoleAlbedoLayer2 = 16;
static const uint kRoleLayerOther = 17;
static const uint kRoleLayerOther2 = 18;
static const uint kRoleEnvMask = 19;
static const uint kRoleCount = 20;

// The slot of each role's texture (models/model_work.h kModelRoleSlots): known here, so each fetch compiles to that one
// texture and not to a switch over the eight, which a phone's GPU pays for at every fetch.
static const uint kRoleSlots[kRoleCount] = {0, 1, 3, 10, 2, 2, 4, 2, 5, 6, 5, 5, 0, 1, 2, 4, 3, 7, 4, 5};

// The albedo layers' blend bits (layer_blend, models/model_materials.h).
static const uint kLayerOwn = 2;       // its own channel, bits 2 and 3
static const uint kLayerOther = 16;    // the other texture's channel, bits 5 and 6
static const uint kLayerColour0X = 128;
static const uint kLayerColour0W = 256;

// ModelConstants (models/model_work.h), row for row, at uniform slot 0 of both stages.
DETIP_UNIFORMS(ModelConstants, 0) {
  row_major float4x4 g_WorldViewProjection;
  row_major float4x4 g_World;
  row_major float4x4 g_InnerShadow;  // world to the inner sun shadow map's texture space
  row_major float4x4 g_OuterShadow;
  float4 g_InnerDepth;       // the depth in the inner shadow map: dot(world, xyz) + w
  float4 g_OuterDepth;
  float4 g_InnerDepthW;      // a spot light's depth is perspective: the depth row over this row
  float4 g_OuterDepthW;
  float4 g_LightColour[2];   // a room's two point lights: colour times intensity, w the intensity
  float4 g_LightPosition[2]; // and where they are, w the reach (0.8 times the radius)
  float4 g_SecondOrientation[3];  // mode 5: the second light's orientation rows, its gobo's lookup
  float4 g_UnitLightPosition;     // mode 5: where that lookup measures from
  float4 g_SunDirection;     // the way the light travels
  float4 g_SunColour;
  float4 g_Ambient;
  float4 g_CameraPosition;
  float4 g_ExtraColour;      // the light from the sun's other side: its direction mirrored in x and z
  float4 g_SolidColour;
  float4 g_Displacement[3];  // colour displacement: offset, gain, velvet gain
  float4 g_BlendWeights[2];  // the eight blend shape targets' weights
  float4 g_UvAnimation[8];   // per UV set, the u and v rows it is moved by
  float4 g_Fur;              // x the shell's offset along the normal, y -1 the base draw or 1 a shell, z root to tip, w its share of the way to the simulated tip (c5.y)
  float4 g_Grayscale;        // x the saturation kept, y the solid cutoff, z 1 when on, w native: a glowing sign's icon's night glow share
  float4 g_ClipPlanes[4];    // the user clip planes in clip space, before the reversed depth
  uint4 g_ClipControl;       // x the planes switched on, a bit each
  uint4 g_Flags;             // x ModelSkinning, y the kFlag* bits, z the alpha test's reference (float bits), w the depth pass' alpha test channel
  uint4 g_Material;          // x MaterialFeature bits, y AlphaSource, z the factor bits, w the kMaterial* bits
  uint4 g_Skin;              // x the palette's first register, y the bone influences, z, w the layers' blend bits
  uint4 g_AlphaToMask;       // x the alpha to mask mode, y its offsets byte
  uint4 g_Roles[kRoleCount];  // the renderer's, unused, UV set, 1 when bound
  row_major float4x4 g_InvWorld;  // the world back to the model's space (invmodelbasismatrix), for the fur's tips
  uint4 g_Deferred;               // x the deferred renderer's light row for the G-buffer fill (ModelGBufferPS)
  int4 g_BounceCell;              // ModelRayPS: the bounce's grid (render_ray_bounce_common.hlsli BounceGrid), its first cell
  uint4 g_BounceSize;             // its size
  float4 g_BounceGrid;            // x the spacing, y the offset off the surface in cells, z the bounce's strength, w the glow's
  float4 g_BounceCamera;          // xyz the camera the fill's result measured its distances from
  uint4 g_BounceResultSize;       // xy the result's size
  uint4 g_RayLight;               // ModelRayPS: xy the ray traced lighting's history's size, z kRayForward*, w the occlusion's strength (100 the house style's)
  float4 g_RayCamera;             // xyz the camera the history measured its distances from, w Soft Shadows' strength (its sky fill)
};

// A skinned draw's palette, at vertex uniform slot 1 (kept apart: one block stays within the 4 KB every backend binds).
DETIP_UNIFORMS(ModelBones, 1) {
  float4 g_Bones[kMaxBones * 3];
};

// NativeVertex (models/model_vertex.h) as the pipeline reads it (model_work_frame.cpp): thirteen attributes, the bone
// indices' twelve bytes as three words.
struct ModelVertex {
  float3 position : TEXCOORD0;
  float3 normal : TEXCOORD1;
  float3 tangent : TEXCOORD2;
  float3 binormal : TEXCOORD3;
  float4 uv[2] : TEXCOORD4;                          // UV sets 0 and 1, then 2 and 3
  uint3 bone_indices : TEXCOORD6;                    // a byte each, groups of 4 influences
  float4 bone_weights[kBoneGroups] : TEXCOORD7;
  float2 specular : TEXCOORD10;                      // x the exponent, y the scale
  float4 colour[2] : TEXCOORD11;
  uint vertex : SV_VertexID;                         // where its blend shape deltas are
};

struct ModelInterpolators {
  float4 position : SV_Position;
  float4 clip : DETIP_CLIP_DISTANCES;  // the user clip planes, kept where at or above 0
  float4 world : TEXCOORD0;  // xyz the world position, w the specular exponent
  float3 normal : NORMAL0;
  float3 tangent : TANGENT0;
  float3 binormal : BINORMAL0;
  float4 shadow_outer : TEXCOORD1;  // the point in the outer map's (or a room's second spot's) projective space
  float4 shadow_inner : TEXCOORD5;  // in the inner map's (or a room's first spot's)
  float4 uv01 : TEXCOORD2;
  float4 uv23 : TEXCOORD3;
  float4 colour0 : COLOR0;
  float4 colour1 : COLOR1;
  float specular_scale : TEXCOORD4;
};

// Vertex stage.

float3x4 Bone(uint index) {
  const uint row = min(index, kMaxBones - 1) * 3;
  return float3x4(g_Bones[row], g_Bones[row + 1], g_Bones[row + 2]);
}

// The vertex's skinning matrix: the identity, the rigid bone, or the weighted palette. Only the influences the game's
// shader sums are read: the weights beyond them are fetch defaults.
float3x4 SkinMatrix(ModelVertex v) {
  float3x4 skin = float3x4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0);
  if (g_Flags.x == kSkinRigid) {
    skin = Bone(0);
  } else if (g_Flags.x == kSkinWeighted || g_Flags.x == kSkinWeightedDirect) {
    const uint influences = g_Skin.y ? min(g_Skin.y, kBoneGroups * 4) : 4u;
    skin = (float3x4)0;
    [unroll] for (uint i = 0; i < kBoneGroups * 4; ++i) {
      if (i < influences) {
        // Direct addressing: the index is the palette register itself, three per bone from the first one.
        const uint index = (v.bone_indices[i / 4] >> (8 * (i % 4))) & 0xFFu;
        skin += Bone(g_Flags.x == kSkinWeightedDirect ? (index - g_Skin.x) / 3 : index) * v.bone_weights[i / 4][i % 4];
      }
    }
  }
  return skin;
}

// A blend shape target's delta for the vertex: a float3 a vertex.
float3 Delta(ByteAddressBuffer deltas, uint vertex) {
  return asfloat(deltas.Load3(vertex * 12));
}

// Blend shapes move the position before skinning, each target weighted (c6, c7 in the game's shaders).
float3 BlendOffset(uint vertex) {
  float3 offset = Delta(g_Deltas0, vertex) * g_BlendWeights[0].x + Delta(g_Deltas1, vertex) * g_BlendWeights[0].y + Delta(g_Deltas2, vertex) * g_BlendWeights[0].z;
  offset += Delta(g_Deltas3, vertex) * g_BlendWeights[0].w + Delta(g_Deltas4, vertex) * g_BlendWeights[1].x + Delta(g_Deltas5, vertex) * g_BlendWeights[1].y + Delta(g_Deltas6, vertex) * g_BlendWeights[1].z + Delta(g_Deltas7, vertex) * g_BlendWeights[1].w;
  return offset;
}

// The skinned model space position. Fur shells sit along the vertex normal (as stored, not renormalised), before
// skinning, as the game's fur shaders place them while the simulated tips are not valid.
float3 SkinnedPosition(ModelVertex v, float3x4 skin, float3 offset) {
  return mul(skin, float4(v.position + offset + v.normal * g_Fur.x, 1.0));
}

// The fur's simulated tip of the vertex (render_fur_physics.hlsl), in the world: at vertex buffer 1, for the draws of a
// fur whose physics prepass ran this tick (the game's VS b0).
struct FurTip {
  float4 world : TEXCOORD13;
};

// With valid tips a shell sits its share of the way from the skinned root to the tip, brought back into the model's
// space (the game's lit fur shaders under b0); there is no offset along the normal then.
float3 FurShellPosition(ModelVertex v, float3x4 skin, float3 offset, FurTip tip) {
  const float3 root = mul(skin, float4(v.position + offset, 1.0));
  return lerp(root, mul(float4(tip.world.xyz, 1.0), g_InvWorld).xyz, g_Fur.w);
}

float4 ClipPosition(float3 position) {
  float4 clip = mul(float4(position, 1.0), g_WorldViewProjection);
  if (g_Flags.y & kFlagReversedDepth) {
    clip.z = clip.w - clip.z;  // the main scene's reversed depth: 1 near, 0 far
  }
  return clip;
}

// The distance to each user clip plane that is on, of the position in the game's clip space (the planes were made for
// its depth, so the reversal is undone first); 1 for a plane that is off.
float4 ClipDistances(float4 clip) {
  if (g_Flags.y & kFlagReversedDepth) {
    clip.z = clip.w - clip.z;
  }
  float4 distances = 1.0;
  [unroll] for (uint i = 0; i < 4; ++i) {
    if (g_ClipControl.x & (1u << i)) {
      distances[i] = dot(g_ClipPlanes[i], clip);
    }
  }
  return distances;
}

// A UV set through its UV animation rows (scrolling and rotation about a pivot).
float2 AnimatedUv(uint set, float2 uv) {
  const float4 u = g_UvAnimation[set * 2], v = g_UvAnimation[set * 2 + 1];
  return float2(dot(uv, u.xy) + u.z, dot(uv, v.xy) + v.z);
}

ModelInterpolators ModelVertexStage(ModelVertex v, float3 offset, bool tips, FurTip tip) {
  const float3x4 skin = SkinMatrix(v);
  const float3 position = tips ? FurShellPosition(v, skin, offset, tip) : SkinnedPosition(v, skin, offset);
  ModelInterpolators o;
  o.position = ClipPosition(position);
  o.clip = ClipDistances(o.position);
  const float3 world = mul(float4(position, 1.0), g_World).xyz;
  // Some meshes store an infinite exponent (the arctic bird's eyes and feet). Xenos interpolates it without harm; a host
  // GPU interpolates inf into NaN, which turns the whole surface black. The largest half float keeps the same result.
  o.world = float4(world, min(v.specular.x, 65504.0));
  o.normal = mul(mul((float3x3)skin, v.normal), (float3x3)g_World);
  o.tangent = mul(mul((float3x3)skin, v.tangent), (float3x3)g_World);
  o.binormal = mul(mul((float3x3)skin, v.binormal), (float3x3)g_World);
  // Divided per pixel: a spot light's projection is a perspective one (the sun's has a w of 1).
  o.shadow_outer = mul(float4(world, 1.0), g_OuterShadow);
  o.shadow_inner = mul(float4(world, 1.0), g_InnerShadow);
  o.uv01 = float4(AnimatedUv(0, v.uv[0].xy), AnimatedUv(1, v.uv[0].zw));
  o.uv23 = float4(AnimatedUv(2, v.uv[1].xy), AnimatedUv(3, v.uv[1].zw));
  o.colour0 = v.colour[0];
  o.colour1 = v.colour[1];
  o.specular_scale = v.specular.y;
  return o;
}

static const FurTip kNoTip = (FurTip)0;

ModelInterpolators ModelVS(ModelVertex v) { return ModelVertexStage(v, 0.0, false, kNoTip); }

ModelInterpolators ModelBlendVS(ModelVertex v) { return ModelVertexStage(v, BlendOffset(v.vertex), false, kNoTip); }

// A fur's draws with its simulated tips.
ModelInterpolators ModelFurVS(ModelVertex v, FurTip tip) { return ModelVertexStage(v, 0.0, true, tip); }

ModelInterpolators ModelBlendFurVS(ModelVertex v, FurTip tip) { return ModelVertexStage(v, BlendOffset(v.vertex), true, tip); }

// Textures.

bool Bound(uint role) { return g_Roles[role].w != 0; }

float2 UvOf(float4 uv01, float4 uv23, uint set) {
  return set == 0 ? uv01.xy : set == 1 ? uv01.zw : set == 2 ? uv23.xy : uv23.zw;
}

float4 SampleRole(ModelInterpolators i, uint role) {
  return SampleSlot(kRoleSlots[role], UvOf(i.uv01, i.uv23, g_Roles[role].z));
}

// The grayscale remap (PS b0, docs/re/shaders.md 5.10), on when the material has it and the instance turns it on.
bool Grayscale() { return !kPlain && (g_Material.x & kFeatureGrayscale) && g_Grayscale.z != 0.0; }

// A colour toward its grey (the mean of its channels) by the saturation kept: the specular and rim terms.
float3 Desaturate(float3 c) {
  const float grey = dot(c, 0.3333333134651184);
  return lerp(grey.xxx, c, g_Grayscale.x);
}

// The interpolated factors the material multiplies into a product of its colour (vertex colours, specular scale). On
// fur the lit product's colour 0 is already in the root colour (ModelPS).
float3 Factors(ModelInterpolators i, uint product) {
  const uint bits = g_Material.z;
  const bool fur_root = product == kProductLit && (g_Material.x & kFeatureFurShell) != 0;
  float3 f = 1.0;
  if ((bits & (1u << product)) && !fur_root) f *= i.colour0.rgb;
  if (bits & (1u << (4 + product))) f *= i.colour1.rgb;
  if (bits & (1u << (8 + product))) f *= i.specular_scale;
  return f;
}

// The emissive texture's colour. Native: grey like the model's other colours where the wild colouring greys it, so a wild
// pinata has no pattern glowing in its resident's colours.
float3 Emissive(ModelInterpolators i) {
#if defined(DETIP_MODEL_PATTERN)
  const float3 emissive = SampleRole(i, kRoleEmissive).rgb * Factors(i, kProductUnlit) * g_PatternLook.y;
#else
  const float3 emissive = SampleRole(i, kRoleEmissive).rgb * Factors(i, kProductUnlit);
#endif
  return Grayscale() ? Desaturate(emissive) : emissive;
}

#if defined(DETIP_MODEL_PATTERN)
// The colour the pattern gives the point, the pinata's own being `own`: its part's, blended between texels but for a fur's
// shells, whose edges do not show, with the face over it.
float3 PatternOver(ModelInterpolators i, float3 own) {
  const float2 uv = UvOf(i.uv01, i.uv23, g_PatternTexture.y);
  ReadPattern(uv, (g_Material.x & kFeatureFurShell) == 0 || g_Fur.y <= 0.0);
  return PatternFace(patternPart, own, uv);
}
#endif

// The factors that scale both the lit and the specular products: they scale the environment reflection too.
float3 SharedFactors(ModelInterpolators i) {
  const uint bits = g_Material.z;
  float3 f = 1.0;
  if ((bits & (1u << kProductLit)) && (bits & (1u << kProductSpecular))) f *= i.colour0.rgb;
  if ((bits & (1u << (4 + kProductLit))) && (bits & (1u << (4 + kProductSpecular)))) f *= i.colour1.rgb;
  if ((bits & (1u << (8 + kProductLit))) && (bits & (1u << (8 + kProductSpecular)))) f *= i.specular_scale;
  return f;
}

// An albedo layer over the colour below, lerped by the product of its blend factors (its own channel, a channel of
// another texture, a vertex colour channel): the tree moss and the pipe rust are masked by a blend mask's y channel.
float3 Layer(ModelInterpolators i, float3 below, uint layer_role, uint other_role, uint bits) {
  const float4 layer = SampleRole(i, layer_role);
  float weight = 1.0;
  if (bits & kLayerOwn) {
    weight *= layer[(bits >> 2) & 3u];
  }
  if ((bits & kLayerOther) && Bound(other_role)) {
    weight *= SampleRole(i, other_role)[(bits >> 5) & 3u];
  }
  if (bits & kLayerColour0X) {
    weight *= i.colour0.x;
  }
  if (bits & kLayerColour0W) {
    weight *= i.colour0.w;
  }
  return lerp(below, layer.rgb, weight);
}

// The sun's shadow.

// The dual cascade sun shadow: points outside the outer map are lit; inside both, the inner map decides. The fade
// softens the last hundredth of the outer map.
float DualShadow(float3 world, float4 coords) {
  return DualShadowOf(g_InnerShadowMap, g_OuterShadowMap, world, coords, g_InnerDepth, g_OuterDepth, (g_Flags.y & kFlagShadowFade) != 0);
}

// The sun's shadow in one map (draw mode 1, a shop's): points off the map are lit.
float SingleShadow(float3 world, float2 uv) {
  return SingleShadowOf(g_InnerShadowMap, world, uv, g_InnerDepth);
}

// A room's lights (draw modes 5 and 6): render_lighting.hlsli's RoomLightOf, shared with the deferred renderer's
// lighting pass.

bool RoomLit() { return !kPlain && (g_Flags.y & (kFlagSpot | kFlagDualSpot)) != 0; }

// The draw's room as the point sees it.
RoomLighting RoomOf(ModelInterpolators i) {
  RoomLighting room;
  room.flags = g_Flags.y;
  room.colour = g_LightColour;
  room.position = g_LightPosition;
  room.first = i.shadow_inner;
  room.second = i.shadow_outer;
  room.depth[0] = g_InnerDepth;
  room.depth[1] = g_OuterDepth;
  room.depth_w[0] = g_InnerDepthW;
  room.depth_w[1] = g_OuterDepthW;
  room.orientation = g_SecondOrientation;
  room.unit_position = g_UnitLightPosition;
  return room;
}

// The room's diffuse and specular light at the point.
void RoomLight(ModelInterpolators i, float3 n, float3 view, out float3 diffuse, out float3 specular) {
  RoomLightOf(RoomOf(i), g_Projector0, g_Projector0Sampler, g_Projector1, g_Projector1Sampler, g_GoboCube, g_GoboCubeSampler, g_InnerShadowMap, g_OuterShadowMap, g_CubeShadowMap, i.world.xyz, n, view, i.world.w, diffuse, specular);
}

// A room's lights in their ray traced shadows (`visible`: the first light's, the second's) instead of their maps, as the
// lighting pass's RoomLightTracedAt: each light lit alone without its map, times its shadow.
void RoomLightTraced(ModelInterpolators i, float3 n, float3 view, float2 visible, out float3 diffuse, out float3 specular) {
  RoomLighting room = RoomOf(i);
  room.flags &= ~(kRoomSpotShadow | kRoomCubeShadow);
  RoomLighting first = room;
  first.colour[1] = 0.0;
  RoomLighting second = room;
  second.colour[0] = 0.0;
  float3 d0, s0, d1, s1;
  RoomLightOf(first, g_Projector0, g_Projector0Sampler, g_Projector1, g_Projector1Sampler, g_GoboCube, g_GoboCubeSampler, g_InnerShadowMap, g_OuterShadowMap, g_CubeShadowMap, i.world.xyz, n, view, i.world.w, d0, s0);
  RoomLightOf(second, g_Projector0, g_Projector0Sampler, g_Projector1, g_Projector1Sampler, g_GoboCube, g_GoboCubeSampler, g_InnerShadowMap, g_OuterShadowMap, g_CubeShadowMap, i.world.xyz, n, view, i.world.w, d1, s1);
  diffuse = d0 * visible.x + d1 * visible.y;
  specular = s0 * visible.x + s1 * visible.y;
}

// The albedo's parts.

// Fur: root to tip colour by the shell's place (root = t1 * vertex colour, tip = t1). The vertex colour paints the root
// only; the variant colours apply to both, the root also taking the gain's w (0.6 for the sick and nonerez variants).
// Without a root texture the albedo stands in, already variant coloured. `grey` is what the grayscale remap thresholds.
float3 FurColour(ModelInterpolators i, float3 painted, float3 displaced_albedo, bool displaced, out float3 grey) {
  const bool root_texture = Bound(kRoleFurRoot);
  const bool tip_texture = Bound(kRoleFurTip);
  const float3 root_sample = root_texture ? SampleRole(i, kRoleFurRoot).rgb : painted;
  float3 root = root_texture ? root_sample : displaced_albedo;
  float3 tip = tip_texture ? SampleRole(i, kRoleFurTip).rgb : root;
  if (g_Material.z & (1u << kProductLit)) {
    root *= i.colour0.rgb;
  }
  grey = root;
  if (displaced) {
    if (root_texture) {
      root = (root * g_Displacement[1].rgb + g_Displacement[0].rgb) * g_Displacement[1].w;
      tip = tip * g_Displacement[1].rgb + g_Displacement[0].rgb;
    } else if (tip_texture) {
      tip = tip * g_Displacement[1].rgb + g_Displacement[0].rgb;
    }
  }
#if defined(DETIP_MODEL_PATTERN)
  // The part's colour comes in over both, shaded as the game shades the fur's own from the root to the tip.
  const float3 part = PatternOver(i, root_sample);
  const float3 shaded_root = (g_Material.z & (1u << kProductLit)) ? root_sample * i.colour0.rgb : root_sample;
  const float3 tip_sample = tip_texture ? SampleRole(i, kRoleFurTip).rgb : root_sample;
  root = lerp(root, PatternShade(part, root_sample, shaded_root), g_PatternLook.x);
  tip = lerp(tip, PatternShade(part, root_sample, tip_sample), g_PatternLook.x);
  grey = root;
#endif
  return lerp(root, tip, g_Fur.z);
}

// The output alpha as the game's shader computes it (its alpha summary in the material table). Fur shells take the
// mask's alpha, cut by a length map where the fur is shorter than the shell's place; the base draw is opaque whatever
// the length map says (the game's fur shaders test the length first, then take 1 for the base: docs/re/fur.md 7.3).
float Alpha(ModelInterpolators i, float albedo) {
  if (g_Material.x & kFeatureFurShell) {
    if (g_Fur.y < 0.0) {
      return 1.0;
    }
    if (Bound(kRoleFurLength) && SampleRole(i, kRoleFurLength).z < g_Fur.z) {
      return 0.0;
    }
    return Bound(kRoleFurMask) ? SampleRole(i, kRoleFurMask).w : 1.0;
  }
  const float4 mask = Bound(kRoleAlphaMask) ? SampleRole(i, kRoleAlphaMask) : 1.0;
  switch (g_Material.y) {
    case kAlphaColour0: return i.colour0.a;
    case kAlphaMaskZ: return mask.z;
    case kAlphaConstant: return 1.0;
    case kAlphaAlbedoTimesColour0: return albedo * i.colour0.a;
    case kAlphaMaskTimesColour0: return mask.z * i.colour0.a;
    case kAlphaMaskX: return mask.x;
    case kAlphaEmissive: return Bound(kRoleEmissive) ? SampleRole(i, kRoleEmissive).w : 1.0;
    default: return albedo;
  }
}

// The albedo: the colour texture, a detail map multiplied in, up to two layers, the variant colours (gain and offset),
// a fur's root to tip colour and the grayscale remap.
float4 ModelAlbedo(ModelInterpolators i) {
  const bool displaced = (g_Material.w & kMaterialDisplacement) != 0;
  const bool fur = (g_Material.x & kFeatureFurShell) != 0;
  float4 albedo = Bound(kRoleAlbedo) ? SampleRole(i, kRoleAlbedo) : 1.0;
  if (Bound(kRoleAlbedoMultiply)) {
    albedo.rgb *= SampleRole(i, kRoleAlbedoMultiply).rgb;
  }
  if (Bound(kRoleAlbedoLayer)) {
    albedo.rgb = Layer(i, albedo.rgb, kRoleAlbedoLayer, kRoleLayerOther, g_Skin.z);
  }
  if (Bound(kRoleAlbedoLayer2)) {
    albedo.rgb = Layer(i, albedo.rgb, kRoleAlbedoLayer2, kRoleLayerOther2, g_Skin.w);
  }
  const float3 painted = albedo.rgb;
  if (displaced) {
    albedo.rgb = albedo.rgb * g_Displacement[1].rgb + g_Displacement[0].rgb;
  }
#if defined(DETIP_MODEL_PATTERN)
  // The pattern's colours come in over the pinata's own, already in its variant's; a fur's in FurColour.
  if (!fur) {
    albedo.rgb = lerp(albedo.rgb, PatternOver(i, albedo.rgb), g_PatternLook.x);
  }
#endif
  float3 grey_source = albedo.rgb;
  if (fur) {
    albedo.rgb = FurColour(i, painted, albedo.rgb, displaced, grey_source);
  }
#if defined(DETIP_MODEL_COAT)
  const bool bare = fur && Bound(kRoleFurLength);
  const float cover = bare ? lerp(g_CoatLook.w, 1.0, smoothstep(kCoatBareLength, kCoatFurLength, SampleRole(i, kRoleFurLength).z)) : 1.0;
  albedo.rgb = CoatOver(albedo.rgb, cover, fur ? lerp(kCoatRoot, kCoatTip, saturate(g_Fur.z)) : 1.0);
  grey_source = albedo.rgb;
#endif
  // The albedo becomes solid black or white by its grey against the cutoff (the fur's shells raise it by a tenth of
  // their place), then back toward its colour by the saturation kept.
  if (Grayscale()) {
    const float solid = dot(grey_source, 0.3333333134651184) > g_Grayscale.y ? 1.0 : 0.0;
    albedo.rgb = lerp((solid + (fur ? 0.1 * g_Fur.z : 0.0)).xxx, albedo.rgb, g_Grayscale.x);
  }
  return albedo;
}

// Normal: the vertex normal, or a two channel normal map in the vertex's tangent frame. The game's vertex shaders write
// each frame row as (binormal, tangent, normal), so the map's x follows the binormal and its y the tangent.
float3 ModelNormal(ModelInterpolators i) {
  float3 n = normalize(i.normal);
  if (Bound(kRoleNormal)) {
    float3 t;
    t.xy = SampleRole(i, kRoleNormal).xy * 2.0 - 1.0;
    t.z = sqrt(abs(1.0 - dot(t.xy, t.xy)));
    n = normalize(t.x * i.binormal + t.y * i.tangent + t.z * n);
  }
  return n;
}

#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
#include "render_ray_reflect.hlsli"

// The environment as the ray scene reflects it at the point (docs/native_sdl_raytracing.md 16), in the cube's place: what
// the reflection of the view hits, its colour lit as the draw's own light lights the scene (the sun through a shadow
// ray, or the room's two lights) over the full light of that kind, so it stands as the cube's picture of the scene
// stands, to be lit by the point's light as the game lights the cube. `cube` on a miss: the sky the cube holds.
float3 ModelReflection(ModelInterpolators i, float3 n, float3 view, float3 cube) {
  if (dot(n, view) >= 0.0) {
    return cube;
  }
  const float3 direction = view - 2.0 * dot(n, view) * n;
  const float distance = length(i.world.xyz - g_CameraPosition.xyz);
  const float3 origin = i.world.xyz + n * (0.02 + 0.0015 * distance);
  const ReflectHit hit = ReflectTrace(origin, direction, kReflectReach);
  if (!hit.hit) {
    return cube;
  }
  const float3 p = origin + direction * max(hit.distance - 0.05 - 0.002 * hit.distance, 0.0);
  float3 light;
  float3 full;
  if (RoomLit()) {
    light = g_Ambient.rgb;
    full = g_Ambient.rgb;
    [unroll] for (uint k = 0; k < 2; ++k) {
      const float reach = max(g_LightPosition[k].w, 1.0);
      const float near = saturate(1.0 - length(g_LightPosition[k].xyz - p) / reach);
      light += g_LightColour[k].rgb * 0.5 * near;
      full += g_LightColour[k].rgb * 0.5;
    }
  } else {
    light = ReflectLightAt(p, g_SunDirection.xyz, g_SunColour.rgb, g_Ambient.rgb);
    full = g_Ambient.rgb + g_SunColour.rgb * 0.5;
  }
  const float scale = 1.0 / max(dot(full, float3(0.299, 0.587, 0.114)), 1e-3);
  return ReflectAlbedo(hit) * light * scale;
}
#endif

#if defined(DETIP_MODEL_COAT)
// What a coat's metal mirrors at the point: the chrome, and with `reflect` the scene round it traced over most of that.
float3 CoatMirror(ModelInterpolators i, float3 n, float3 view, bool reflect) {
  const float3 chrome = DETIP_SAMPLE_LEVEL(g_EnvironmentCube, 2.0 * dot(n, view) * n - view, 0.0).rgb * kCoatChromeScale;
#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
  if (reflect) {
    return lerp(chrome, ModelReflection(i, n, view, chrome / kCoatTracedScale) * kCoatTracedScale, kCoatTracedShare);
  }
#endif
  return chrome;
}

// The point with a coat's tight highlight in the place of the model's own.
ModelInterpolators Coated(ModelInterpolators i) {
  i.world.w = kCoatExponent;
  return i;
}
#endif

// The colour lighting multiplies: the albedo times the lit factors, plus the environment cube by the game's own
// reflection vector, added before lighting. The factors that only colour the lit product leave the reflection alone;
// those that scale the specular as well (and the albedo, where it does) scale it too, and its own mask colours it. With
// `reflect` (a literal: false compiles to the game's) the environment is traced through the ray scene instead.
float3 ModelBase(ModelInterpolators i, float3 albedo, float3 n, float3 view, bool reflect) {
  const bool albedo_everywhere = (g_Material.w & kMaterialAlbedoSpecular) != 0;
#if defined(DETIP_MODEL_COAT)
  float3 base = albedo * CoatFactors(Factors(i, kProductLit));
#else
  float3 base = albedo * Factors(i, kProductLit);
#endif
  if (Bound(kRoleEnvCube) && (g_Material.x & kFeatureEnvCube) && (g_Material.w & kMaterialEnvironment)) {
    float3 env = DETIP_SAMPLE(g_EnvironmentCube, 2.0 * dot(n, view) * n - view).rgb;
#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
    if (reflect) {
      env = ModelReflection(i, n, view, env);
    }
#endif
    if (Bound(kRoleEnvMask)) {
      env *= SampleRole(i, kRoleEnvMask).rgb;
    }
    base += env * SharedFactors(i) * (albedo_everywhere ? albedo : 1.0);
  }
#if defined(DETIP_MODEL_PATTERN)
  // The pattern's metal: the chrome in its parts' colours.
  const float metal = PatternMetal();
  if (metal > 0.0) {
    base *= lerp(1.0, DETIP_SAMPLE_LEVEL(g_EnvironmentCube, 2.0 * dot(n, view) * n - view, 0.0).rgb * kPatternChromeScale, metal);
  }
#endif
#if defined(DETIP_MODEL_COAT)
  if (CoatMetal() > 0.0) {
    base *= lerp(1.0, CoatMirror(i, n, view, reflect), CoatMetal());
  }
#endif
  return base;
}

// The ray traced bounce at the point (ModelRayPS): the light that comes back off what is round it, as the lighting
// pass adds it to the G-buffer's surfaces (render_deferred.hlsl): the fill's where the point lies on its surface (a fur's
// shells over its body), else from the probes.
float3 ModelBounce(ModelInterpolators i, float3 n) {
  BounceGrid grid;
  grid.cell = g_BounceCell.xyz;
  grid.size = g_BounceSize.xyz;
  grid.params = g_BounceGrid;
  grid.camera = g_BounceCamera.xyz;
  grid.result = g_BounceResultSize.xy;
  return BounceForwardAt(g_BounceResult, g_BounceProbes, grid, i.position.xy, i.world.xyz, n);
}

// What ModelRayPS takes this frame (g_RayLight.z).
static const uint kRayForwardShadows = 1;    // the history's shadows in the maps' place
static const uint kRayForwardOcclusion = 2;  // the history's occlusion
static const uint kRayForwardBounce = 4;     // the bounce's light
static const uint kRayForwardBlended = 8;    // a blended model (models/model_work.h kModelRayBlended)
// How near the fill's surface a blended model's point must lie to take its traced shadows and occlusion, against a fur's
// shells (render_ray_read.hlsli RayLightForwardAt): a tenth, so a model lying on a surface (a pane against a wall) takes
// them, and one standing before it keeps its own light, as a slot machine's reels do before the machine's back, which
// the reels' frames shade.
static const float kRayForwardOnSurface = 0.1;

// A model's colour drawn forward. With `rays` (a literal: false compiles to the game's) the frame's ray traced lighting
// as the lighting pass gives the G-buffer's surfaces (docs/native_sdl_raytracing.md 14 and 15): where the point lies on
// the fill's surface (a fur's shells over its body), that surface's traced shadows and occlusion; and the bounce. With
// `reflect` its environment traced (ModelBase).
float4 ModelColour(ModelInterpolators i, bool rays, bool reflect) {
  if (!kPlain) {
    DETIP_CLIP_TO_PLANES(i.clip);
  }
  const bool displaced = (g_Material.w & kMaterialDisplacement) != 0;
  const float4 albedo = ModelAlbedo(i);

  // The alpha, tested before anything is lit. Its alpha to mask comes after the solid colour's.
  const float alpha = Alpha(i, albedo.a) * g_SolidColour.a;
  if (!kPlain) {
    clip(alpha - asfloat(g_Flags.z) - 1e-6);
  }

  const float3 n = ModelNormal(i);
  const float3 view = normalize(i.world.xyz - g_CameraPosition.xyz);  // from the eye to the point
  const bool albedo_everywhere = (g_Material.w & kMaterialAlbedoSpecular) != 0;
  const float3 base = ModelBase(i, albedo.rgb, n, view, reflect);

  // The light: the sun's (in its dual shadow, with the sky's from its other side), or a room's point lights.
  const bool room = RoomLit();
  const float4 cascades = float4(Projected(i.shadow_outer), Projected(i.shadow_inner));
  float shadow = 1.0;
  if (g_Flags.y & kFlagDualShadow) {
    shadow = DualShadow(i.world.xyz, cascades);
  } else if (g_Flags.y & kFlagSingleShadow) {
    shadow = SingleShadow(i.world.xyz, cascades.zw);
  }
  // The frame's ray traced shadows and occlusion where the point lies on the fill's surface: what the lighting pass gave
  // that surface, so a fur's shells are shaded as the body they grow on.
  float4 traced = 1.0;
  bool on_fill = false;
  if (rays && (g_RayLight.z & (kRayForwardShadows | kRayForwardOcclusion)) != 0) {
    const float near = (g_RayLight.z & kRayForwardBlended) != 0 && (g_Material.x & kFeatureFurShell) == 0 ? kRayForwardOnSurface : 1.0;
    on_fill = RayLightForwardAt(g_RayHistory, g_RayLight.xy, i.position.xy, length(i.world.xyz - g_RayCamera.xyz), near, traced);
  }
  const bool traced_shadows = on_fill && (g_RayLight.z & kRayForwardShadows) != 0;
  if (traced_shadows && (g_Flags.y & (kFlagDualShadow | kFlagSingleShadow)) != 0) {
    shadow = traced.x;  // a draw the game gives no shadow keeps none, as the lighting pass's rows
  }
  const float3 l = g_SunDirection.xyz;
  float3 room_diffuse = 0.0;
  float3 room_specular = 0.0;
  if (room && traced_shadows) {
    RoomLightTraced(i, n, view, traced.xy, room_diffuse, room_specular);
  } else if (room) {
    RoomLight(i, n, view, room_diffuse, room_specular);
  }
  float3 specular = 0.0;
  if (room) {
    specular = (g_Material.x & kFeatureSpecular) ? room_specular : 0.0;
  } else if (g_Material.x & kFeatureSpecular) {
    // pow as exp2(log2(x) * e), with Xenos' rule that zero times anything is zero (log2(0) * 0 is 0).
    const float3 reflected = 2.0 * dot(n, l) * n - l;
    const float exponent = i.world.w;
    specular = exp2(exponent == 0.0 ? 0.0 : log2(saturate(dot(reflected, view))) * exponent) * g_SunColour.rgb * shadow;
  }
  float3 specular_colour = Factors(i, kProductSpecular);
  if (Bound(kRoleSpecularMask)) {
    specular_colour *= SampleRole(i, kRoleSpecularMask).rgb;
  }
#if defined(DETIP_MODEL_COAT)
  specular_colour = CoatShine();
#endif
  specular *= Grayscale() ? Desaturate(specular_colour) : specular_colour;
  if (albedo_everywhere) {
    specular *= albedo.rgb;
  }
  float3 diffuse = room_diffuse;
  if (!room) {
    diffuse = saturate(dot(-l, n)) * g_SunColour.rgb * shadow;
    diffuse += saturate(dot(n, l * float3(1.0, -1.0, 1.0))) * g_ExtraColour.rgb;
    if (traced_shadows) {
      // Soft Shadows' sky fill in the traced shadow, as the lighting pass's SkyFill.
      diffuse += float3(0.55, 0.7, 1.0) * (0.16 * dot(g_SunColour.rgb, float3(0.299, 0.587, 0.114)) * g_RayCamera.w) * (1.0 - shadow);
    }
  }
  float3 ambient = g_Ambient.rgb;
  if (on_fill && (g_RayLight.z & kRayForwardOcclusion) != 0) {
    // The traced occlusion as the lighting pass shades with it: the ambient in its own hue, the direct light a little.
    const float open = TracedOpen(traced.w, float(g_RayLight.w) * 0.01);
    ambient *= lerp(AmbientHue(g_Ambient.rgb), 1.0, open) * open;
    diffuse *= lerp(1.0, open, 0.3);
  }
  float3 light = diffuse + ambient;
  if (rays && (g_RayLight.z & kRayForwardBounce) != 0) {
    light += ModelBounce(i, n);
  }
  float3 colour = base * light + specular;

  // Light and occlusion maps multiply everything but the velvet ramp.
  if (Bound(kRoleUv1Multiply)) {
    colour *= SampleRole(i, kRoleUv1Multiply).rgb;
  }
  if (Bound(kRoleColourMultiply)) {
    colour *= SampleRole(i, kRoleColourMultiply).rgb;
  }
  // The velvet ramp: a lookup by the facing ratio, the soft paper rim of the pinatas. It is sunlight, so the sun's
  // shadow dims it as it does the diffuse sun; in a room it takes the ambient colour instead.
  if (Bound(kRoleRamp)) {
    const float3 rim = room ? g_Ambient.rgb : g_SunColour.rgb * shadow;
    float3 ramp = SampleSlot(kRoleSlots[kRoleRamp], saturate(dot(n, -view)).xx).rgb * rim * Factors(i, kProductRamp);
    if (displaced) {
      ramp *= g_Displacement[2].rgb;
    }
    if (Bound(kRoleRampMask)) {
      ramp *= SampleRole(i, kRoleRampMask).rgb;
    }
#if defined(DETIP_MODEL_COAT)
    ramp = CoatTinted(ramp);
#endif
    colour += Grayscale() ? Desaturate(ramp) : ramp;
  }
  if (Bound(kRoleEmissive)) {
#if defined(DETIP_MODEL_COAT)
    colour += CoatTinted(Emissive(i));
#else
    colour += Emissive(i);
#endif
  }
#if defined(DETIP_MODEL_PATTERN)
  colour += PatternGlow();
#endif
#if defined(DETIP_MODEL_COAT)
  colour += CoatGlow();
#endif
  if (g_Flags.y & kFlagEmitsAlbedo) {
    colour += albedo.rgb;  // native: the white light test's emitter (render/render_quality.h LightTest)
  }
  if (g_Flags.y & kFlagGlowsOwn) {
    colour += albedo.rgb * kOwnGlow;  // native: the cursor's tops, glowing in their own colour (the solid colour below)
  }

  // The game's tone curve: 1.5 x s / (x s + 1) with s the solid colour; without it, x s. The alpha keeps out of it.
  colour *= g_SolidColour.rgb;
  if (g_Flags.y & kFlagToneMap) {
    colour = 1.5 * colour / (colour + 1.0);
  }
#if defined(DETIP_MODEL_COAT)
  return float4(colour, CoatAlpha(AlphaToMask(g_AlphaToMask.x, g_AlphaToMask.y, alpha, i.position.xy)));
#elif defined(DETIP_MODEL_PLAIN)
  return float4(colour, alpha);
#else
  return float4(colour, AlphaToMask(g_AlphaToMask.x, g_AlphaToMask.y, alpha, i.position.xy));
#endif
}

float4 ModelPS(ModelInterpolators i) : SV_Target0 { return ModelColour(i, false, false); }

// Native: the deferred renderer's forward step on a frame with ray traced lighting (docs/native_sdl_raytracing.md 14 and
// 15): the fur shells, the transparent models and the rest drawn after the lighting take the traced shadows, occlusion
// and bounce the G-buffer's surfaces take, the shadows and occlusion where they lie on those surfaces, the bounce from the
// probes at their own points elsewhere.
float4 ModelRayPS(ModelInterpolators i) : SV_Target0 { return ModelColour(i, true, false); }

#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
// Native: a shiny model drawn forward with Ray Traced Reflections at All (docs/native_sdl_raytracing.md 16), on a frame
// without the bounce.
float4 ModelReflectPS(ModelInterpolators i) : SV_Target0 { return ModelColour(i, false, true); }
#endif

// The deferred renderer's G-buffer fill (docs/native_deferred.md 2.2, render_gbuffer.hlsli): ModelPS's material
// without its light, written for the lighting pass (render_deferred.hlsl), which adds the sun's or the room's light with
// the same maths. The products the light multiplies keep the light and occlusion maps and the solid colour folded in:
//   colour = s * (M * (B * (D + A) + S * spec) + R * rim + E)
//          = B' * (D + A) + S' * spec + R' * rim + E'
// Only the draws the renderer gives a G-buffer form come here (models/model_work_frame.cpp, GBufferForm): opaque, no
// device state of their own, no alpha to mask, and of a fur only its base draw.
GBufferTargets ModelGBufferFill(ModelInterpolators i, bool reflect) {
  DETIP_CLIP_TO_PLANES(i.clip);
  const bool displaced = (g_Material.w & kMaterialDisplacement) != 0;
  const float4 albedo = ModelAlbedo(i);
  const float alpha = Alpha(i, albedo.a) * g_SolidColour.a;
  clip(alpha - asfloat(g_Flags.z) - 1e-6);

  const float3 n = ModelNormal(i);
  const float3 view = normalize(i.world.xyz - g_CameraPosition.xyz);
  const bool albedo_everywhere = (g_Material.w & kMaterialAlbedoSpecular) != 0;
  const float3 base = ModelBase(i, albedo.rgb, n, view, reflect);

  float3 multiply = 1.0;
  if (Bound(kRoleUv1Multiply)) {
    multiply *= SampleRole(i, kRoleUv1Multiply).rgb;
  }
  if (Bound(kRoleColourMultiply)) {
    multiply *= SampleRole(i, kRoleColourMultiply).rgb;
  }
  float3 specular = 0.0;
  if (g_Material.x & kFeatureSpecular) {
    float3 specular_colour = Factors(i, kProductSpecular);
    if (Bound(kRoleSpecularMask)) {
      specular_colour *= SampleRole(i, kRoleSpecularMask).rgb;
    }
#if defined(DETIP_MODEL_COAT)
    specular_colour = CoatShine();
#endif
    specular = Grayscale() ? Desaturate(specular_colour) : specular_colour;
    if (albedo_everywhere) {
      specular *= albedo.rgb;
    }
  }
  float3 rim = 0.0;
  if (Bound(kRoleRamp)) {
    float3 ramp = SampleSlot(kRoleSlots[kRoleRamp], saturate(dot(n, -view)).xx).rgb * Factors(i, kProductRamp);
    if (displaced) {
      ramp *= g_Displacement[2].rgb;
    }
    if (Bound(kRoleRampMask)) {
      ramp *= SampleRole(i, kRoleRampMask).rgb;
    }
#if defined(DETIP_MODEL_COAT)
    ramp = CoatTinted(ramp);
#endif
    rim = Grayscale() ? Desaturate(ramp) : ramp;
  }
  float3 emissive = Bound(kRoleEmissive) ? Emissive(i) : 0.0;
#if defined(DETIP_MODEL_PATTERN)
  emissive += PatternGlow();
#endif
#if defined(DETIP_MODEL_COAT)
  emissive = CoatTinted(emissive) + CoatGlow();
#endif
  // Native: the white light test's emitter glows in its albedo's colours and takes no light (render/render_quality.h).
  const bool emits_albedo = (g_Flags.y & kFlagEmitsAlbedo) != 0;
  if (emits_albedo) {
    emissive += albedo.rgb;
  }
  // Native: the cursor's tops glow in their own colour under Ray Traced Lights (the solid colour multiplies it below).
  if (g_Flags.y & kFlagGlowsOwn) {
    emissive += albedo.rgb * kOwnGlow;
  }

  const float3 solid = g_SolidColour.rgb;
  GBufferTargets o;
  o.base = float4(emits_albedo ? 0.0 : max(base * multiply * solid, 0.0), AlphaToMask(g_AlphaToMask.x, g_AlphaToMask.y, alpha, i.position.xy));
#if defined(DETIP_MODEL_COAT)
  o.base.a = CoatAlpha(o.base.a);
#endif
  const bool pinata = (g_Flags.y & kFlagPinata) != 0;
  o.normal = float4(OctahedralEncode(n), i.world.w, GBufferFlags((g_Flags.y & kFlagToneMap) != 0, g_Deferred.x, pinata, (g_Flags.y & kFlagSelfLit) != 0));
  o.specular = float4(max(specular * multiply * solid, 0.0), 0.0);
  o.rim = float4(max(rim * solid, 0.0), 0.0);
  o.emissive = float4(max(emissive * solid, 0.0), 0.0);
  return o;
}

GBufferTargets ModelGBufferPS(ModelInterpolators i) { return ModelGBufferFill(i, false); }

#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
// Native: the fill of a shiny model with Ray Traced Reflections at All (docs/native_sdl_raytracing.md 16).
GBufferTargets ModelGBufferReflectPS(ModelInterpolators i) { return ModelGBufferFill(i, true); }
#endif

// The shadow pass: the position, and the UVs the alpha tested casters read; nothing else is drawn.
struct DepthInterpolators {
  float4 position : SV_Position;
  float4 clip : DETIP_CLIP_DISTANCES;
  float4 uv01 : TEXCOORD2;
  float4 uv23 : TEXCOORD3;
};

DepthInterpolators DepthVertexStage(ModelVertex v, float3 offset) {
  DepthInterpolators o;
  o.position = ClipPosition(SkinnedPosition(v, SkinMatrix(v), offset));
  o.clip = ClipDistances(o.position);
  o.uv01 = float4(AnimatedUv(0, v.uv[0].xy), AnimatedUv(1, v.uv[0].zw));
  o.uv23 = float4(AnimatedUv(2, v.uv[1].xy), AnimatedUv(3, v.uv[1].zw));
  return o;
}

DepthInterpolators ModelDepthVS(ModelVertex v) { return DepthVertexStage(v, 0.0); }

DepthInterpolators ModelBlendDepthVS(ModelVertex v) { return DepthVertexStage(v, BlendOffset(v.vertex)); }

// The alpha tested casters: the alpha test texture's channel the game's shader reads, cut below a half.
void ModelDepthPS(DepthInterpolators i) {
  DETIP_CLIP_TO_PLANES(i.clip);
  if (Bound(kRoleAlbedo)) {
    const float4 texel = SampleSlot(kRoleSlots[kRoleAlbedo], UvOf(i.uv01, i.uv23, g_Roles[kRoleAlbedo].z));
    clip(texel[min(g_Flags.w, 3u)] - 0.5);
  }
}

// The casters without an alpha test: nothing but their depth. No clip planes in the pixel shader either, which would cost
// a phone its early depth writes: the game sets none in the shadow pass.
void ModelDepthOnlyPS(DepthInterpolators i) {}
