#include "assets/authored/authored_solid.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <vector>

namespace detip::native::assets::authored {

namespace {

using json = nlohmann::json;

// The surfaces of a triangle, as the game's own gardens have them.
constexpr uint32_t kSolidSurface = 0x4;
constexpr uint32_t kFloorSurface = 0x8;
constexpr uint32_t kDeadEndSurface = 0x8000;
constexpr uint32_t kCameraSurface = 0x80000;

constexpr std::array kKinds = {
    SolidKind{kGroundKind, kSolidSurface | kFloorSurface, "Stood on and walked into: earth, rock, a floor, at any slope"},
    SolidKind{"wall", kSolidSurface | kDeadEndSurface, "Walked into and never stood on: the end of the world"},
    SolidKind{"camera", kCameraSurface, "Met by the camera and nothing else"},
    SolidKind{kNoSolidKind, 0, "Gone through: leaves, water"},
};

constexpr double kCellSize = 100.0;       // of the grid the triangles are looked up in, as the game's gardens have it
constexpr double kMostCells = 1 << 16;    // a larger model has larger cells
constexpr double kSmallestArea = 1e-9;    // a triangle of less has no side to be hit from

struct SolidTriangle {
  std::array<uint32_t, 3> corners{};  // by the list of places
  uint32_t surfaces = 0;
};

using Cell = std::array<int32_t, 3>;

Cell CellOf(const Vec3& place, double size) {
  const auto along = [size](double part) { return static_cast<int32_t>(std::floor(part / size)); };
  return {along(place.x), along(place.y), along(place.z)};
}

// The grid: cells of one size from the lowest to the highest, the x axis the fastest, then y.
struct Grid {
  double size = kCellSize;
  Cell low{};
  Cell high{};

  explicit Grid(const Box& box) {
    for (;; size *= 2.0) {
      low = CellOf(box.low, size);
      high = CellOf(box.high, size);
      if (Cells(0) * Cells(1) * Cells(2) <= kMostCells) {
        return;
      }
    }
  }

  double Cells(size_t axis) const { return static_cast<double>(high[axis]) - low[axis] + 1.0; }
  int32_t Row() const { return high[0] - low[0] + 1; }
  int32_t Layer() const { return Row() * (high[1] - low[1] + 1); }
  size_t Count() const { return static_cast<size_t>(Layer()) * static_cast<size_t>(high[2] - low[2] + 1); }
  size_t IndexOf(const Cell& cell) const { return static_cast<size_t>(cell[0] - low[0]) + static_cast<size_t>(cell[1] - low[1]) * Row() + static_cast<size_t>(cell[2] - low[2]) * Layer(); }
};

// Whether the plane of a triangle goes through a cell: with the box of the triangle over the cell, that it is in it.
bool PlaneMeets(const Vec3& corner, const Vec3& normal, const Cell& cell, double size) {
  double middle = 0.0;
  double reach = 0.0;
  for (size_t axis = 0; axis < 3; ++axis) {
    middle += normal[axis] * ((cell[axis] + 0.5) * size - corner[axis]);
    reach += std::fabs(normal[axis]) * size * 0.5;
  }
  return std::fabs(middle) <= reach * 1.001;
}

// The solid triangles of the pieces and their places. A triangle is only hit from the side its corners go around counter
// clockwise, which is turned to be the side its normals are on.
std::vector<SolidTriangle> SolidTrianglesOf(std::span<const Piece> pieces, std::span<const uint32_t> surfaces, std::vector<Vec3>& places) {
  std::vector<SolidTriangle> triangles;
  for (size_t p = 0; p < pieces.size(); ++p) {
    if (surfaces[p] == 0) {
      continue;
    }
    const Piece& piece = pieces[p];
    const uint32_t first = static_cast<uint32_t>(places.size());
    std::ranges::transform(piece.vertices, std::back_inserter(places), &Vertex::place);
    for (size_t t = 0; t + 2 < piece.triangles.size(); t += 3) {
      const std::array<uint16_t, 3> corner = {piece.triangles[t], piece.triangles[t + 1], piece.triangles[t + 2]};
      const Vertex& a = piece.vertices[corner[0]];
      const Vertex& b = piece.vertices[corner[1]];
      const Vertex& c = piece.vertices[corner[2]];
      const Vec3 side = Cross(b.place - a.place, c.place - a.place);
      if (Length(side) < kSmallestArea) {
        continue;
      }
      const bool turned = Dot(side, a.normal + b.normal + c.normal) < 0.0;
      triangles.push_back({.corners = {first + corner[0], first + corner[turned ? 2 : 1], first + corner[turned ? 1 : 2]}, .surfaces = surfaces[p]});
    }
  }
  return triangles;
}

// Which triangles are in each cell. One is in every cell it goes through, since a test only looks in those it goes through itself.
std::vector<std::vector<uint32_t>> CellsOf(const Grid& grid, std::span<const SolidTriangle> triangles, std::span<const Vec3> places) {
  std::vector<std::vector<uint32_t>> cells(grid.Count());
  for (uint32_t i = 0; i < triangles.size(); ++i) {
    const auto& [a, b, c] = triangles[i].corners;
    Box box;
    box.Add(places[a]);
    box.Add(places[b]);
    box.Add(places[c]);
    const Vec3 normal = Cross(places[b] - places[a], places[c] - places[a]);
    const Cell low = CellOf(box.low, grid.size);
    const Cell high = CellOf(box.high, grid.size);
    for (int32_t z = low[2]; z <= high[2]; ++z) {
      for (int32_t y = low[1]; y <= high[1]; ++y) {
        for (int32_t x = low[0]; x <= high[0]; ++x) {
          if (const Cell cell = {x, y, z}; PlaneMeets(places[a], normal, cell, grid.size)) {
            cells[grid.IndexOf(cell)].push_back(i);
          }
        }
      }
    }
  }
  return cells;
}

}  // namespace

std::span<const SolidKind> SolidKinds() {
  return kKinds;
}

const SolidKind* FindSolidKind(std::string_view name) {
  const auto found = std::ranges::find(kKinds, name, &SolidKind::name);
  return found != kKinds.end() ? &*found : nullptr;
}

json TriangleHits(std::span<const Piece> pieces, std::span<const uint32_t> surfaces, GlbWriter& writer) {
  std::vector<Vec3> places;
  const std::vector<SolidTriangle> triangles = SolidTrianglesOf(pieces, surfaces, places);
  if (triangles.empty()) {
    return nullptr;
  }
  Box box;
  std::vector<float> positions;
  for (const Vec3& place : places) {
    box.Add(place);
    for (size_t axis = 0; axis < 3; ++axis) {
      positions.push_back(static_cast<float>(place[axis]));
    }
  }
  const Grid grid(box);
  std::vector<uint32_t> perCell;
  std::vector<uint32_t> corners;
  std::vector<uint32_t> masks;
  uint32_t all = 0;
  for (const std::vector<uint32_t>& cell : CellsOf(grid, triangles, places)) {
    perCell.push_back(static_cast<uint32_t>(cell.size()));
    for (const uint32_t i : cell) {
      corners.insert(corners.end(), triangles[i].corners.begin(), triangles[i].corners.end());
      masks.push_back(triangles[i].surfaces);
      all |= triangles[i].surfaces;
    }
  }
  const std::vector<uint16_t> nothing(masks.size(), 0);  // of no group and no kind of surface, as every one of the gardens'
  json cubes = {
      {"type", "cubes"}, {"surface_mask", all}, {"low_cell", grid.low}, {"high_cell", grid.high}, {"row", grid.Row()}, {"layer", grid.Layer()}, {"cell_size", static_cast<int32_t>(grid.size)}, {"origin", {0, 0, 0}},
      {"cell_count", perCell.size()}, {"triangles_per_cell", writer.AddLongIndices(perCell)}, {"triangle_count", masks.size()},
      {"corners", writer.AddLongIndices(corners)}, {"surface_masks", writer.AddLongIndices(masks)}, {"groups", writer.AddIndices(nothing)}, {"surface_types", writer.AddIndices(nothing)},
  };
  return {{"position_count", places.size()}, {"positions", writer.AddFloats(positions, 3)}, {"units", json::array({std::move(cubes)})}};
}

}  // namespace detip::native::assets::authored
