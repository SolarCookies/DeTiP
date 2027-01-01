// The ray scene's compute work (raytracing/ray_scene.h, docs/native_sdl_raytracing.md 11): the posed positions of a
// skinned or blend shape mesh for its bottom level refit, and the UVs of an alpha tested mesh's triangles for the ray
// queries' alpha test (render_ray_common.hlsli).
//
// RaySkinCS, one thread a vertex: the vertex moved by the blend shapes and skinned as the model's vertex shaders skin
// it (render_model.hlsl SkinMatrix, BlendOffset), in the model's space, written as a float3 at 12 bytes a vertex from
// the mesh's place in the frame's positions buffer (every posed mesh of the frame shares it).
// Resources (render_slots.hlsli, the compute layout): the constants and the palette at uniform slots 0 and 1; the
// vertices (NativeVertex, models/model_vertex.h) at read only storage slot 0 and the heaviest seven blend shape
// targets' deltas (a float3 a vertex) at slots 1 to 7 (a target the mesh does not have is any buffer, weighted 0); the
// positions at read write slot 0.
//
// RayUvCS, one thread a triangle: the UVs of its three corners in the UV set the alpha is read with, written as three
// float2 from the mesh's place in the scene's UV buffer. Resources: the constants at uniform slot 0; the vertices and
// the 16 bit triangle list at read only storage slots 0 and 1; the UV buffer at read write slot 0.

#include "render_slots.hlsli"

static const uint kMaxBones = 80;
static const uint kBoneGroups = 3;

// ModelSkinning (models/model_work.h).
static const uint kSkinRigid = 1;
static const uint kSkinWeighted = 2;
static const uint kSkinWeightedDirect = 3;

// NativeVertex: 156 bytes, its fields at these byte offsets.
static const uint kVertexBytes = 156;
static const uint kPositionAt = 0;
static const uint kUvAt = 48;
static const uint kBoneIndicesAt = 80;
static const uint kBoneWeightsAt = 92;

// RaySkinConstants and RayUvConstants (raytracing/ray_scene.cpp), row for row.
DETIP_UNIFORMS(RaySkinConstants, 0) {
  uint4 g_Skin;               // x ModelSkinning, y the bone influences, z the palette's first register, w the vertices
  uint4 g_Blend;              // x the blend targets (at most 7), y the first triangle's place in the UV buffer (RayUvCS), z the UV set, w the triangles
  float4 g_BlendWeights[2];   // each target's weight
};

DETIP_UNIFORMS(RaySkinBones, 1) {
  float4 g_Bones[kMaxBones * 3];
};

DETIP_STORAGE(g_Vertices, 0);
DETIP_STORAGE(g_Deltas0, 1);
DETIP_STORAGE(g_Deltas1, 2);
DETIP_STORAGE(g_Deltas2, 3);
DETIP_STORAGE(g_Deltas3, 4);
DETIP_STORAGE(g_Deltas4, 5);
DETIP_STORAGE(g_Deltas5, 6);
DETIP_STORAGE(g_Deltas6, 7);
DETIP_STORAGE_RW(g_Out, 0);

float3x4 Bone(uint index) {
  const uint row = min(index, kMaxBones - 1) * 3;
  return float3x4(g_Bones[row], g_Bones[row + 1], g_Bones[row + 2]);
}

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

float3 Delta(ByteAddressBuffer deltas, uint vertex, uint target) {
  return target < g_Blend.x ? asfloat(deltas.Load3(vertex * 12)) * g_BlendWeights[target / 4][target % 4] : 0.0;
}

[numthreads(64, 1, 1)]
void RaySkinCS(uint3 id : SV_DispatchThreadID) {
  const uint vertex = id.x;
  if (vertex >= g_Skin.w) {
    return;
  }
  float3 offset = Delta(g_Deltas0, vertex, 0) + Delta(g_Deltas1, vertex, 1) + Delta(g_Deltas2, vertex, 2) + Delta(g_Deltas3, vertex, 3);
  offset += Delta(g_Deltas4, vertex, 4) + Delta(g_Deltas5, vertex, 5) + Delta(g_Deltas6, vertex, 6);
  const float3 position = asfloat(g_Vertices.Load3(vertex * kVertexBytes + kPositionAt)) + offset;
  g_Out.Store3((g_Blend.y + vertex) * 12, asuint(mul(SkinMatrix(vertex), float4(position, 1.0))));
}

uint Index(uint i) {
  const uint word = g_Deltas0.Load((i * 2) & ~3u);  // the triangle list, at slot 1 for this entry
  return (i & 1u) ? word >> 16 : word & 0xFFFFu;
}

[numthreads(64, 1, 1)]
void RayUvCS(uint3 id : SV_DispatchThreadID) {
  const uint face = id.x;
  if (face >= g_Blend.w) {
    return;
  }
  [unroll] for (uint k = 0; k < 3; ++k) {
    const uint vertex = Index(face * 3 + k);
    const uint2 uv = g_Vertices.Load2(vertex * kVertexBytes + kUvAt + g_Blend.z * 8);
    g_Out.Store2(((g_Blend.y + face) * 3 + k) * 8, uv);
  }
}
