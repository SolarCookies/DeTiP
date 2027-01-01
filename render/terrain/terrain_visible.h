#pragma once

// The part of the ground's index lists a view can see. The ground, its grass shells and the long grass fins are lists over
// the whole garden, of which the camera shows a part; the triangles outside the view cost the GPU their vertices all the
// same, twelve times over for the shells. A list is cut into runs of triangles that follow one another, each with the box
// round it, and a frame draws the runs whose box reaches into the view, in the list's order: the same pixels, as every
// triangle left out lies outside the view. The list itself stays in one buffer: a phone's GPU takes twice as long over
// indices written anew each frame.

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "render/terrain/terrain_work.h"

namespace detip::native::render::terrain {

// The bounds of a vertex as every draw of the list may place it, or of a run of triangles.
struct Bounds {
  std::array<float, 3> least{};
  std::array<float, 3> most{};
};

// A stretch of an index list.
struct IndexRange {
  uint32_t first = 0;
  uint32_t count = 0;
};

// The runs of an index list.
class IndexRuns {
 public:
  IndexRuns() = default;
  IndexRuns(std::span<const uint32_t> indices, std::span<const Bounds> vertices);

  // The stretches of the list to draw for the runs that reach into the view, in order; two with little between them are one.
  // The view's rows are the constants' (TerrainConstants::view_projection: a clip coordinate is a row's product with the
  // point).
  std::vector<IndexRange> Visible(const float (&view_projection)[4][4]) const;

 private:
  struct Run {
    IndexRange range;
    Bounds bounds;
  };
  std::vector<Run> runs_;
};

// The grid's vertices as the ground's vertex shaders may place them over a field: its heights read between texels, and the
// shells' small way up along the normal.
std::vector<Bounds> GridBounds(const FieldImages& images, float width);

// The fins' vertices, their top edges raised and swaying (TerrainLongGrassFinsVS).
std::vector<Bounds> FinBounds(const FinMesh& mesh);

}  // namespace detip::native::render::terrain
