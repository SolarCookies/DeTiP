// The screen mask's sun shadow from the ray traced shadows (raytracing/ray_lighting.h, docs/native_sdl_raytracing.md
// 12): drawn into the screen mask's red (render_terrain.hlsl: x the sun's shadow) after the rays, so the grass shells,
// which the deferred path draws forward after its lighting and which read their shadow from the mask, take the ray
// traced shadow of the ground under them instead of the game's shadow map's. The mask's other channels (the objects'
// occlusion, the grass's length and dryness) are kept by the pipeline's write mask.
//
// Resources (render_slots.hlsli): the constants at fragment uniform slot 0, the scene's depth at fragment slot 0 and
// the ray traced lighting's history after it (storage slot 1).

#include "render_slots.hlsli"
#include "render_ray_read.hlsli"

DETIP_UNIFORMS(RayMaskConstants, 0) {
  row_major float4x4 g_InvViewProjection;  // the game's clip space back to the world
  float4 g_Viewport;                       // the fill's viewport in pixels: x, y, width, height
  float4 g_Camera;                         // xyz the camera's place
  uint4 g_Params;                          // x, y the history's size, z 1 when the scene's depth is reversed
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);
DETIP_STORAGE(g_RayLight, 1);

float4 RayScreenMaskPS(float4 position : SV_Position) : SV_Target0 {
  const float depth = g_Depth.Load(int3(int2(position.xy), 0));
  const float2 ndc = float2((position.x - g_Viewport.x) / g_Viewport.z * 2.0 - 1.0, 1.0 - (position.y - g_Viewport.y) / g_Viewport.w * 2.0);
  const float z = g_Params.z ? 1.0 - depth : depth;
  const float4 world = mul(float4(ndc, z, 1.0), g_InvViewProjection);
  const float distance = length(world.xyz / world.w - g_Camera.xyz);
  const float lit = RayLightRead(g_RayLight, g_Params.xy, position.xy, distance).x;
  return float4(1.0 - lit, 0.0, 0.0, 0.0);
}
