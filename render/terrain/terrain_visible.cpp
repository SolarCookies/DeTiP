#include "render/terrain/terrain_visible.h"

#include <algorithm>
#include <cmath>

namespace detip::native::render::terrain {

namespace {

// A run's indices, 48 triangles: 24 cells of the grid's 128 a row, so a view's edges leave little drawn beside it.
constexpr uint32_t kRunIndices = 48 * 3;

// The most indices out of view drawn along to make one stretch of two: fewer cost less than a draw.
constexpr uint32_t kJoinedIndices = 2 * kRunIndices;

// How field A's height becomes the ground's (TerrainConstants::height_decode, the game's R * 72 - 31).
constexpr float kHeightRange = 72.0f;
constexpr float kHeightLeast = -31.0f;

// More than the top shell stands along the normal (0.08 a layer of twelve), and the slack for the maths' rounding.
constexpr float kGridMargin = 1.5f;

// A fin's top edge: its most height, and the slack over the sway of up to 1.
constexpr float kFinHeight = 15.0f;
constexpr float kFinMargin = 1.5f;

void Include(Bounds& bounds, const Bounds& more) {
  for (size_t axis = 0; axis < 3; ++axis) {
    bounds.least[axis] = std::min(bounds.least[axis], more.least[axis]);
    bounds.most[axis] = std::max(bounds.most[axis], more.most[axis]);
  }
}

// Whether every point of the box is on the far side of the plane: the greatest product over the box is below 0.
bool Beyond(const std::array<float, 4>& plane, const Bounds& bounds) {
  float most = plane[3];
  for (size_t axis = 0; axis < 3; ++axis) {
    most += plane[axis] * (plane[axis] > 0.0f ? bounds.most[axis] : bounds.least[axis]);
  }
  return most < 0.0f;
}

// The view's left, right, bottom and top planes and the one through the eye, a point inside having a product above 0 with
// each. The near and far planes are left out: they cut away little.
std::array<std::array<float, 4>, 5> PlanesOf(const float (&m)[4][4]) {
  std::array<std::array<float, 4>, 5> planes{};
  for (size_t i = 0; i < 4; ++i) {
    planes[0][i] = m[3][i] + m[0][i];
    planes[1][i] = m[3][i] - m[0][i];
    planes[2][i] = m[3][i] + m[1][i];
    planes[3][i] = m[3][i] - m[1][i];
    planes[4][i] = m[3][i];
  }
  return planes;
}

}  // namespace

IndexRuns::IndexRuns(std::span<const uint32_t> indices, std::span<const Bounds> vertices) {
  runs_.reserve(indices.size() / kRunIndices + 1);
  for (uint32_t first = 0; first < indices.size(); first += kRunIndices) {
    const std::span<const uint32_t> part = indices.subspan(first, std::min<size_t>(kRunIndices, indices.size() - first));
    Run run{{first, uint32_t(part.size())}, vertices[part[0]]};
    for (const uint32_t index : part) {
      Include(run.bounds, vertices[index]);
    }
    runs_.push_back(run);
  }
}

std::vector<IndexRange> IndexRuns::Visible(const float (&view_projection)[4][4]) const {
  const std::array<std::array<float, 4>, 5> planes = PlanesOf(view_projection);
  std::vector<IndexRange> ranges;
  for (const Run& run : runs_) {
    if (std::ranges::any_of(planes, [&run](const std::array<float, 4>& plane) { return Beyond(plane, run.bounds); })) {
      continue;
    }
    if (!ranges.empty() && run.range.first - (ranges.back().first + ranges.back().count) <= kJoinedIndices) {
      ranges.back().count = run.range.first + run.range.count - ranges.back().first;
    } else {
      ranges.push_back(run.range);
    }
  }
  return ranges;
}

std::vector<Bounds> GridBounds(const FieldImages& images, float width) {
  constexpr int32_t kTexels = int32_t(kGridVertices);
  // Grid vertex i reads at texel i * 129 / 128 - 0.5 (BuildShellGrid): the two texels round it, and one more each side.
  const auto first = [](int32_t i) { return std::clamp(int32_t(std::floor(double(i) * 129.0 / 128.0 - 0.5)) - 1, 0, kTexels - 1); };
  const auto last = [](int32_t i) { return std::clamp(int32_t(std::floor(double(i) * 129.0 / 128.0 - 0.5)) + 2, 0, kTexels - 1); };
  std::vector<Bounds> bounds(size_t(kTexels) * kTexels);
  for (int32_t z = 0; z < kTexels; ++z) {
    for (int32_t x = 0; x < kTexels; ++x) {
      uint8_t least = 255, most = 0;
      for (int32_t row = first(z); row <= last(z); ++row) {
        for (int32_t column = first(x); column <= last(x); ++column) {
          const uint8_t height = images.a[(size_t(row) * kTexels + size_t(column)) * 4];
          least = std::min(least, height);
          most = std::max(most, height);
        }
      }
      // The garden's edge lies flat at 0, whatever its texels say.
      const float low = std::min(float(least) / 255.0f * kHeightRange + kHeightLeast, 0.0f);
      const float high = std::max(float(most) / 255.0f * kHeightRange + kHeightLeast, 0.0f);
      const float at_x = float(x) * width / float(kGridCells) - width * 0.5f;
      const float at_z = float(z) * width / float(kGridCells) - width * 0.5f;
      bounds[size_t(z) * kTexels + size_t(x)] = {{at_x - kGridMargin, low - kGridMargin, at_z - kGridMargin}, {at_x + kGridMargin, high + kGridMargin, at_z + kGridMargin}};
    }
  }
  return bounds;
}

std::vector<Bounds> FinBounds(const FinMesh& mesh) {
  std::vector<Bounds> bounds;
  bounds.reserve(mesh.vertices.size());
  for (const FinVertex& vertex : mesh.vertices) {
    const float* p = vertex.position;
    bounds.push_back({{p[0] - kFinMargin, p[1] - kFinMargin, p[2] - kFinMargin}, {p[0] + kFinMargin, p[1] + kFinHeight + kFinMargin, p[2] + kFinMargin}});
  }
  return bounds;
}

}  // namespace detip::native::render::terrain
