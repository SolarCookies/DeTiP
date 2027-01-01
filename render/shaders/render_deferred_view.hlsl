// Native: the Deferred Pass option's views (docs/native_deferred.md 11.19, deferred/deferred_debug_view.h): one of the
// deferred renderer's buffers or passes drawn readably over the viewport it is given, the whole screen or one of Debug's
// tiles. The source is at fragment texture slot 0 (a draw group's second drawing at slot 1); g_Mode.x says how to read
// it.

#include "render_slots.hlsli"
#include "render_gbuffer.hlsli"

DETIP_UNIFORMS(DeferredViewConstants, 0) {
  row_major float4x4 g_InvViewProjection;  // the lit camera's clip space back to the world (Depth)
  float4 g_ViewViewport;                   // its viewport in the source's pixels: x, y, width, height
  float4 g_Camera;                         // xyz where it stands, w 1 when the scene's depth is reversed
  uint4 g_Mode;                            // x the reading below, y the light rows' kinds (2 bits a row), zw the source's size
};

DETIP_TEXTURE(Texture2D<float4>, g_Source, 0);
DETIP_TEXTURE(Texture2D<float4>, g_OverWhite, 1);

// g_Mode.x, as deferred_debug_view.cpp's ViewReading.
static const uint kReadColour = 0;     // its colour, filtered
static const uint kReadNormal = 1;     // the G-buffer's normal target: the normal in the world as a colour
static const uint kReadDepth = 2;      // the scene's depth: the distance from the camera, near dark, far light
static const uint kReadLightRows = 3;  // the G-buffer's normal target: which lighting's row lit the pixel
static const uint kReadRed = 4;        // its red as grey
static const uint kReadGreen = 5;      // its green as grey
static const uint kReadInactive = 6;   // nothing this frame: a dark tile
static const uint kReadDepthMap = 7;   // a shadow map's depth, its far end white and what casts darker
static const uint kReadGroup = 8;      // a draw group drawn alone over black (the source) and over white (slot 1)

// The light table's kinds (deferred/deferred_lighting.h LightKind).
static const uint kKindSun = 0;
static const uint kKindGround = 1;
static const uint kKindRace = 3;

static const float kFarthest = 4000.0;  // the distance the depth view reaches white at

struct ViewInterpolators {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

ViewInterpolators DeferredViewVS(uint id : SV_VertexID) {
  ViewInterpolators o;
  o.uv = float2((id << 1) & 2, id & 2);
  o.position = float4(o.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
  return o;
}

float3 Grey(float value) { return saturate(value).xxx; }

// The distance from the camera of the point at a pixel of the source, from its depth.
float DistanceAt(float2 pixel, float depth) {
  const float2 ndc = float2((pixel.x - g_ViewViewport.x) / g_ViewViewport.z * 2.0 - 1.0, 1.0 - (pixel.y - g_ViewViewport.y) / g_ViewViewport.w * 2.0);
  const float z = g_Camera.w > 0.5 ? 1.0 - depth : depth;  // the reversed depth undone into the game's
  const float4 world = mul(float4(ndc, z, 1.0), g_InvViewProjection);
  if (abs(world.w) < 1e-6) {
    return kFarthest;  // the far plane at infinity: the sky
  }
  return length(world.xyz / world.w - g_Camera.xyz);
}

float3 LightRowColour(uint flags) {
  if ((flags & kGBufferWritten) == 0) {
    return 0.0;
  }
  if (flags & kGBufferPinata) {
    return float3(0.3, 0.95, 0.95);
  }
  const uint row = flags >> kGBufferRowShift;
  const uint kind = (g_Mode.y >> (min(row, 11u) * 2)) & 3u;
  float3 colour = kind == kKindSun ? float3(1.0, 0.78, 0.25) : kind == kKindGround ? float3(0.3, 0.55, 1.0) : kind == kKindRace ? float3(0.45, 0.85, 0.3) : float3(1.0, 0.4, 0.7);
  return colour * (1.0 - 0.18 * float(row % 4));  // a second row of a kind a shade darker
}

float4 DeferredViewPS(ViewInterpolators i) : SV_Target0 {
  const uint reading = g_Mode.x;
  if (reading == kReadInactive) {
    return float4(0.06, 0.06, 0.07, 1.0);
  }
  if (reading == kReadColour) {
    return float4(DETIP_SAMPLE_LEVEL(g_Source, i.uv, 0.0).rgb, 1.0);
  }
  if (reading == kReadGroup) {
    // What shows through the group is the white less the black; the rest is how much the group covers, and the black
    // drawing over it is the group's own colour at full strength (a fur shell or a puff of smoke as bright as it is,
    // not darkened by the black behind it). Where nothing covers (all shows through) the black drawing is kept as it
    // is: nothing, or what adds its light without covering (a glowing particle).
    const float3 over_black = DETIP_SAMPLE_LEVEL(g_Source, i.uv, 0.0).rgb;
    const float3 over_white = DETIP_SAMPLE_LEVEL(g_OverWhite, i.uv, 0.0).rgb;
    const float3 through = over_white - over_black;
    const float covered = 1.0 - saturate(max(through.r, max(through.g, through.b)));
    return float4(covered > 1.0 / 255.0 ? saturate(over_black / covered) : saturate(over_black), 1.0);
  }
  const float2 size = float2(g_Mode.zw);
  const float2 pixel = min(floor(i.uv * size), size - 1.0) + 0.5;
  const float4 texel = g_Source.Load(int3(int2(pixel), 0));
  float3 colour = 0.0;
  if (reading == kReadNormal) {
    const uint flags = uint(texel.w + 0.5);
    colour = (flags & kGBufferWritten) != 0 ? OctahedralDecode(texel.xy) * 0.5 + 0.5 : 0.0;
  } else if (reading == kReadDepth) {
    colour = Grey(log2(1.0 + DistanceAt(pixel, texel.x)) / log2(1.0 + kFarthest));
  } else if (reading == kReadLightRows) {
    colour = LightRowColour(uint(texel.w + 0.5));
  } else if (reading == kReadRed) {
    colour = Grey(texel.x);
  } else if (reading == kReadGreen) {
    colour = Grey(texel.y);
  } else if (reading == kReadDepthMap) {
    colour = Grey(pow(saturate(texel.x), 4.0));  // the casters' depths sit close under the clear's 1: spread them
  }
  return float4(colour, 1.0);
}
