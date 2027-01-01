// The smoke test's tile pass (render_smoke.cpp): one installed texture per tile, in fragment slot 0 (2D) or 1 (a cube)
// as render_slots.hlsli lays them out. A tile is a rectangle in clip space; its texture is sampled, or one of its levels
// read, or (for a cube) seen as a turning ball. Alpha shows over a checker board.

#include "render_slots.hlsli"

DETIP_TEXTURE(Texture2D<float4>, g_Tile, 0);
DETIP_TEXTURE(TextureCube<float4>, g_TileCube, 1);

DETIP_UNIFORMS(SmokeConstants, 0) {
  float4 g_Rect;     // left, top, right, bottom in clip space
  uint4 g_Texture;   // z how it is read (0 sampled, 1 one level, 2 a cube), w the level
  float4 g_Params;   // x the cube's turn in radians, y 1 to show alpha over a checker board
};
struct VertexOut {
  float4 position : SV_Position;
  float2 uv : TEXCOORD;
};

// A triangle strip of four corners.
VertexOut SmokeTileVS(uint id : SV_VertexID) {
  const float2 corner = float2(id & 1, id >> 1);
  VertexOut output;
  output.position = float4(lerp(g_Rect.x, g_Rect.z, corner.x), lerp(g_Rect.y, g_Rect.w, corner.y), 0.0, 1.0);
  output.uv = corner;
  return output;
}

float3 Checker(float2 position) {
  const uint2 cell = uint2(position) / 8;
  return ((cell.x ^ cell.y) & 1) ? float3(0.45, 0.45, 0.45) : float3(0.3, 0.3, 0.3);
}

float4 ReadTile(float2 uv) {
  if (g_Texture.z == 1) {
    return DETIP_SAMPLE_LEVEL(g_Tile, uv, float(g_Texture.w));
  }
  if (g_Texture.z == 2) {
    // The tile as a ball: its point's normal is the direction the cube is read in, turned about the up axis.
    const float2 p = uv * 2.0 - 1.0;
    const float r2 = dot(p, p);
    if (r2 > 1.0) {
      return float4(0.0, 0.0, 0.0, 0.0);
    }
    const float3 n = float3(p.x, -p.y, sqrt(1.0 - r2));
    const float s = sin(g_Params.x), c = cos(g_Params.x);
    return DETIP_SAMPLE(g_TileCube, float3(c * n.x + s * n.z, n.y, -s * n.x + c * n.z));
  }
  return DETIP_SAMPLE(g_Tile, uv);
}

float4 SmokeTilePS(VertexOut input) : SV_Target {
  const float4 texel = ReadTile(input.uv);
  if (g_Params.y == 0.0) {
    return float4(texel.rgb, 1.0);
  }
  return float4(lerp(Checker(input.position.xy), texel.rgb, saturate(texel.a)), 1.0);
}
