// A depth target read into a colour texture (frame/frame_depth_resolve.cpp): each pixel of the destination rectangle
// reads the depth at the same place in the depth target, moved by the source offset, and writes it to red. The
// constants at fragment uniform slot 0, the depth at fragment slot 0.

#include "render_slots.hlsli"

DETIP_UNIFORMS(DepthResolveConstants, 0) {
  int2 g_SourceOffset;  // source pixel minus destination pixel
};

DETIP_TEXTURE(Texture2D<float>, g_Depth, 0);

float4 FrameDepthResolveVS(uint id : SV_VertexID) : SV_Position {
  const float2 uv = float2((id << 1) & 2, id & 2);
  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

float4 FrameDepthResolvePS(float4 position : SV_Position) : SV_Target {
  const float depth = g_Depth.Load(int3(int2(position.xy) + g_SourceOffset, 0));
  return float4(depth, 0.0, 0.0, 1.0);
}
