// The frame's glowing particles as emitters (raytracing/ray_emitters.h, docs/native_sdl_raytracing.md 19): each quad the
// renderer picked from the particles' draws (the brightest and largest of the glowing ones, raytracing/ray_scene.h
// RayGlowQuad), already in the world, written as two emitter triangles with their powers beside the glowing meshes'.
//
//   RayEmitterQuadCS  a thread a triangle: the quad's corners 0, 1, 2 or 0, 2, 3, their UVs, and its power
//                     (render_ray_emit.hlsli EmitterWrite).
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the glowing textures at texture
// slot 0; the quads at read only storage slot 0 (register t1); the triangles and the powers at read write slots 0 and 1.
//
// A quad (six rows of four words, ray_emitters.cpp QuadRow): its four corners in the world (three rows), their UVs (two
// rows), what its texels are scaled by (rgb) and its texture's layer (low 16 bits) and its triangles' flags (high 16 bits).

#include "render_slots.hlsli"

static const uint kQuadBytes = 96;

DETIP_UNIFORMS(RayEmitterQuadConstants, 0) {
  uint4 g_Quads;  // x the quads, y the first triangle's place in the list
};

DETIP_TEXTURE(Texture2DArray<float4>, g_EmitTextures, 0);
DETIP_STORAGE(g_QuadRows, 1);
DETIP_STORAGE_RW(g_Triangles, 0);
DETIP_STORAGE_RW(g_Powers, 1);

#define DETIP_EMITTER_TEXELS
#define DETIP_EMITTER_WRITES
#include "render_ray_emit.hlsli"

[numthreads(64, 1, 1)]
void RayEmitterQuadCS(uint3 id : SV_DispatchThreadID) {
  const uint quad = id.x >> 1;
  if (quad >= g_Quads.x) {
    return;
  }
  const uint at = quad * kQuadBytes;
  const float4 a = asfloat(g_QuadRows.Load4(at));
  const float4 b = asfloat(g_QuadRows.Load4(at + 16));
  const float4 c = asfloat(g_QuadRows.Load4(at + 32));
  const float4 d = asfloat(g_QuadRows.Load4(at + 48));
  const float4 e = asfloat(g_QuadRows.Load4(at + 64));
  const uint4 f = g_QuadRows.Load4(at + 80);
  const float3 corners[4] = {a.xyz, float3(a.w, b.xy), float3(b.zw, c.x), c.yzw};
  const float2 uvs[4] = {d.xy, d.zw, e.xy, e.zw};
  // The first half 0, 1, 2; the second 0, 2, 3.
  const uint second = id.x & 1u;
  const uint k1 = 1u + second;
  const uint k2 = 2u + second;
  const uint layer = f.w & 0xFFFFu;
  const uint flags = f.w >> 16;
  EmitterWrite(g_Quads.y + id.x, corners[0], corners[k1], corners[k2], uvs[0], uvs[k1], uvs[k2], layer | (kEmitterNone << 16), flags, asfloat(f.xyz));
}
