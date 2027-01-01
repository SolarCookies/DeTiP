#pragma once

// The garden's ground in the world, for what lights from it and what rays hit: the grid's corners, and the ground that
// glows as quads that emit (docs/native_fabric_packets.md 4.8). Plain data, no device.

#include <cstdint>
#include <vector>

#include "render/terrain/ground_surfaces.h"
#include "render/terrain/terrain_work.h"

namespace detip::native::render::terrain {

// The grid's vertices in the world, three floats each, vertex z * kGridVertices + x: where the ground's vertex shader puts
// them (render_terrain.hlsl GroundVertexStage). `height_decode` is TerrainConstants::height_decode.
std::vector<float> GroundPositions(const FieldImages& fields, const float height_decode[4], float width);

// A cell of the grid that glows, or its share of one glow picture. It lies over the ground by the height its light leaves
// from and glows all round, as grains and blades do: a flat sheet in the ground's own plane would leave the ground right
// beside it dark.
struct GroundEmitter {
  float corners[4][3] = {};  // in order round it, the first and third on the diagonal the grid splits its cells by
  float uvs[4][2] = {};      // where the ground shows the picture
  float scale[3] = {};       // the glow's colour, or what the picture's texels are times
  uint32_t picture = 0;      // a layer of GroundSurfaces::pictures plus one, 0 for the colour alone
};

// Every part of the ground that glows, as far as it shows: sand and snow with a glow picture have a quad a cell for each
// picture, the long grass has one, and all else that glows in a cell shares one in its colour.
std::vector<GroundEmitter> GroundEmittersOf(const FieldImages& fields, const GroundSurfaces& surfaces, const float height_decode[4], float width);

}  // namespace detip::native::render::terrain
