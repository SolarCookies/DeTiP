// A rectangle of a colour or depth target cleared (frame/frame_rect_clear.cpp), as Direct3D's Clear with a rectangle
// does: a screen triangle drawn through the rectangle's scissor, at the depth the clear asks for. The constants at
// uniform slot 0 of both stages.

#include "render_slots.hlsli"

DETIP_UNIFORMS(RectClearConstants, 0) {
  float4 g_Colour;
  float g_Depth;
  float g_Unused0;  // padding as three floats, not a float3, so the block keeps std140's layout for OpenGL
  float g_Unused1;
  float g_Unused2;
};

float4 FrameRectClearVS(uint id : SV_VertexID) : SV_Position {
  const float2 uv = float2((id << 1) & 2, id & 2);
  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), g_Depth, 1.0);
}

float4 FrameRectClearPS(float4 position : SV_Position) : SV_Target {
  return g_Colour;
}
