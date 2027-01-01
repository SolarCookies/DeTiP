// The lighting maths the models' forward shader (render_model.hlsl) and the deferred renderer's lighting pass
// (render_deferred.hlsl) share, so the two paths cannot drift (docs/native_deferred.md 2.5): the sun's shadow from its
// maps and the sun's own light, as the decompiled dual shadow technique has them (docs/re/shaders.md 5).

#ifndef RENDER_LIGHTING_HLSLI
#define RENDER_LIGHTING_HLSLI

// Five taps (the centre and its four neighbours, one texel away) of a shadow map, each lit when the stored depth is
// greater than the point's (the spot lights': at least the point's). The game's fetches point sample, so each tap
// reads one texel.
float ShadowTaps(Texture2D<float4> map, float2 uv, float depth, bool at_least = false) {
  uint width, height;
  map.GetDimensions(width, height);
  const int2 size = int2(width, height);
  const int2 centre = int2(floor(uv * float2(size)));
  static const int2 kTaps[5] = {int2(0, 0), int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1)};
  float lit = 0.0;
  [unroll] for (uint i = 0; i < 5; ++i) {
    const float stored = map.Load(int3(clamp(centre + kTaps[i], 0, size - 1), 0)).x;
    lit += (at_least ? stored >= depth : stored > depth) ? 1.0 : 0.0;
  }
  return lit * 0.2;
}

// The dual cascade sun shadow: points outside the outer map are lit; inside both, the inner map decides. `coords` holds
// the point in the outer map (xy) and the inner map (zw). The fade softens the last hundredth of the outer map.
float DualShadowOf(Texture2D<float4> inner, Texture2D<float4> outer, float3 world, float4 coords, float4 inner_depth, float4 outer_depth, bool fade) {
  const float4 outside = abs(saturate(coords) - coords);
  if (outside.x + outside.y != 0.0) {
    return 1.0;
  }
  float lit;
  if (outside.z + outside.w == 0.0) {
    lit = ShadowTaps(inner, coords.zw, dot(world, inner_depth.xyz) + inner_depth.w);
  } else {
    lit = ShadowTaps(outer, coords.xy, dot(world, outer_depth.xyz) + outer_depth.w);
  }
  if (fade) {
    const float2 edge = saturate(0.5 - abs(coords.xy - 0.5));
    const float amount = saturate(min(edge.x, edge.y) * 100.0);
    lit = (lit - 1.0) * amount + 1.0;
  }
  return lit;
}

// The sun's shadow in one map (draw mode 1, a shop's): points off the map are lit.
float SingleShadowOf(Texture2D<float4> map, float3 world, float2 uv, float4 depth_row) {
  if (any(saturate(uv) != uv)) {
    return 1.0;
  }
  return ShadowTaps(map, uv, dot(world, depth_row.xyz) + depth_row.w);
}

// The sun's specular at a point: pow as exp2(log2(x) * e), with Xenos' rule that zero times anything is zero (log2(0)
// * 0 is 0). `l` is the way the light travels, `view` from the eye to the point.
float SunSpecularTerm(float3 n, float3 l, float3 view, float exponent) {
  const float3 reflected = 2.0 * dot(n, l) * n - l;
  return exp2(exponent == 0.0 ? 0.0 : log2(saturate(dot(reflected, view))) * exponent);
}

// The sun's diffuse light at a point, in its shadow, with the sky's light from its other side (its direction mirrored
// in y).
float3 SunDiffuse(float3 n, float3 l, float3 sun, float shadow, float3 extra) {
  return saturate(dot(-l, n)) * sun * shadow + saturate(dot(n, l * float3(1.0, -1.0, 1.0))) * extra;
}

// A projective point divided by its w.
float2 Projected(float4 p) { return p.xy / p.w; }

// A room's lights (draw modes 5 and 6, docs/re/shaders.md 5.8, from the game's shaders 7B70CF2B38086255 and
// 9B4A798044E1543E). Each light shines with a strength (its colour, its projected texture, its shadow), which falls off
// as its reach over the distance, and lights the point with a diffuse and a reflected specular term as the sun does.

// The room's bits of the models' flags (render_model.hlsl kFlag*, models/model_work.h kModelFlag*).
static const uint kRoomSpot = 16;         // draw mode 5: a spot light and a second point light
static const uint kRoomDualSpot = 32;     // draw mode 6: two spot lights
static const uint kRoomSecondLight = 64;  // mode 5's second light shines (PS b2)
static const uint kRoomSpotShadow = 128;  // the spot lights' shadow maps were drawn
static const uint kRoomProjector0 = 256;  // the first light's projected texture is bound
static const uint kRoomProjector1 = 512;  // the second light's
static const uint kRoomCubeShadow = 4096;  // mode 5: the second light's cube shadow map is read
static const uint kRoomGoboCube = 8192;    // mode 5: the second light's gobo is a cube texture (its own slot)

// A room's lights as a point sees them.
struct RoomLighting {
  uint flags;             // kRoom* bits
  float4 colour[2];       // colour times intensity, w the intensity
  float4 position[2];     // w the reach (0.8 times the radius)
  float4 first;           // the point in the first light's projective space
  float4 second;          // in the second's
  float4 depth[2];        // a spot's shadow depth: this row over the w row
  float4 depth_w[2];
  float4 orientation[3];  // mode 5: the second light's orientation rows, its gobo's lookup
  float4 unit_position;   // mode 5: where that lookup measures from
};

// A spot light's shadow from its map, when the maps were drawn: its depth is perspective, the depth row over the w row.
float SpotShadowOf(Texture2D<float4> map, float2 uv, float3 world, float4 depth_row, float4 w_row, bool drawn) {
  if (!drawn) {
    return 1.0;
  }
  const float depth = (dot(world, depth_row.xyz) + depth_row.w) / (dot(world, w_row.xyz) + w_row.w);
  return ShadowTaps(map, uv, depth, true);
}

// Whether a texture coordinate lies on its map.
bool OnMap(float2 uv) { return all(saturate(uv) == uv); }

// One point light added to the diffuse and specular sums with its strength.
void AddRoomLight(float3 strength, float4 position, float3 world, float3 n, float3 view, float exponent, inout float3 diffuse, inout float3 specular) {
  const float3 to_point = world - position.xyz;
  const float inverse = rsqrt(abs(dot(to_point, to_point)));
  const float3 lit = strength * inverse * position.w;
  const float3 l = to_point * inverse;  // from the light to the point
  diffuse += saturate(dot(-l, n)) * lit;
  const float3 reflected = 2.0 * dot(n, l) * n - l;
  specular += exp2(exponent == 0.0 ? 0.0 : log2(saturate(dot(reflected, view))) * exponent) * lit;
}

// Mode 5's second light's cube shadow (docs/re/lights.md 7.3, from the game's shader 7B70CF2B38086255), from the map
// of its six faces side by side (frame/frame_targets.h). The face is the one the direction from the light picks, as the
// console's cube lookup picks it (the largest axis, z before y before x on a tie), in the console's order: +X, -X, +Y,
// -Y, +Z, -Z. Each face looks along its axis from the light, a quarter turn wide from 1 to 1000
// (light_shadow_cubeshadowbuffer.cpp), so the point's place on it and its depth follow from the direction alone: the
// face's view axes as D3DXMatrixLookAtLH builds them with the face's up vector, and the depth as its projection gives it
// less the game's bias (cubeztransformarray, 0.006). Four taps, a texel square round the point and kept on its face,
// each lit where the stored depth is greater (the console's four taps decompile without their offsets).
static const float kCubeShadowNear = 1.0;
static const float kCubeShadowFar = 1000.0;
static const float kCubeShadowBias = 0.006;

float CubeShadowOf(Texture2D<float4> map, float3 from_light) {
  const float3 a = abs(from_light);
  uint face;
  float3 v;  // the point in the face's view: across, up, and along the face's axis
  if (a.z >= a.x && a.z >= a.y) {
    face = from_light.z < 0.0 ? 5 : 4;
    v = from_light.z < 0.0 ? float3(-from_light.x, from_light.y, -from_light.z) : from_light;
  } else if (a.y >= a.x) {
    face = from_light.y < 0.0 ? 3 : 2;
    v = from_light.y < 0.0 ? float3(from_light.x, from_light.z, -from_light.y) : float3(from_light.x, -from_light.z, from_light.y);
  } else {
    face = from_light.x < 0.0 ? 1 : 0;
    v = from_light.x < 0.0 ? float3(from_light.z, from_light.y, -from_light.x) : float3(-from_light.z, from_light.y, from_light.x);
  }
  const float range = kCubeShadowFar / (kCubeShadowFar - kCubeShadowNear);
  const float depth = (v.z * range - kCubeShadowNear * range - kCubeShadowBias) / v.z;
  const float2 uv = float2(v.x / v.z * 0.5 + 0.5, -v.y / v.z * 0.5 + 0.5);
  uint width, height;
  map.GetDimensions(width, height);
  const int side = int(width / 3);
  const int2 corner = int2(face % 3, face / 3) * side;
  const int2 first = int2(floor(uv * float(side) - 0.5));
  static const int2 kTaps[4] = {int2(0, 0), int2(1, 0), int2(0, 1), int2(1, 1)};
  float lit = 0.0;
  [unroll] for (uint i = 0; i < 4; ++i) {
    const float stored = map.Load(int3(corner + clamp(first + kTaps[i], 0, side - 1), 0)).x;
    lit += stored > depth ? 1.0 : 0.0;
  }
  return lit * 0.25;
}

// The direction to the point in mode 5's second light's frame (C * spotcubesecondarymtx, docs/re/lights.md 7.3): a cube
// gobo is looked up along it, as the house props' volume lights' cube textures are.
float3 GoboDirection(RoomLighting room, float3 world) {
  const float3 from = world - room.unit_position.xyz;
  return float3(dot(from, room.orientation[0].xyz), dot(from, room.orientation[1].xyz), dot(from, room.orientation[2].xyz));
}

// Where a 2D gobo is looked up: the cube face's two coordinates of that direction on one 2D texture that repeats
// (sampled at .yx).
float2 GoboUv(RoomLighting room, float3 world) {
  const float3 d = GoboDirection(room, world);
  const float3 a = abs(d);
  float2 st;
  float major;
  if (a.z >= a.x && a.z >= a.y) {
    st = float2(-d.y, d.z < 0.0 ? -d.x : d.x);
    major = a.z;
  } else if (a.y >= a.x) {
    st = float2(d.y < 0.0 ? -d.z : d.z, d.x);
    major = a.y;
  } else {
    st = float2(-d.y, d.x < 0.0 ? d.z : -d.z);
    major = a.x;
  }
  return st / (2.0 * major) + 1.5;
}

// The room's diffuse and specular light at the point, with the lights' projected textures and their samplers, the two
// spot shadow maps (the sun's, which the spots draw into) and the second light's cube shadow map.
void RoomLightOf(RoomLighting room, Texture2D<float4> projector0, SamplerState sampler0, Texture2D<float4> projector1, SamplerState sampler1, TextureCube<float4> gobo_cube, SamplerState gobo_sampler, Texture2D<float4> shadow0, Texture2D<float4> shadow1, Texture2D<float4> cube, float3 world, float3 n, float3 view, float exponent, out float3 diffuse, out float3 specular) {
  diffuse = 0.0;
  specular = 0.0;
  const bool shadows = (room.flags & kRoomSpotShadow) != 0;
  const float2 first = Projected(room.first);
  const float3 lit0 = (room.flags & kRoomProjector0) ? projector0.Sample(sampler0, first).rgb : 1.0;
  if (room.flags & kRoomSpot) {
    // The spot: its texture, its shadow, its intensity and its colour times its intensity (as the game's shader has it).
    const float shadow = SpotShadowOf(shadow0, first, world, room.depth[0], room.depth_w[0], shadows);
    AddRoomLight(lit0 * room.colour[0].w * shadow * room.colour[0].rgb, room.position[0], world, n, view, exponent, diffuse, specular);
    // The second point light, in its cube shadow (measured from the light source, which the cube shadow's light is), and
    // through its gobo when it has one (PS b2). It shines with or without the gobo, as the game's shader has it.
    float3 strength = room.colour[1].rgb * room.colour[1].w;
    if (room.flags & kRoomCubeShadow) {
      strength *= CubeShadowOf(cube, world - room.unit_position.xyz);
    }
    if ((room.flags & kRoomSecondLight) && (room.flags & kRoomGoboCube)) {
      strength *= gobo_cube.Sample(gobo_sampler, GoboDirection(room, world)).rgb;
    } else if ((room.flags & kRoomSecondLight) && (room.flags & kRoomProjector1)) {
      strength *= projector1.Sample(sampler1, GoboUv(room, world).yx).rgb;
    }
    AddRoomLight(strength, room.position[1], world, n, view, exponent, diffuse, specular);
    return;
  }
  // Two spots, each lighting only what its map covers: its texture, its shadow and its intensity.
  const float2 second = Projected(room.second);
  const float3 lit1 = (room.flags & kRoomProjector1) ? projector1.Sample(sampler1, second).rgb : 1.0;
  if (OnMap(first)) {
    const float shadow = SpotShadowOf(shadow0, first, world, room.depth[0], room.depth_w[0], shadows);
    AddRoomLight(lit0 * shadow * room.colour[0].w, room.position[0], world, n, view, exponent, diffuse, specular);
  }
  if (OnMap(second)) {
    const float shadow = SpotShadowOf(shadow1, second, world, room.depth[1], room.depth_w[1], shadows);
    AddRoomLight(lit1 * shadow * room.colour[1].w, room.position[1], world, n, view, exponent, diffuse, specular);
  }
}

#include "render_light_cone.hlsli"

// The improved lighting's point lights (docs/native_deferred.md 11.8, deferred/deferred_lighting.h PointLightBuffer):
// the scene's lights and the lights of glowing models, binned into screen tiles. The buffer: a header (the lights, the
// tiles across and down, a tile's side in pixels), kPointLightsMax lights of two float4 each (the position with the
// reach, the colour with the light's cone: render_light_cone.hlsli), then each tile's count and its lights' indices, kPointLightTileWords words a tile.
static const uint kPointLightsMax = 256;
static const uint kPointLightTileWords = 32;
static const uint kPointLightsFirstTile = 16 + kPointLightsMax * 32;

// The light the point lights shed on a point seen at the pixel: each a soft pool, full at the light and nothing at its
// reach, wrapped a little past the side facing away (the pinatas' paper and the grass take it gently), then rolled off
// so many lights add up to a glow, never to white. Stylised, not physical: no specular, no shadow.
float3 PointLightsAt(ByteAddressBuffer lights, float2 pixel, float3 world, float3 n) {
  const uint4 header = lights.Load4(0);
  if (header.x == 0) {
    return 0.0;
  }
  const uint2 tile = min(uint2(pixel) / header.w, header.yz - 1);
  const uint first = kPointLightsFirstTile + (tile.y * header.y + tile.x) * kPointLightTileWords * 4;
  const uint count = min(lights.Load(first), kPointLightTileWords - 1);
  float3 sum = 0.0;
  for (uint k = 0; k < count; ++k) {
    const uint at = 16 + lights.Load(first + 4 + k * 4) * 32;
    const float4 light = asfloat(lights.Load4(at));
    const uint4 shine = lights.Load4(at + 16);
    const float3 colour = asfloat(shine.xyz);
    const float3 to_light = light.xyz - world;
    const float near = dot(to_light, to_light) / (light.w * light.w);
    if (near >= 1.0) {
      continue;
    }
    const float pool = (1.0 - near) * (1.0 - near);
    const float3 l = to_light * rsqrt(max(dot(to_light, to_light), 1e-4));
    const float facing = saturate((dot(n, l) + 0.35) / 1.35);
    sum += colour * (pool * facing * LightCone(shine.w, -l));
  }
  return sum / (1.0 + 0.5 * max(max(sum.r, sum.g), sum.b));
}

// How much of the point lights shows under a sun of this colour: all of it at night, little by day, when the sun already
// lights the garden and the day keeps the original's look.
float PointLightsByDay(float3 sun) {
  return lerp(1.0, 0.15, saturate(dot(sun, float3(0.299, 0.587, 0.114))));
}

#endif
