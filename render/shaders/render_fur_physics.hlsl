// The fur physics prepass (models/model_fur_physics.h, docs/re/fur.md 6): the game's prepass vertex shaders wrote one
// simulated tip per vertex with memexport; natively a compute dispatch does, one thread per index of a fur geometry
// node's triangle list (the vertices the console's vertex shader ran for), so a vertex that several triangles share is
// written several times with the same tip.
//
// Per vertex, as every one of the 89 prepass shaders computes it: the position and its (unnormalised) normal moved by
// the blend shapes and skinned as the model's vertex shaders skin them (render_model.hlsl), in the model's space; then
// in the world (the model's basis):
//
//   rest   = the point L along the normal           (c5.z, the hair length)
//   anchor = the point 2.5 L along it               (c253.x, or the model's own offset)
//   target = rest * (1 - t) + last frame's tip * t   (t = K while the game runs, 1 while it is paused)
//   tip    = anchor + the way to the target, at most c253.y long
//
// A target on the anchor itself stays there (the shader's reciprocal square root is clamped, so the zero step stays
// zero). Resources (render_slots.hlsli, the compute layout): the constants and the palette at uniform slots 0 and 1;
// the vertices (NativeVertex, models/model_vertex.h), the triangle list (16 bit indices), last frame's tips and the
// vertex buffer node's blend shape deltas (each target's float3 a vertex, one target after another) at read only
// storage slots 0 to 3; this frame's tips (a float4 a vertex) at read write slot 0.

#include "render_slots.hlsli"

static const uint kMaxBones = 80;
static const uint kBoneGroups = 3;
static const uint kMaxBlendTargets = 8;

// ModelSkinning (models/model_work.h).
static const uint kSkinRigid = 1;
static const uint kSkinWeighted = 2;
static const uint kSkinWeightedDirect = 3;

// NativeVertex: 156 bytes, its fields at these byte offsets.
static const uint kVertexBytes = 156;
static const uint kPositionAt = 0;
static const uint kNormalAt = 12;
static const uint kBoneIndicesAt = 80;
static const uint kBoneWeightsAt = 92;

// FurPhysicsConstants (models/model_fur_physics.cpp), row for row.
DETIP_UNIFORMS(FurPhysicsConstants, 0) {
  row_major float4x4 g_World;  // the model's basis, D3DX row vectors
  float4 g_Fur;                // x the hair length (c5.z), y the anchor's distance (c253.x), z the farthest a tip strays from it (c253.y), w t
  uint4 g_Skin;                // x ModelSkinning, y the bone influences, z the palette's first register, w the indices
  uint4 g_Blend;               // x the blend targets, y the vertex buffer node's vertices
  float4 g_BlendWeights[2];    // each target's weight
  uint4 g_BlendTargets[2];     // each target's place among the node's deltas
};

DETIP_UNIFORMS(FurPhysicsBones, 1) {
  float4 g_Bones[kMaxBones * 3];
};

DETIP_STORAGE(g_Vertices, 0);
DETIP_STORAGE(g_Indices, 1);
DETIP_STORAGE(g_Previous, 2);
DETIP_STORAGE(g_Deltas, 3);
DETIP_STORAGE_RW(g_Tips, 0);

float3x4 Bone(uint index) {
  const uint row = min(index, kMaxBones - 1) * 3;
  return float3x4(g_Bones[row], g_Bones[row + 1], g_Bones[row + 2]);
}

// The vertex's skinning matrix, as ModelVS's SkinMatrix: the identity, the rigid bone, or the weighted palette's
// influences the game's shader sums.
float3x4 SkinMatrix(uint vertex) {
  float3x4 skin = float3x4(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0);
  if (g_Skin.x == kSkinRigid) {
    skin = Bone(0);
  } else if (g_Skin.x == kSkinWeighted || g_Skin.x == kSkinWeightedDirect) {
    const uint at = vertex * kVertexBytes;
    const uint3 indices = g_Vertices.Load3(at + kBoneIndicesAt);
    const uint influences = g_Skin.y ? min(g_Skin.y, kBoneGroups * 4) : 4u;
    skin = (float3x4)0;
    [unroll] for (uint i = 0; i < kBoneGroups * 4; ++i) {
      if (i < influences) {
        const uint index = (indices[i / 4] >> (8 * (i % 4))) & 0xFFu;
        const float weight = asfloat(g_Vertices.Load(at + kBoneWeightsAt + i * 4));
        skin += Bone(g_Skin.x == kSkinWeightedDirect ? (index - g_Skin.z) / 3 : index) * weight;
      }
    }
  }
  return skin;
}

// The blend shapes' move of the vertex: each target's delta by its weight.
float3 BlendOffset(uint vertex) {
  float3 offset = 0.0;
  [unroll] for (uint k = 0; k < kMaxBlendTargets; ++k) {
    if (k < g_Blend.x) {
      const uint target = g_BlendTargets[k / 4][k % 4];
      offset += asfloat(g_Deltas.Load3((target * g_Blend.y + vertex) * 12)) * g_BlendWeights[k / 4][k % 4];
    }
  }
  return offset;
}

[numthreads(64, 1, 1)]
void FurPhysicsCS(uint3 thread : SV_DispatchThreadID) {
  if (thread.x >= g_Skin.w) {
    return;
  }
  const uint vertex = (g_Indices.Load((thread.x * 2) & ~3u) >> ((thread.x & 1) * 16)) & 0xFFFFu;
  const uint at = vertex * kVertexBytes;
  const float3 position = asfloat(g_Vertices.Load3(at + kPositionAt)) + BlendOffset(vertex);
  const float3 normal = asfloat(g_Vertices.Load3(at + kNormalAt));
  const float3x4 skin = SkinMatrix(vertex);
  const float3 root = mul(skin, float4(position, 1.0));
  const float3 along = mul((float3x3)skin, normal);

  const float3 rest = mul(float4(root + along * g_Fur.x, 1.0), g_World).xyz;
  const float3 anchor = mul(float4(root + along * g_Fur.y, 1.0), g_World).xyz;
  const float3 previous = asfloat(g_Previous.Load3(vertex * 16));
  const float3 target = rest * (1.0 - g_Fur.w) + previous * g_Fur.w;
  const float3 step = target - anchor;
  const float length_squared = dot(step, step);
  const float3 tip = length_squared > 0.0 ? anchor + step * (min(sqrt(length_squared), g_Fur.z) * rsqrt(length_squared)) : anchor;
  g_Tips.Store4(vertex * 16, asuint(float4(tip, 1.0)));
}
