// The ray traced bounce read at the frame's pixels (raytracing/ray_bounce.h, docs/native_sdl_raytracing.md 13): at half
// the frame's resolution, from the point the full resolution pixel at twice its place shows, the eight probes round it
// (render_ray_bounce.hlsl), each weighted by where the point lies between them and by which side of the surface it is
// on (a probe behind the surface counts little, so light does not come through a wall), read in the normal's direction
// from their ambient cubes.
//
//   RayBounceApplyCS   a thread a half resolution pixel: the bounce and the glow (times their strengths) as six halves
//                      and the point's distance from the camera, 16 bytes (render_ray_read.hlsli RayBounceRead reads
//                      them back at full resolution)
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the scene's depth and the
// G-buffer's normal at texture slots 0 and 1; this frame's probes at read only storage slot 2; the result at read write
// slot 0.

#include "render_slots.hlsli"
#include "render_gbuffer.hlsli"
#include "render_ray_bounce_common.hlsli"

DETIP_UNIFORMS(RayBounceApplyConstants, 0) {
  row_major float4x4 g_InvViewProjection;  // the game's clip space back to the world
  float4 g_Viewport;                       // the fill's viewport in pixels: x, y, width, height
  float4 g_Camera;                         // xyz the camera's place
  int4 g_GridCell;                         // xyz the grid's first cell
  float4 g_Grid;                           // x the spacing, y the normal's offset in cells, z the bounce's strength, w the glow's
  uint4 g_Params;                          // x, y the half resolution's size, z 1 when the depth is reversed, w 1 for a test's view
  uint4 g_GridSize;                        // xyz the grid's size
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);
DETIP_TEXTURE(Texture2D<float4>, g_GNormal, 1);
DETIP_STORAGE(g_Probes, 2);
DETIP_STORAGE_RW(g_Result, 0);

float3 BounceWorldOf(float2 pixel, float depth) {
  const float2 ndc = float2((pixel.x - g_Viewport.x) / g_Viewport.z * 2.0 - 1.0, 1.0 - (pixel.y - g_Viewport.y) / g_Viewport.w * 2.0);
  const float z = g_Params.z != 0 ? 1.0 - depth : depth;
  const float4 world = mul(float4(ndc, z, 1.0), g_InvViewProjection);
  return world.xyz / world.w;
}

uint PackHalves(float a, float b) { return f32tof16(a) | (f32tof16(b) << 16); }

[numthreads(8, 8, 1)]
void RayBounceApplyCS(uint3 id : SV_DispatchThreadID) {
  if (id.x >= g_Params.x || id.y >= g_Params.y) {
    return;
  }
  const uint out_at = (id.y * g_Params.x + id.x) * 16;
  const int2 texel = int2(id.xy * 2);
  const float4 packed = g_GNormal.Load(int3(texel, 0));
  const uint flags = uint(packed.w + 0.5);
  if ((flags & kGBufferWritten) == 0) {
    g_Result.Store4(out_at, uint4(0u, 0u, 0u, 0u));  // no surface: no distance
    return;
  }
  const float2 pixel = float2(texel) + 0.5;
  const float3 world = BounceWorldOf(pixel, g_Depth.Load(int3(texel, 0)));
  const float3 n = normalize(OctahedralDecode(packed.xy));
  BounceGrid grid;
  grid.cell = g_GridCell.xyz;
  grid.size = g_GridSize.xyz;
  grid.params = g_Grid;
  grid.camera = g_Camera.xyz;
  grid.result = g_Params.xy;
  float3 bounce, glow;
  float fade;
  BounceProbesAt(g_Probes, grid, world, n, true, bounce, glow, fade);
  if (g_Params.w != 0) {
    // A test's view (DETIP_BOUNCE_VIEW=1): red where the grid covers the point, green the glow, blue the bounce.
    bounce = float3(fade * 0.25, max(max(glow.r, glow.g), glow.b) * 8.0, max(max(bounce.r, bounce.g), bounce.b) * 4.0);
  }
  const float distance = length(world - g_Camera.xyz);
  g_Result.Store4(out_at, uint4(PackHalves(bounce.r, bounce.g), PackHalves(bounce.b, glow.r), PackHalves(glow.g, glow.b), asuint(distance)));
}
