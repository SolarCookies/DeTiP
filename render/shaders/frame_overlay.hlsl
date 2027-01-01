// The overlay (overlay/overlay.cpp): ImGui's vertices in its display space, its texture at fragment slot 0, alpha
// blended onto the swapchain image or into the front image. The constants at vertex uniform slot 0.

#include "render_slots.hlsli"

DETIP_UNIFORMS(OverlayConstants, 0) {
  float2 g_Scale;   // display space to clip space
  float2 g_Offset;
};

DETIP_TEXTURE(Texture2D<float4>, g_Image, 0);

struct VertexIn {
  float2 position : TEXCOORD0;
  float2 uv : TEXCOORD1;
  float4 colour : TEXCOORD2;
};

struct VertexOut {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 colour : TEXCOORD1;
};

VertexOut FrameOverlayVS(VertexIn input) {
  VertexOut output;
  output.position = float4(input.position * g_Scale + g_Offset, 0.0, 1.0);
  output.uv = input.uv;
  output.colour = input.colour;
  return output;
}

float4 FrameOverlayPS(VertexOut input) : SV_Target {
  return input.colour * DETIP_SAMPLE(g_Image, input.uv);
}
