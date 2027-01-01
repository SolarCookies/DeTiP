// The mods' packets on the ground (docs/native_fabric_packets.md 4): where a vertex's sand or snow was poured from a
// mod's packet, the ground shows that packet's pictures in place of the game's, blended across a cell with the same
// weights the ground's five taps of field B give the cover's amount there. Everything around it is the ground's own:
// how much sand or snow a pixel shows, its light and its water. The mods' short and long grass takes its colour in place
// of the game's green, keeping the light and dark of the game's grass picture. Included by render_terrain.hlsl for the
// entries of render_terrain_surfaces.hlsl alone; g_Deferred.y has a bit for each base with such ground, and four bits
// up one for each that glows somewhere.
//
//   g_SurfaceMaps  129x129 RGBA8, texel (x, z) as the field textures, in layers:
//     0            whose sand (b) and snow (a) the vertex has, a row of g_SurfaceLooks, 0 for the game's own.
//                  kSharedByCell added means that every vertex a pixel starting its taps at this texel reads has that
//                  same one, or none of the base.
//     1, 2, 3      the mods' colour of the short grass's roots and tips and of the long grass, times a, the share of the
//                  grass there that has one
//     4, 5         what the mods' short grass and long grass give out of their own at the tips, over kMostGlow
//   g_SurfaceLooks RGBA32F, a row of two texels for each: the first x the layer of its colour picture and y of its normal
//                  map in g_SurfacePictures, each plus one and 0 for the game's own, z how often they repeat against the
//                  game's, w the layer of its glow picture the same way, 0 for the glow's colour alone and below 0 while
//                  the picture is not read; the second rgb the glow's colour, black for none.

// The vertex stage reads the maps after the two field textures, and the game's grass picture after them
// (terrain_work_frame.cpp kVertexSurfaceMapsSlot).
#if defined(DETIP_STAGE_VERTEX)
DETIP_TEXTURE(Texture2DArray<float4>, g_SurfaceMaps, 2);
DETIP_TEXTURE(Texture2D<float4>, g_VertexGrassColour, 3);
#else
DETIP_TEXTURE(Texture2DArray<float4>, g_SurfaceMaps, 13);
#endif
DETIP_TEXTURE(Texture2D<float4>, g_SurfaceLooks, 14);
DETIP_TEXTURE(Texture2DArray<float4>, g_SurfacePictures, 15);

static const uint kBaseGrass = 0;
static const uint kBaseLongGrass = 1;
static const uint kBaseSand = 2;
static const uint kBaseSnow = 3;
static const uint kSharedByCell = 128;
// The layers of g_SurfaceMaps with colours.
static const float kMapGrassRoot = 1.0;
static const float kMapGrassTip = 2.0;
static const float kMapLongGrass = 3.0;
static const float kMapGrassGlow = 4.0;
static const float kMapLongGrassGlow = 5.0;
static const float kMostGlow = 2.0;  // GroundSurfaces::kMostGlow
// How much of its tips' glow grass gives off low down, where the ground under it shows: what the blades light there.
static const float kGlowAtRoots = 0.45;
// How much of the long grass's glow the ground between its blades takes.
static const float kLongGrassGlowOnGround = 0.7;
static const int kSurfaceGrid = 129;  // vertices a side
// At most this many looks of one base blend in a pixel; the weight of any more is left out.
static const uint kMixedSurfaces = 4;

int2 SurfaceTexel(int2 texel) { return clamp(texel, int2(0, 0), int2(kSurfaceGrid - 1, kSurfaceGrid - 1)); }

bool BaseHasSurfaces(uint base) { return ((g_Deferred.y >> base) & 1) != 0; }

bool BaseGlows(uint base) { return ((g_Deferred.y >> (base + 4)) & 1) != 0; }

// A vertex's entry in the first map for a base.
uint SurfaceIdAt(int2 texel, uint base) { return uint(g_SurfaceMaps.Load(int4(SurfaceTexel(texel), 0, 0))[base] * 255.0 + 0.5); }

// The grounds one base blends in a pixel, each with its weight.
struct SurfaceMix {
  uint4 surfaces;
  float4 weights;
};

void MixIn(inout SurfaceMix mix, uint surface, float weight) {
  if (!(weight > 0.0)) {
    return;
  }
  uint place = kMixedSurfaces;
  [unroll] for (uint k = 0; k < kMixedSurfaces; ++k) {
    if (place == kMixedSurfaces && (mix.weights[k] == 0.0 || mix.surfaces[k] == surface)) {
      place = k;
    }
  }
  [unroll] for (uint n = 0; n < kMixedSurfaces; ++n) {
    if (n == place) {
      mix.surfaces[n] = surface;
      mix.weights[n] += weight;
    }
  }
}

// A bilinear tap's weight along an axis for texel i counted from its first, w the fraction toward the second.
float TapWeight(int i, float w) { return i == 0 ? 1.0 - w : (i == 1 ? w : 0.0); }

// The weight of texel (i, j) in the ground's five taps of field B: the centre and the neighbours one texel along each
// axis, each bilinear.
float FiveTapWeight(int i, int j, float2 w) {
  const float centre = TapWeight(i, w.x) * TapWeight(j, w.y);
  const float alongX = (TapWeight(i - 1, w.x) + TapWeight(i + 1, w.x)) * TapWeight(j, w.y);
  const float alongZ = TapWeight(i, w.x) * (TapWeight(j - 1, w.y) + TapWeight(j + 1, w.y));
  return centre + alongX + alongZ;
}

// Whose sand or snow a pixel shows: each vertex of the five taps by its share of them and by how much of it lies there.
// `channel` is the base's in field B.
SurfaceMix SurfacesAt(float2 fieldUv, uint base, uint channel) {
  const float2 position = fieldUv * float(kSurfaceGrid) - 0.5;
  const float2 corner = floor(position);
  const float2 w = position - corner;
  const int2 first = int2(corner);
  SurfaceMix mix;
  mix.surfaces = 0;
  mix.weights = 0.0;
  const uint entry = SurfaceIdAt(first, base);
  if (entry >= kSharedByCell) {
    mix.surfaces.x = entry - kSharedByCell;
    mix.weights.x = 1.0;
    return mix;
  }
  [unroll] for (int j = -1; j <= 2; ++j) {
    [unroll] for (int i = -1; i <= 2; ++i) {
      if ((i == -1 || i == 2) && (j == -1 || j == 2)) {
        continue;  // no tap reaches the corners
      }
      const int2 texel = first + int2(i, j);
      const float amount = LoadSlot(g_FieldB.x, SurfaceTexel(texel), 0)[channel];
      MixIn(mix, SurfaceIdAt(texel, base) & (kSharedByCell - 1), FiveTapWeight(i, j, w) * amount);
    }
  }
  return mix;
}

float Brightest(float3 colour) { return max(colour.r, max(colour.g, colour.b)); }

// How light a picture's texel is against the picture's average, which is its smallest level.
float ShadeOf(float3 texel, float3 average) { return Brightest(texel) / max(Brightest(average), 1.0 / 255.0); }

// What a look of sand or snow gives out of its own: its glow picture's light, or without one the ground's light grains,
// the dark ones between them staying dark, so that it glows from within its own picture and not as a flat lamp.
float3 GlowOf(float4 look, uint surface, float3 diffuse, float3 gameAverage, float2 at, float2 dx, float2 dy) {
  const float3 colour = g_SurfaceLooks.Load(int3(1, surface, 0)).rgb;
  if (look.w < 0.0 || !any(colour > 0.0)) {
    return 0.0;
  }
  if (look.w > 0.0) {
    return colour * g_SurfacePictures.SampleGrad(g_SurfacePicturesSampler, float3(at, look.w - 1.0), dx, dy).rgb;
  }
  const float3 average = look.x > 0.0 ? g_SurfacePictures.SampleLevel(g_SurfacePicturesSampler, float3(0.5, 0.5, look.x - 1.0), 16.0).rgb : gameAverage;
  const float shade = ShadeOf(diffuse, average);
  return colour * min(shade * shade, 2.0);
}

// A cover's colour and normal with the mods' in place of the game's (`diffuse` and `normal` as given) where theirs lies,
// and what it gives out of its own. `gameAverage` is the average of the game's colour picture.
void CoverSurfaces(uint base, uint channel, float2 fieldUv, float2 uv, float2 uvDx, float2 uvDy, float3 gameAverage, inout float3 diffuse, inout float2 normal, inout float3 glow) {
  if (!BaseHasSurfaces(base)) {
    return;
  }
  const SurfaceMix mix = SurfacesAt(fieldUv, base, channel);
  const float total = dot(mix.weights, 1.0);
  if (!(total > 0.0) || !any(mix.surfaces != 0)) {
    return;
  }
  float3 mixedDiffuse = 0.0;
  float2 mixedNormal = 0.0;
  float3 mixedGlow = 0.0;
  [unroll] for (uint k = 0; k < kMixedSurfaces; ++k) {
    if (mix.weights[k] > 0.0) {
      const float4 look = g_SurfaceLooks.Load(int3(0, mix.surfaces[k], 0));
      const float2 at = uv * look.z;
      const float2 dx = uvDx * look.z;
      const float2 dy = uvDy * look.z;
      float3 ownDiffuse = diffuse;
      float2 ownNormal = normal;
      if (look.x > 0.0) {
        ownDiffuse = g_SurfacePictures.SampleGrad(g_SurfacePicturesSampler, float3(at, look.x - 1.0), dx, dy).xyz;
      }
      if (look.y > 0.0) {
        ownNormal = g_SurfacePictures.SampleGrad(g_SurfacePicturesSampler, float3(at, look.y - 1.0), dx, dy).xy;
      }
      mixedDiffuse += ownDiffuse * mix.weights[k];
      mixedNormal += ownNormal * mix.weights[k];
      if (BaseGlows(base)) {
        mixedGlow += GlowOf(look, mix.surfaces[k], ownDiffuse, gameAverage, at, dx, dy) * mix.weights[k];
      }
    }
  }
  diffuse = mixedDiffuse / total;
  normal = mixedNormal / total;
  glow = mixedGlow / total;
}

// The average of the game's grass picture.
#if defined(DETIP_STAGE_VERTEX)
float3 GrassAverage() { return DETIP_SAMPLE_LEVEL(g_VertexGrassColour, float2(0.5, 0.5), 16.0).rgb; }
#else
float3 GrassAverage() { return SampleSlotLevel(g_GrassColour.x, float2(0.5, 0.5), 16.0).rgb; }
#endif

// The grass colour with a mods' colour (times its share a) in place of the game's: that colour on average, with the light
// and dark the game's picture has about its own average, its smallest level.
float3 GrassWithTint(float3 game, float4 tint) {
  if (!(tint.a > 0.0)) {
    return game;
  }
  return game * (1.0 - tint.a) + tint.rgb * ShadeOf(game, GrassAverage());
}

float4 SurfaceTint(float2 fieldUv, float map) { return g_SurfaceMaps.SampleLevel(g_SurfaceMapsSampler, float3(fieldUv, map), 0.0); }

// The short grass colour at the roots, which the ground shows.
float3 GrassRootWithSurfaces(float3 game, float2 fieldUv) {
  return BaseHasSurfaces(kBaseGrass) ? GrassWithTint(game, SurfaceTint(fieldUv, kMapGrassRoot)) : game;
}

float3 LongGrassWithSurfaces(float3 game, float2 fieldUv) {
  return BaseHasSurfaces(kBaseLongGrass) ? GrassWithTint(game, SurfaceTint(fieldUv, kMapLongGrass)) : game;
}

// The colour a map's glow has at a height of the blades, 0 the roots and 1 the tips: more toward the tips.
float3 GlowAtHeight(float map, float2 fieldUv, float height) { return SurfaceTint(fieldUv, map).rgb * (kMostGlow * lerp(kGlowAtRoots, 1.0, height * height)); }

// What the mods' grass of a base gives out of its own at a height of its blades, 0 the roots and 1 the tips: more toward
// the tips, with the light and dark of the game's grass picture, whose colour there is `game`.
float3 GrassGlow(uint base, float map, float3 game, float2 fieldUv, float height) {
  if (!BaseGlows(base)) {
    return 0.0;
  }
  return GlowAtHeight(map, fieldUv, height) * ShadeOf(game, GrassAverage());
}

// The short grass's shells. A layer has one height and the maps a texel for each vertex of its grid, so all but the
// shade is worked out per vertex: the twelve layers read no more pictures a pixel than the game's do.
//
// `tint` is the mods' colour at a height of the blades, 0 the roots and 1 the tips, and `glow` what they give out of their
// own there; both are over the brightest channel of the game's grass picture's average, so that a pixel has only the
// picture's own to multiply them with (ShadeOf).
void ShellSurfacesAt(float2 fieldUv, float height, out float4 tint, out float3 glow) {
  const float perBrightest = 1.0 / max(Brightest(GrassAverage()), 1.0 / 255.0);
  tint = 0.0;
  if (BaseHasSurfaces(kBaseGrass)) {
    tint = lerp(SurfaceTint(fieldUv, kMapGrassRoot), SurfaceTint(fieldUv, kMapGrassTip), height);
    tint.rgb *= perBrightest;
  }
  glow = BaseGlows(kBaseGrass) ? GlowAtHeight(kMapGrassGlow, fieldUv, height) * perBrightest : 0.0;
}

// A pixel of a layer with the mods' grass in place of the game's.
float3 ShellWithTint(float3 game, float4 tint) { return game * (1.0 - tint.a) + tint.rgb * Brightest(game); }

// What the mods' grass gives out of its own at a pixel of a layer, less where the ground has dried.
float3 ShellGlow(float3 game, float3 glow, float dried) { return glow * (Brightest(game) * (1.0 - saturate(dried))); }
