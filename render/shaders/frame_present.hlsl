// The present pass (frame/frame_present.cpp): the frame's front image onto the swapchain image, fitted to the window by
// the vertex shader's scale, black around it, through the game's gamma ramp (D3DDevice_SetGammaRamp, 256 entries per
// channel). The constants at uniform slot 0 of the vertex stage; the front image at fragment slot 0, the ramp at 1.

#include "render_slots.hlsli"

DETIP_UNIFORMS(PresentConstants, 0) {
  float2 g_Scale;  // the image's size as a fraction of the window's
  float2 g_Offset;
};

DETIP_TEXTURE(Texture2D<float4>, g_FrontBuffer, 0);
DETIP_TEXTURE(Texture2D<float4>, g_GammaRamp, 1);

struct VertexOut {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

// One triangle covering the image's rectangle; uv runs past 1 outside it.
VertexOut FramePresentVS(uint id : SV_VertexID) {
  const float2 uv = float2((id << 1) & 2, id & 2);
  VertexOut output;
  output.position = float4((uv * float2(2.0, -2.0) + float2(-1.0, 1.0)) * g_Scale + g_Offset, 0.0, 1.0);
  output.uv = uv;
  return output;
}

float3 ApplyGammaRamp(float3 color) {
  const float3 x = saturate(color) * 255.0;
  const int3 lo = int3(floor(x));
  const int3 hi = min(lo + 1, 255);
  const float3 f = x - float3(lo);
  return float3(lerp(g_GammaRamp.Load(int3(lo.r, 0, 0)).r, g_GammaRamp.Load(int3(hi.r, 0, 0)).r, f.r), lerp(g_GammaRamp.Load(int3(lo.g, 0, 0)).g, g_GammaRamp.Load(int3(hi.g, 0, 0)).g, f.g), lerp(g_GammaRamp.Load(int3(lo.b, 0, 0)).b, g_GammaRamp.Load(int3(hi.b, 0, 0)).b, f.b));
}

float4 FramePresentPS(VertexOut input) : SV_Target {
  if (any(input.uv > 1.0)) {
    return float4(0.0, 0.0, 0.0, 1.0);
  }
  return float4(ApplyGammaRamp(DETIP_SAMPLE_LEVEL(g_FrontBuffer, input.uv, 0.0).rgb), 1.0);
}

// The same for an 8 bit image of the target's own size, whose every value is one of the ramp's entries: none is between two.
float4 FramePresentSamePS(VertexOut input) : SV_Target {
  const int3 entry = int3(saturate(DETIP_SAMPLE_LEVEL(g_FrontBuffer, input.uv, 0.0).rgb) * 255.0 + 0.5);
  return float4(g_GammaRamp.Load(int3(entry.r, 0, 0)).r, g_GammaRamp.Load(int3(entry.g, 0, 0)).g, g_GammaRamp.Load(int3(entry.b, 0, 0)).b, 1.0);
}
