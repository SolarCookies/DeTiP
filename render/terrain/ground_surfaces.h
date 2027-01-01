#pragma once

// The mods' packets on the ground as a frame draws them (docs/native_fabric_packets.md 4): whose sand or snow lies at each
// vertex, how each of those grounds looks and their pictures, and the colour the mods' grass has at each vertex. The game
// makes one for its ground's draws while any of it is a mod's (game/modding/packets/ground_drawing.cpp); a TerrainWork
// without one draws the ground as the game does.
//
// Rows and layers are given out once in a garden's visit and keep their meaning until it is left: a later GroundSurfaces
// has the same looks and pictures as an earlier one and maybe more. So one set of textures serves every record of a frame.

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "render/terrain/terrain_work.h"

namespace detip::native::render::terrain {

// A picture and its smaller levels, RGBA8, square, each level half the side of the one before down to one texel.
struct GroundPicture {
  uint32_t side = 0;
  std::vector<std::vector<uint8_t>> levels;
};

// How a mod's sand or snow looks: layers of GroundSurfaces::pictures plus one, 0 for the game's own.
struct GroundLook {
  float colour_layer = 0.0f;
  float normal_layer = 0.0f;
  float uv_scale = 1.0f;    // how often the pictures repeat against the game's
  float glow_layer = 0.0f;  // 0 for the glow's colour alone, below 0 while its picture is not read
  float glow[3] = {};       // what it gives out of its own, its strength in it; black for none
  float unused = 0.0f;
};

struct GroundSurfaces {
  // The rows of `looks`, 0 the game's own among them: what an entry of `ids` has bits for.
  static constexpr uint32_t kMostLooks = 128;
  // Added to an entry of `ids`: every vertex that a pixel starting its taps at this texel reads has the same ground of
  // the base, or none of the base (render_terrain_surfaces.hlsli).
  static constexpr uint8_t kSharedByCell = 128;

  // The strongest a ground glows: a glow's colour in `tints` is over it.
  static constexpr float kMostGlow = 2.0f;

  // The grass colours kept for a vertex: the short grass's at the root and at the tip of a blade, the long grass's, and
  // what each of the two gives out of its own.
  enum Tint : uint8_t { kGrassRoot, kGrassTip, kLongGrass, kGrassGlow, kLongGrassGlow, kTintCount };

  // Four bytes a vertex, texel (x, z) at row z as the field textures.
  using Map = std::array<uint8_t, FieldImages::kTexels * 4>;

  // The row of `looks` of the vertex's sand (byte 2) and snow (byte 3); the first two bytes are 0.
  Map ids{};
  // The mods' grass colours: rgb the colour times a, and a 255 where the grass is a mod's with that colour, 0 where it is
  // the game's. A vertex without grass has its neighbours' mean, so a blade between two vertices keeps its colour.
  std::array<Map, kTintCount> tints{};
  uint64_t maps_serial = 0;  // changes whenever `ids` or `tints` do
  std::vector<GroundLook> looks;
  std::vector<std::shared_ptr<const GroundPicture>> pictures;  // by layer, all of one side; null while one is being read
  uint64_t looks_serial = 0;  // goes up whenever `looks` or `pictures` change
  uint32_t bases = 0;         // a bit for each of the four grounds, short grass first, that shows something of a mod's
  uint32_t glowing = 0;       // a bit for each of them that glows somewhere
};

}  // namespace detip::native::render::terrain
