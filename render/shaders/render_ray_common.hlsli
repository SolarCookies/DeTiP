// What the ray query shaders share (raytracing/ray_scene.h, docs/native_sdl_raytracing.md 11.3): the scene's material
// table, a row an instance of the frame's top level (its InstanceID), and the alpha test of a candidate hit on a
// surface the raster cuts by a texture's alpha (foliage, grass cards, fences). A shader including this declares the
// three resources it reads first:
//
//   g_RayAtlas       Texture2DArray: the small copies of the alpha tested surfaces' textures, 64 by 64, a layer each
//   g_RayMaterials   ByteAddressBuffer: the rows, RayMaterialRow in ray_scene.cpp
//   g_RayUvs         ByteAddressBuffer: three float2 a triangle of each alpha tested mesh, from its row's first

// RayMaterialRow::flags.
static const uint kRayMaterialAlphaTested = 1;
static const uint kRayMaterialGround = 2;  // the garden's ground
static const uint kRayMaterialGlows = 4;   // a glowing mesh's surface (an emitter's: raytracing/ray_emitters.h)

struct RayMaterial {
  uint flags;
  uint uvs;      // the mesh's first triangle in g_RayUvs, in triangles
  uint layer;    // its texture's layer of g_RayAtlas
  uint channel;  // the channel the alpha is read from (0 x, 1 y, 2 z, 3 w)
  float reference;
  uint albedo;   // the surface's colour, RGBA8 (its albedo texture's average), for the bounce
};

RayMaterial RayMaterialOf(uint instance) {
  const uint4 a = g_RayMaterials.Load4(instance * 32);
  const uint4 b = g_RayMaterials.Load4(instance * 32 + 16);
  RayMaterial m;
  m.flags = a.x;
  m.uvs = a.y;
  m.layer = a.z;
  m.channel = a.w;
  m.reference = asfloat(b.x);
  m.albedo = b.y;
  return m;
}

// A material's colour, for the light a bounce ray brings back off it.
float3 RayAlbedo(RayMaterial m) {
  return float3(m.albedo & 0xFFu, (m.albedo >> 8) & 0xFFu, (m.albedo >> 16) & 0xFFu) * (1.0 / 255.0);
}

// Whether a candidate hit on a non opaque triangle is kept: its texture's alpha at the hit's UV against the reference,
// as the opaque pass' alpha test keeps a pixel.
bool RayAlphaKeeps(uint instance, uint primitive, float2 barycentrics) {
  const RayMaterial m = RayMaterialOf(instance);
  if ((m.flags & kRayMaterialAlphaTested) == 0) {
    return true;
  }
  const uint at = (m.uvs + primitive) * 24;
  const float2 a = asfloat(g_RayUvs.Load2(at));
  const float2 b = asfloat(g_RayUvs.Load2(at + 8));
  const float2 c = asfloat(g_RayUvs.Load2(at + 16));
  const float2 uv = a + (b - a) * barycentrics.x + (c - a) * barycentrics.y;
  const float4 texel = g_RayAtlas.SampleLevel(g_RayAtlasSampler, float3(uv, float(m.layer)), 0.0);
  return texel[min(m.channel, 3u)] >= m.reference;
}
