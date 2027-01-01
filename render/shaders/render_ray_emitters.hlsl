// The frame's emitters built (raytracing/ray_emitters.h, docs/native_sdl_raytracing.md 18 and 19): the triangles of the
// glowing meshes (the ray scene's glowing draws, and the glowing draws it does not hold: the cursor's tops) in the world
// with the light their texels give, and their powers (render_ray_emitter_scan.hlsl sums them). The glowing particles'
// quads are render_ray_emitter_quads.hlsl's.
//
//   RayEmitterBuildCS  a dispatch a glowing mesh, a thread a triangle: its corners in the world (the mesh's vertices
//                      through its instance's matrix, or a posed mesh's positions of this frame), their UVs in the
//                      glowing texture's set, its area and normal, and its power (render_ray_emit.hlsli EmitterWrite).
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the glowing textures at texture
// slot 0; the mesh's vertices (NativeVertex, models/model_vertex.h), its 16 bit triangle list and a posed mesh's
// positions at read only storage slots 0 to 2 (registers t1 to t3); the triangles and the powers at read write slots 0
// and 1.

#include "render_slots.hlsli"

// NativeVertex: 156 bytes, its position at 0 and its four UV sets from 48.
static const uint kVertexBytes = 156;
static const uint kUvAt = 48;

DETIP_UNIFORMS(RayEmitterConstants, 0) {
  row_major float3x4 g_Transform;  // the mesh's object to world rows
  uint4 g_Mesh;                    // x its triangles, y the first one's place, z 1 when posed, w the first posed vertex
  uint4 g_Texture;                 // x the glowing texture's layer (kEmitterNone for none), z the triangles' flags, w the UV set
  float4 g_Scale;                  // rgb what its texels are scaled by
};

DETIP_TEXTURE(Texture2DArray<float4>, g_EmitTextures, 0);
DETIP_STORAGE(g_Vertices, 1);
DETIP_STORAGE(g_Indices, 2);
DETIP_STORAGE(g_Positions, 3);
DETIP_STORAGE_RW(g_Triangles, 0);
DETIP_STORAGE_RW(g_Powers, 1);

// The build writes the triangles and powers, so it takes only render_ray_emit.hlsli's layout, texels and writing.
#define DETIP_EMITTER_TEXELS
#define DETIP_EMITTER_WRITES
#include "render_ray_emit.hlsli"

uint Index(uint i) {
  const uint word = g_Indices.Load((i * 2) & ~3u);
  return (i & 1u) ? word >> 16 : word & 0xFFFFu;
}

float3 PositionOf(uint vertex) {
  const float3 p = g_Mesh.z != 0 ? asfloat(g_Positions.Load3((g_Mesh.w + vertex) * 12)) : asfloat(g_Vertices.Load3(vertex * kVertexBytes));
  return mul(g_Transform, float4(p, 1.0));
}

float2 UvOf(uint vertex) {
  return asfloat(g_Vertices.Load2(vertex * kVertexBytes + kUvAt + min(g_Texture.w, 3u) * 8));
}

[numthreads(64, 1, 1)]
void RayEmitterBuildCS(uint3 id : SV_DispatchThreadID) {
  const uint face = id.x;
  if (face >= g_Mesh.x) {
    return;
  }
  const uint i0 = Index(face * 3);
  const uint i1 = Index(face * 3 + 1);
  const uint i2 = Index(face * 3 + 2);
  EmitterWrite(g_Mesh.y + face, PositionOf(i0), PositionOf(i1), PositionOf(i2), UvOf(i0), UvOf(i1), UvOf(i2), g_Texture.x, g_Texture.z, g_Scale.rgb);
}
