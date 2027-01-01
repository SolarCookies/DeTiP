// The checker of a faded model smoothed into an even see through (frame/frame_fade_smooth.cpp). The game fades a model in
// the opaque pass by drawing every other pixel of it (render_alpha_to_mask.hlsli, the control byte 0x87); the console's
// multisampling softened the pattern, a single sample target shows it. A pixel of the model has the four pixels of what is
// behind it beside it and the other way round, so each takes half of its own colour and half of its neighbours' of the
// other kind. Both stay sharp to the pixel, and what is not beside the checker is not touched.
//
// Fragment slot 0 the picture, slot 1 the faded models drawn alone (alpha above 0 where one shows).

#include "render_slots.hlsli"

DETIP_TEXTURE(Texture2D<float4>, g_Picture, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Faded, 1);

float4 FrameFadeSmoothVS(uint id : SV_VertexID) : SV_Position {
  const float2 uv = float2((id << 1) & 2, id & 2);
  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

bool Faded(int2 pixel) { return g_Faded.Load(int3(pixel, 0)).a > 0.0; }

float4 FrameFadeSmoothPS(float4 position : SV_Position) : SV_Target {
  static const int2 kBeside[4] = {int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1)};
  uint width, height;
  g_Picture.GetDimensions(width, height);
  const int2 last = int2(width, height) - 1;
  const int2 pixel = int2(position.xy);
  const bool faded = Faded(pixel);
  float3 sum = 0.0;
  float count = 0.0;
  [unroll] for (uint k = 0; k < 4; ++k) {
    const int2 beside = clamp(pixel + kBeside[k], int2(0, 0), last);
    if (Faded(beside) != faded) {
      sum += g_Picture.Load(int3(beside, 0)).rgb;
      count += 1.0;
    }
  }
  if (count == 0.0) {
    discard;
  }
  // A pixel behind the model takes as much of it as it has of the model's pixels beside it: all four inside the model, fewer
  // along its outline, which that softens.
  const float share = faded ? 0.5 : 0.125 * count;
  const float4 own = g_Picture.Load(int3(pixel, 0));
  return float4(lerp(own.rgb, sum / max(count, 1.0), share), own.a);
}
