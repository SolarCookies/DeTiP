// The deferred renderer's lighting pass (docs/native_deferred.md 2, deferred/deferred_lighting.h): every pixel the
// G-buffer fills wrote (render_gbuffer.hlsli) lit by its row of the frame's light table with the game's own maths,
// shared with the forward shaders through render_lighting.hlsli. A row's kind says whose maths:
//
//   sun     a model lit by the sun (render_model.hlsl ModelPS): colour = B' * (D + A) + S' * spec + R' * rim + E', with
//           D the sun's diffuse in its shadow plus the sky's light, spec the sun's specular in its shadow, and rim the
//           sun's light in its shadow
//   room    a model lit by a room's point lights (draw modes 5 and 6): D and spec the room's lights, rim the ambient
//   ground  the ground (render_terrain.hlsl TerrainGroundPS): its own normal, its own second light and its shadow from
//           the screen mask, which its fill kept
//   race    the race's track (render_race.hlsl): its ground's own light, or its perimeter meshes' (the ground's maths
//           with no second light), in the race's sun shadow, which its fill kept
//
// then the game's tone curve where the draw had it. Pixels no fill wrote are left as they are (the scene's clear
// colour).
//
// The mods' packets may glow (docs/native_fabric_packets.md 4.7). A frame with such ground is lit by the same pass compiled
// once more with DETIP_GROUND_GLOW (render_deferred_ground_glow.hlsl), whose ground adds the emissive its fill wrote; the
// game's own ground has none.
//
// With the improved lighting's point lights (docs/native_deferred.md 11.8) the sun lit models and the ground also take
// the frame's point lights, by night most of all; room lit models do not (the rooms' own lights light them).
//
// Resources (render_slots.hlsli): the constants at fragment uniform slot 0, the rooms at slot 1; the G-buffer at
// fragment slots 0 to 4, the scene's depth at 5, the sun's (or the spots') shadow maps at 6 and 7, the two rooms'
// projected light textures at 8 and 9, 10 and 11, and the point lights' storage buffer after them (slot 12).
//
// With ray tracing (docs/native_sdl_raytracing.md 12) the ray traced lighting's history (render_ray_read.hlsli) stands
// in for the shadow maps (the sun's, the rooms' spots and cube), gives the point lights shadows, and stands in for Soft
// Occlusion, as g_Ray says; the ray traced bounce (13) adds the light that comes back off what is round each point.

#include "render_slots.hlsli"
#include "render_gbuffer.hlsli"
#include "render_lighting.hlsli"

static const uint kMaxLightRows = 12;  // deferred/deferred_lighting.h
static const uint kMaxRooms = 2;

// SunShadow.
static const uint kShadowSingle = 1;
static const uint kShadowDual = 2;

// LightKind.
static const uint kKindSun = 0;
static const uint kKindGround = 1;
static const uint kKindRoom = 2;
static const uint kKindRace = 3;

// RaceLight (deferred/deferred_lighting.h), a race row's shadow.w.
static const uint kRaceTrack = 0;
static const uint kRacePerimeter = 1;

// LightRow (deferred/deferred_lighting.h), row for row.
struct LightRow {
  float4 sun_direction;    // the way the light travels
  float4 sun_colour;
  float4 extra_colour;
  float4 extra_direction;  // the ground's second light: the way it travels
  float4 ambient;
  float4 camera_position;
  row_major float4x4 inner_shadow;  // a room: the world to the first light's projective space
  row_major float4x4 outer_shadow;  // a room: to the second light's
  float4 inner_depth;               // a room: the first spot's shadow depth row
  float4 outer_depth;
  uint4 shadow;  // x the sun's shadow (none, single, dual), y 1 when the outer map's border fades, z the kind, w the room (a race row: RaceLight)
};

// RoomRow (deferred/deferred_lighting.h), row for row.
struct RoomRow {
  float4 colour[2];
  float4 position[2];
  float4 depth_w[2];
  float4 orientation[3];
  float4 unit_position;
  uint4 flags;  // x the room's bits of the models' flags (render_lighting.hlsli kRoom*)
};

DETIP_UNIFORMS(LightingConstants, 0) {
  row_major float4x4 g_InvViewProjection;  // the game's clip space back to the world
  float4 g_Viewport;                       // the fill's viewport in pixels: x, y, width, height
  uint4 g_Params;                          // x the rows, y 1 when the scene's depth is reversed, z native: the improved looks' strengths (Look), w what the pass writes (kOutput*)
  float4 g_RayCamera;                      // the ray traced lighting's camera, its distances' origin
  uint4 g_Ray;                             // its history's width and height, z kRayTraced*, w the occlusion's strength (100 the house style's)
  LightRow g_Rows[kMaxLightRows];
};

DETIP_UNIFORMS(RoomConstants, 1) {
  RoomRow g_Rooms[kMaxRooms];
};

DETIP_TEXTURE(Texture2D<float4>, g_GBase, 0);
DETIP_TEXTURE(Texture2D<float4>, g_GNormal, 1);
DETIP_TEXTURE(Texture2D<float4>, g_GSpecular, 2);
DETIP_TEXTURE(Texture2D<float4>, g_GRim, 3);
DETIP_TEXTURE(Texture2D<float4>, g_GEmissive, 4);
DETIP_TEXTURE(Texture2D<float>, g_Depth, 5);
DETIP_TEXTURE(Texture2D<float4>, g_InnerShadowMap, 6);
DETIP_TEXTURE(Texture2D<float4>, g_OuterShadowMap, 7);
DETIP_TEXTURE(Texture2D<float4>, g_Room0Projector0, 8);
DETIP_TEXTURE(Texture2D<float4>, g_Room0Projector1, 9);
DETIP_TEXTURE(Texture2D<float4>, g_Room1Projector0, 10);
DETIP_TEXTURE(Texture2D<float4>, g_Room1Projector1, 11);
// The screen mask (render_terrain.hlsl TerrainScreenMaskPS: x the ground's shadow), for Soft Shadows on the ground.
DETIP_TEXTURE(Texture2D<float4>, g_ScreenMask, 12);
// Mode 5's second light's cube shadow, its faces side by side (render_lighting.hlsli CubeShadowOf).
DETIP_TEXTURE(Texture2D<float4>, g_CubeShadowMap, 13);
// Each room's mode 5 second light's gobo when it is a cube texture (the house props' volume lights).
DETIP_TEXTURE(TextureCube<float4>, g_Room0GoboCube, 14);
DETIP_TEXTURE(TextureCube<float4>, g_Room1GoboCube, 15);
// The improved lighting's point lights (render_lighting.hlsli PointLightsAt): a header of 0 lights when it is off.
DETIP_STORAGE(g_PointLights, 16);
// The ray traced lighting's history, when g_Ray.z says there is one.
DETIP_STORAGE(g_RayLight, 17);
// The ray traced bounce's result (render_ray_bounce_apply.hlsl), when g_Ray.z says there is one.
DETIP_STORAGE(g_RayBounce, 18);
// The ray traced lights' result (render_ray_direct_accumulate.hlsl), when g_Ray.z says there is one.
DETIP_STORAGE(g_RayDirect, 19);

#include "render_ray_read.hlsli"

// g_Ray.z.
static const uint kRayTracedShadows = 1;
static const uint kRayTracedOcclusion = 2;
static const uint kRayBounce = 8;  // the ray traced bounce's light, added to every surface's in its own colour
static const uint kRayDirect = 32;  // the ray traced lights' light in the point lights' place (docs/native_sdl_raytracing.md 17)
static const uint kRayBounceView = 16;  // a test's view of the bounce (DETIP_BOUNCE_VIEW): red where its grid covers the point, green the glow, blue the bounce
static const uint kLightTestWhite = 64;  // the white light test (render/render_quality.h LightTest): every surface white but what glows
static const uint kRayView = 4;  // a test's view of the results (DETIP_RAY_VIEW): the traced shadow in red against the game's (its map's, or the screen mask's on the ground) in green, the openness in blue

// g_Params.w: what the pass writes. The lit scene, or for the Deferred Pass option's views (deferred/deferred_debug_view.h)
// one of its parts alone.
static const uint kOutputLit = 0;
static const uint kOutputLight = 1;   // the light, as if every surface were white
static const uint kOutputTerms = 2;   // the sun's shadow in red, the occlusion's openness in green
static const uint kOutputPools = 3;   // the improved lighting's point lights' light
static const uint kOutputBounce = 4;  // the ray traced bounce's light

// The ray traced lights' light at a pixel (docs/native_sdl_raytracing.md 17): the 3 by 3 half resolution pixels round it
// weighted by distance and by how near their surface is to the pixel's, so the light keeps the shape of its shadows and
// does not bleed over an edge; the light that lights the surface's colour and the light that tints it together.
float3 RayDirectRead(float2 pixel, float distance) {
  const uint2 size = g_Ray.xy;
  const float2 h = pixel * 0.5 - 0.5;
  const int2 middle = int2(round(h));
  float3 sum = 0.0;
  float weight = 0.0;
  float3 nearest_light = 0.0;
  float nearest = 1e30;
  for (int y = -1; y <= 1; ++y) {
    for (int x = -1; x <= 1; ++x) {
      const int2 p = middle + int2(x, y);
      if (any(p < 0) || any(p >= int2(size))) {
        continue;
      }
      const uint at = (uint(p.y) * size.x + uint(p.x)) * 24;
      const uint3 v = g_RayDirect.Load3(at);
      const float d = asfloat(g_RayDirect.Load(at + 12));
      if (d <= 0.0) {
        continue;
      }
      const float3 l = float3(f16tof32(v.x), f16tof32(v.x >> 16), f16tof32(v.y)) + float3(f16tof32(v.y >> 16), f16tof32(v.z), f16tof32(v.z >> 16));
      const float gap = abs(d - distance);
      if (gap < nearest) {
        nearest = gap;
        nearest_light = l;
      }
      if (gap > distance * 0.02 + 0.05) {
        continue;
      }
      const float2 off = float2(p) - h;
      const float w = exp(-dot(off, off) * 1.5);
      sum += l * w;
      weight += w;
    }
  }
  // Rolled off as it grows, so a surface right by a strong light does not wash out to white.
  const float3 l = weight > 1e-4 ? sum / weight : nearest_light;
  return l / (1.0 + 0.1 * max(max(l.r, l.g), l.b));
}

float4 DeferredLightVS(uint id : SV_VertexID) : SV_Position {
  const float2 uv = float2((id << 1) & 2, id & 2);
  return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

// The pixel's point in the world, from the scene's depth and the camera the fill drew with.
float3 WorldOf(float2 pixel, float depth) {
  const float2 ndc = float2((pixel.x - g_Viewport.x) / g_Viewport.z * 2.0 - 1.0, 1.0 - (pixel.y - g_Viewport.y) / g_Viewport.w * 2.0);
  const float z = g_Params.y ? 1.0 - depth : depth;  // the reversed depth undone into the game's
  const float4 world = mul(float4(ndc, z, 1.0), g_InvViewProjection);
  return world.xyz / world.w;
}

// The sun's shadow a model's row receives at the point.
float SunShadowAt(LightRow row, float3 world) {
  if (row.shadow.x == kShadowDual) {
    const float4 cascades = float4(Projected(mul(float4(world, 1.0), row.outer_shadow)), Projected(mul(float4(world, 1.0), row.inner_shadow)));
    return DualShadowOf(g_InnerShadowMap, g_OuterShadowMap, world, cascades, row.inner_depth, row.outer_depth, row.shadow.y != 0);
  }
  if (row.shadow.x == kShadowSingle) {
    return SingleShadowOf(g_InnerShadowMap, world, Projected(mul(float4(world, 1.0), row.inner_shadow)), row.inner_depth);
  }
  return 1.0;
}

// Native: the improved lighting's softer looks (docs/native_deferred.md 11.14, render/render_quality.h), each a byte of
// g_Params.z, 100 the house style's strength and 0 off: soft shadows (bits 0 to 7), soft occlusion (8 to 15) and paper
// light (16 to 23).
float Look(uint shift) { return float((g_Params.z >> shift) & 0xFFu) * 0.01; }

// A wider, smoother sample of a shadow map than the game's five point taps: 8 taps on a disc of `radius` texels, each the
// lit share of its four nearest texels weighted by where it falls between them, so an edge fades over a few texels.
float SoftShadowTaps(Texture2D<float4> map, float2 uv, float depth, float radius) {
  uint width, height;
  map.GetDimensions(width, height);
  const int2 size = int2(width, height);
  static const float2 kDisc[8] = {float2(-0.613, 0.617), float2(0.170, -0.040), float2(-0.299, -0.792), float2(0.645, 0.493), float2(-0.651, -0.198), float2(0.421, -0.715), float2(-0.106, 0.953), float2(0.962, -0.135)};
  float lit = 0.0;
  [unroll] for (uint k = 0; k < 8; ++k) {
    const float2 p = uv * float2(size) + kDisc[k] * radius - 0.5;
    const int2 t = int2(floor(p));
    const float2 f = p - float2(t);
    const float s00 = map.Load(int3(clamp(t, 0, size - 1), 0)).x > depth ? 1.0 : 0.0;
    const float s10 = map.Load(int3(clamp(t + int2(1, 0), 0, size - 1), 0)).x > depth ? 1.0 : 0.0;
    const float s01 = map.Load(int3(clamp(t + int2(0, 1), 0, size - 1), 0)).x > depth ? 1.0 : 0.0;
    const float s11 = map.Load(int3(clamp(t + int2(1, 1), 0, size - 1), 0)).x > depth ? 1.0 : 0.0;
    lit += lerp(lerp(s00, s10, f.x), lerp(s01, s11, f.x), f.y);
  }
  return lit * 0.125;
}

// The sun's shadow as SunShadowAt finds it, sampled softly (Soft Shadows).
float SoftSunShadowAt(LightRow row, float3 world, float radius) {
  if (row.shadow.x == kShadowDual) {
    const float4 coords = float4(Projected(mul(float4(world, 1.0), row.outer_shadow)), Projected(mul(float4(world, 1.0), row.inner_shadow)));
    const float4 outside = abs(saturate(coords) - coords);
    if (outside.x + outside.y != 0.0) {
      return 1.0;
    }
    float lit;
    if (outside.z + outside.w == 0.0) {
      lit = SoftShadowTaps(g_InnerShadowMap, coords.zw, dot(world, row.inner_depth.xyz) + row.inner_depth.w, radius);
    } else {
      lit = SoftShadowTaps(g_OuterShadowMap, coords.xy, dot(world, row.outer_depth.xyz) + row.outer_depth.w, radius);
    }
    if (row.shadow.y != 0) {
      const float2 edge = saturate(0.5 - abs(coords.xy - 0.5));
      lit = (lit - 1.0) * saturate(min(edge.x, edge.y) * 100.0) + 1.0;
    }
    return lit;
  }
  if (row.shadow.x == kShadowSingle) {
    const float2 uv = Projected(mul(float4(world, 1.0), row.inner_shadow));
    if (any(saturate(uv) != uv)) {
      return 1.0;
    }
    return SoftShadowTaps(g_InnerShadowMap, uv, dot(world, row.inner_depth.xyz) + row.inner_depth.w, radius);
  }
  return 1.0;
}

// The ground's shadow read softly from the screen mask (Soft Shadows): 12 taps on a disc about 4 world units wide at this
// distance (wider with the strength), averaging how much each is shadowed.
float SoftGroundShadowAt(float2 pixel, float3 world, float3 camera, float soft) {
  static const float2 kDisc[12] = {float2(-0.326, -0.406), float2(-0.840, -0.074), float2(-0.696, 0.457), float2(-0.203, 0.621), float2(0.962, -0.195), float2(0.473, -0.480), float2(0.519, 0.767), float2(0.185, -0.893), float2(0.507, 0.064), float2(0.896, 0.412), float2(-0.322, -0.933), float2(-0.792, -0.598)};
  uint width, height;
  g_ScreenMask.GetDimensions(width, height);
  const int2 size = int2(width, height);
  const float distance = max(length(world - camera), 1.0);
  const float radius = clamp((2.0 + 2.0 * soft) * 0.87 * g_Viewport.w / distance, 1.0, 24.0);
  float shadowed = g_ScreenMask.Load(int3(int2(pixel), 0)).x;
  [unroll] for (uint k = 0; k < 12; ++k) {
    shadowed += g_ScreenMask.Load(int3(clamp(int2(pixel + kDisc[k] * radius), 0, size - 1), 0)).x;
  }
  return 1.0 - shadowed / 13.0;
}

// The sky's light that fills a shadow under Soft Shadows, instead of leaving it grey: a cool tint as bright as a share of
// the sun, so a shadow reads blue by day and fades out with the sun at night.
float3 SkyFill(LightRow row, float soft) {
  const float sun = dot(row.sun_colour.rgb, float3(0.299, 0.587, 0.114));
  return float3(0.55, 0.7, 1.0) * (0.16 * sun * soft);
}

// Soft Occlusion: how open a pixel is (1 open, less where surfaces close in on it), from the depth of 8 pixels round it
// at about 14 world units: a neighbour standing above this surface's plane and near shades it. Never below 1 - 0.45 times
// the strength, so nothing goes black.
float SoftOcclusionAt(float2 pixel, float3 world, float3 n, float3 camera, float strength) {
  static const float2 kRing[8] = {float2(1.0, 0.0), float2(0.707, 0.707), float2(0.0, 1.0), float2(-0.707, 0.707), float2(-1.0, 0.0), float2(-0.707, -0.707), float2(0.0, -1.0), float2(0.707, -0.707)};
  const float distance = max(length(world - camera), 1.0);
  const float reach = 18.0;
  const float radius = clamp(reach * 0.87 * g_Viewport.w / distance, 2.0, 48.0);
  float shut = 0.0;
  [unroll] for (uint k = 0; k < 8; ++k) {
    const float2 p = pixel + kRing[k] * radius * (k & 1 ? 0.55 : 1.0);
    const float depth = g_Depth.Load(int3(int2(clamp(p, g_Viewport.xy, g_Viewport.xy + g_Viewport.zw - 1.0)), 0));
    const float3 v = WorldOf(p, depth) - world;
    const float length_v = length(v);
    shut += saturate(dot(v, n) / max(length_v, 1e-3) - 0.15) * saturate(1.0 - length_v / (reach * 2.0));
  }
  return max(1.0 - shut * 0.125 * 2.2 * strength, 1.0 - 0.45 * strength);
}

// Paper Light, on a pinata's pixels: the sun's light wrapping softly past the side facing it and a gentle rim on the
// edges facing away from the eye, as light through and round paper and fur.
float3 PaperLightOf(float3 n, float3 l, float3 view, float3 sun, float shadow, float3 ambient, float paper) {
  const float facing = dot(-l, n);
  const float wrap = 0.5 * paper;
  const float wrapped = saturate((facing + wrap) / (1.0 + wrap)) - saturate(facing);
  const float rim = pow(1.0 - saturate(dot(n, -view)), 3.0);
  return sun * shadow * wrapped * 0.8 + (sun * (0.3 + 0.7 * shadow) + ambient) * rim * 0.35 * paper;
}

// A row's room as render_lighting.hlsli RoomLightOf reads it, at the point.
RoomLighting RoomOf(LightRow row, float3 world, uint index) {
  const RoomRow r = g_Rooms[index];
  RoomLighting room;
  room.flags = r.flags.x;
  room.colour = r.colour;
  room.position = r.position;
  room.first = mul(float4(world, 1.0), row.inner_shadow);
  room.second = mul(float4(world, 1.0), row.outer_shadow);
  room.depth[0] = row.inner_depth;
  room.depth[1] = row.outer_depth;
  room.depth_w = r.depth_w;
  room.orientation = r.orientation;
  room.unit_position = r.unit_position;
  return room;
}

// A room's lights at the point through the room's textures.
void RoomLightWith(uint index, RoomLighting room, float3 world, float3 n, float3 view, float exponent, out float3 diffuse, out float3 specular) {
  if (index == 0) {
    RoomLightOf(room, g_Room0Projector0, g_Room0Projector0Sampler, g_Room0Projector1, g_Room0Projector1Sampler, g_Room0GoboCube, g_Room0GoboCubeSampler, g_InnerShadowMap, g_OuterShadowMap, g_CubeShadowMap, world, n, view, exponent, diffuse, specular);
  } else {
    RoomLightOf(room, g_Room1Projector0, g_Room1Projector0Sampler, g_Room1Projector1, g_Room1Projector1Sampler, g_Room1GoboCube, g_Room1GoboCubeSampler, g_InnerShadowMap, g_OuterShadowMap, g_CubeShadowMap, world, n, view, exponent, diffuse, specular);
  }
}

// A room's lights at the point (render_lighting.hlsli RoomLightOf, as ModelPS lights a room).
void RoomLightAt(LightRow row, float3 world, float3 n, float3 view, float exponent, out float3 diffuse, out float3 specular) {
  const uint index = min(row.shadow.w, kMaxRooms - 1);
  RoomLightWith(index, RoomOf(row, world, index), world, n, view, exponent, diffuse, specular);
}

// A room's lights in their ray traced shadows (`visible`: the first light's, the second's) instead of their maps: each
// light lit alone without its map, times its shadow.
void RoomLightTracedAt(LightRow row, float3 world, float3 n, float3 view, float exponent, float2 visible, out float3 diffuse, out float3 specular) {
  const uint index = min(row.shadow.w, kMaxRooms - 1);
  RoomLighting room = RoomOf(row, world, index);
  room.flags &= ~(kRoomSpotShadow | kRoomCubeShadow);
  RoomLighting first = room;
  first.colour[1] = 0.0;
  RoomLighting second = room;
  second.colour[0] = 0.0;
  float3 d0, s0, d1, s1;
  RoomLightWith(index, first, world, n, view, exponent, d0, s0);
  RoomLightWith(index, second, world, n, view, exponent, d1, s1);
  diffuse = d0 * visible.x + d1 * visible.y;
  specular = s0 * visible.x + s1 * visible.y;
}

// The ground's light (TerrainGroundPS): its normal is not normalised, its specular has an exponent of 32 coloured by
// twice the sun, and the screen mask's unshadowed (kept by the fill, with the specular's strength) dims the sun's light
// and the specular.
float3 GroundLight(LightRow row, float3 world, float3 n, float4 surface) {
  const float3 to_eye = row.camera_position.xyz - world;
  const float3 view = to_eye * rsqrt(abs(dot(to_eye, to_eye)));
  const float3 sun_direction = row.sun_direction.xyz;
  const float unshadowed = surface.y;
  const float3 reflected = (dot(n, sun_direction) + dot(n, sun_direction)) * n - sun_direction;
  float specular = exp2(log2(abs(saturate(dot(reflected, -view)))) * 32.0) * surface.x;
  float3 light = saturate(dot(n, -sun_direction)) * unshadowed;
  light = row.extra_colour.rgb * saturate(dot(n, -row.extra_direction.xyz)) + light;
  specular *= unshadowed;
  light *= row.sun_colour.rgb;  // the second light is scaled by the sun colour too
  light = specular * saturate(row.sun_colour.rgb * 2.0) + light;
  return light + row.ambient.rgb;
}

// The race's light (render_race.hlsl RaceGroundPS and RacePerimeterPS) at the point, in the shadow `unshadowed` (its lit
// share with the ambient share, PS c254.x, added). The track's ground: 0.3 of the shadow plus 0.7 of the sun's light in
// it, uncoloured, its specular already in the base. The perimeter meshes: the garden's ground's maths with no second
// light, `strength` its specular's.
float3 RaceLight(LightRow row, float3 world, float3 n, float strength, float unshadowed) {
  if (row.shadow.w == kRaceTrack) {
    float light = saturate(dot(-row.sun_direction.xyz, n));
    light = light * unshadowed;
    light = light * 0.7;
    return (unshadowed * 0.3 + light).xxx;
  }
  return GroundLight(row, world, n, float4(strength, unshadowed, 0.0, 0.0));
}

float4 DeferredLightPS(float4 position : SV_Position) : SV_Target0 {
  const int3 texel = int3(int2(position.xy), 0);
  const float4 packed = g_GNormal.Load(texel);
  const uint flags = uint(packed.w + 0.5);
  if ((flags & kGBufferWritten) == 0) {
    discard;  // no G-buffer draw here: the clear colour (or what the forward step draws) stays
  }
  const LightRow row = g_Rows[min(flags >> kGBufferRowShift, kMaxLightRows - 1)];
  const float3 world = WorldOf(position.xy, g_Depth.Load(texel));
  float4 base = g_GBase.Load(texel);
  if ((g_Ray.z & kLightTestWhite) != 0 && all(g_GEmissive.Load(texel).rgb <= 0.0)) {
    base.rgb = 1.0;
  }

  const float soft = Look(0);
  const float occlusion = Look(8);
  const float paper = Look(16);
  const bool traced_shadows = (g_Ray.z & kRayTracedShadows) != 0;
  const bool traced_occlusion = (g_Ray.z & kRayTracedOcclusion) != 0;
  float4 traced = 1.0;
  if ((g_Ray.z & (kRayTracedShadows | kRayTracedOcclusion | kRayView)) != 0) {
    traced = RayLightRead(g_RayLight, g_Ray.xy, position.xy, length(world - g_RayCamera.xyz));
  }
  // The ray traced bounce (docs/native_sdl_raytracing.md 13): the light that comes back off what is round the point,
  // lighting the surface's own colour.
  float3 bounce = 0.0;
  if (g_Ray.z & kRayBounce) {
    bounce = RayBounceRead(g_RayBounce, g_Ray.xy, position.xy, length(world - g_RayCamera.xyz));
  }
  // The ray traced lights (docs/native_sdl_raytracing.md 17): every light traced at the point, its shadows and the shape of
  // what glows, in the place of the point lights but for those mods' authors placed.
  const bool direct = (g_Ray.z & kRayDirect) != 0;
  const float3 direct_light = direct ? RayDirectRead(position.xy, length(world - g_RayCamera.xyz)) : 0.0;
  const float traced_strength = float(g_Ray.w) * 0.01;
  float3 colour;
  // The parts the Deferred Pass option's views show alone (g_Params.w).
  float3 light;
  float shadow_term = 1.0;
  float open_term = 1.0;
  float3 pools = 0.0;
  if (row.shadow.z == kKindGround) {
    const float3 n = OctahedralDecode(packed.xy) * packed.z;
    float4 surface = g_GSpecular.Load(texel);
    float fill = 0.0;
    if (traced_shadows) {
      // The ray traced shadow in the screen mask's place.
      surface.y = traced.x;
      fill = soft > 0.0 ? 1.0 - surface.y : 0.0;
    } else if (soft > 0.0) {
      // Soft Shadows on the ground: the screen mask's shadow (what the ground's fill kept) read over a disc round the
      // pixel, about 4 world units wide, so the shadows' edges fade; filled with the sky.
      surface.y = SoftGroundShadowAt(position.xy, world, row.camera_position.xyz, soft);
      fill = 1.0 - surface.y;
    }
    colour = base.rgb * GroundLight(row, world, n, surface);
    colour += base.rgb * SkyFill(row, soft) * fill;
    light = GroundLight(row, world, n, surface) + SkyFill(row, soft) * fill;
    shadow_term = surface.y;
    if (traced_occlusion || occlusion > 0.0) {
      const float open = traced_occlusion ? TracedOpen(traced.w, traced_strength) : SoftOcclusionAt(position.xy, world, normalize(n), row.camera_position.xyz, occlusion);
      colour *= lerp(AmbientHue(row.ambient.rgb), 1.0, open) * (0.85 + 0.15 * open);
      light *= lerp(AmbientHue(row.ambient.rgb), 1.0, open) * (0.85 + 0.15 * open);
      open_term = open;
    }
    pools = (direct_light + PointLightsAt(g_PointLights, position.xy, world, normalize(n)) * traced.z) * PointLightsByDay(row.sun_colour.rgb);
    colour += base.rgb * pools;
    colour += base.rgb * bounce;
#if defined(DETIP_GROUND_GLOW)
    colour += g_GEmissive.Load(texel).rgb;
#endif
    light += pools + bounce;
  } else if (row.shadow.z == kKindRace) {
    // The race's track: its shadow is the fill's (the race's own five taps or one), the ray traced shadow in its place,
    // or with Soft Shadows the race's map read softly (the row holds its projection, the map is the sun's).
    const float3 n = OctahedralDecode(packed.xy) * packed.z;
    const float4 surface = g_GSpecular.Load(texel);
    float lit = surface.x;
    float fill = 0.0;
    if (traced_shadows) {
      lit = traced.x;
      fill = soft > 0.0 ? 1.0 - lit : 0.0;
    } else if (soft > 0.0) {
      lit = SoftSunShadowAt(row, world, 1.0 + 1.5 * soft);
      fill = 1.0 - lit;
    }
    light = RaceLight(row, world, n, surface.y, saturate(lit + row.extra_direction.w)) + SkyFill(row, soft) * fill;
    shadow_term = lit;
    if (traced_occlusion || occlusion > 0.0) {
      const float open = traced_occlusion ? TracedOpen(traced.w, traced_strength) : SoftOcclusionAt(position.xy, world, normalize(n), row.camera_position.xyz, occlusion);
      light *= lerp(AmbientHue(row.ambient.rgb), 1.0, open) * (0.85 + 0.15 * open);
      open_term = open;
    }
    pools = (direct_light + PointLightsAt(g_PointLights, position.xy, world, normalize(n)) * traced.z) * PointLightsByDay(row.sun_colour.rgb);
    light += pools + bounce;
    colour = base.rgb * light;
  } else {
    const float3 n = OctahedralDecode(packed.xy);
    const float exponent = packed.z;
    const float3 view = normalize(world - row.camera_position.xyz);
    float3 diffuse;
    float3 specular;
    float3 rim;
    if (row.shadow.z == kKindRoom && traced_shadows) {
      RoomLightTracedAt(row, world, n, view, exponent, traced.xy, diffuse, specular);
      rim = row.ambient.rgb;
    } else if (row.shadow.z == kKindRoom) {
      RoomLightAt(row, world, n, view, exponent, diffuse, specular);
      rim = row.ambient.rgb;  // in a room the velvet ramp takes the ambient colour
    } else {
      float shadow;
      if (traced_shadows) {
        shadow = row.shadow.x != 0 ? traced.x : 1.0;  // a row the game gives no shadow keeps none
      } else {
        shadow = soft > 0.0 ? SoftSunShadowAt(row, world, 1.0 + 1.5 * soft) : SunShadowAt(row, world);
      }
      const float3 l = row.sun_direction.xyz;
      const float3 sun = row.sun_colour.rgb;
      diffuse = SunDiffuse(n, l, sun, shadow, row.extra_colour.rgb);
      specular = SunSpecularTerm(n, l, view, exponent) * sun * shadow;
      rim = sun * shadow;
      shadow_term = shadow;
      pools = (direct_light + PointLightsAt(g_PointLights, position.xy, world, n) * traced.z) * PointLightsByDay(sun);
      diffuse += pools;
      diffuse += SkyFill(row, soft) * (1.0 - shadow);
      if (paper > 0.0 && (flags & kGBufferPinata) != 0) {
        diffuse += PaperLightOf(n, l, view, sun, shadow, row.ambient.rgb, paper);
      }
    }
    float3 ambient = row.ambient.rgb;
    if (traced_occlusion || occlusion > 0.0) {
      const float open = traced_occlusion ? TracedOpen(traced.w, traced_strength) : SoftOcclusionAt(position.xy, world, n, row.camera_position.xyz, occlusion);
      const float3 shade = lerp(AmbientHue(row.ambient.rgb), 1.0, open) * open;
      ambient *= shade;
      diffuse *= lerp(1.0, open, 0.3);
      open_term = open;
    }
    colour = base.rgb * (diffuse + ambient + bounce) + g_GSpecular.Load(texel).rgb * specular;
    light = diffuse + ambient + bounce;
    colour += g_GRim.Load(texel).rgb * rim + g_GEmissive.Load(texel).rgb;
  }
  if (flags & kGBufferToneMap) {
    colour = 1.5 * colour / (colour + 1.0);
    light = 1.5 * light / (light + 1.0);
  }
  if (g_Ray.z & kRayBounceView) {
    colour = bounce;
  }
  if (g_Ray.z & kRayView) {
    float game = 1.0;
    if (row.shadow.z == kKindGround) {
      game = 1.0 - g_ScreenMask.Load(texel).x;
    } else if (row.shadow.z == kKindSun) {
      game = SunShadowAt(row, world);
    }
    colour = float3(traced.x, game, traced.w);
  }
  if (g_Params.w != kOutputLit) {
    const uint output = g_Params.w;
    colour = output == kOutputLight ? light : output == kOutputTerms ? float3(shadow_term, open_term, 0.0) : output == kOutputPools ? pools : bounce;
    return float4(colour, 1.0);
  }
  return float4(colour, base.a);
}
