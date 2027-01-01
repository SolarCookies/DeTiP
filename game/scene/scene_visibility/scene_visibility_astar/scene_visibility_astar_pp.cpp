// scene_visibility_astar_pp, native: line of sight over the two layer grid graph: the cells between two positions
// walked with Bresenham's line, each step tested for a connection to the cell before and for whether its node lets the
// line through.

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The end cells of a line over the graph: each position's closest cell on the base layer, then that node's cell as
// aStarDataPPGetNodeXZ gives it.
struct EndCells {
  int32_t sourceX = 0;
  int32_t sourceZ = 0;
  int32_t destinationX = 0;
  int32_t destinationZ = 0;
};

// The end cells of the line from source to destination; false when either position is off the grid.
bool FindEndCells(const astar::aStarData_s* graph, const ml::mlVec* source, const ml::mlVec* destination, EndCells* cells) {
  const astar::aStarDataPP_s* pp = reinterpret_cast<const astar::aStarDataPP_s*>(graph);
  int32_t x = 0;
  int32_t z = 0;
  if (!astar::meGetClosestNodeToPositionOnLayer(source, pp->nodeSize, pp->minBaseX, pp->minBaseZ, pp->numberOfNodesBaseX, pp->numberOfNodesBaseZ, &x, &z)) {
    return false;
  }
  astar::aStarDataPPGetNodeXZ(graph, pp->numberOfNodesBaseX * z + x, &cells->sourceX, &cells->sourceZ, nullptr);
  if (!astar::meGetClosestNodeToPositionOnLayer(destination, pp->nodeSize, pp->minBaseX, pp->minBaseZ, pp->numberOfNodesBaseX, pp->numberOfNodesBaseZ, &x, &z)) {
    return false;
  }
  astar::aStarDataPPGetNodeXZ(graph, pp->numberOfNodesBaseX * z + x, &cells->destinationX, &cells->destinationZ, nullptr);
  return true;
}

// Bresenham's line between the end cells, a cell at a time along the major axis.
class GridLine {
 public:
  GridLine(const astar::aStarData_s* graph, const EndCells& cells) : stride_(reinterpret_cast<const astar::aStarDataPP_s*>(graph)->numberOfNodesBaseX) {
    z_ = cells.sourceZ;
    x_ = cells.sourceX;
    node_ = stride_ * z_ + x_;
    endX_ = cells.destinationX;
    endZ_ = cells.destinationZ;
    const int32_t dx = endX_ - x_;
    const int32_t dz = endZ_ - z_;
    twiceDx_ = (dx < 0 ? -dx : dx) * 2;
    twiceDz_ = (dz < 0 ? -dz : dz) * 2;
    stepX_ = dx < 0 ? -1 : 1;
    stepZ_ = dz < 0 ? -1 : 1;
    xMajor_ = twiceDx_ > twiceDz_;
    error_ = xMajor_ ? twiceDz_ - twiceDx_ / 2 : twiceDx_ - twiceDz_ / 2;
  }

  // Whether the two ends are the same cell.
  bool Empty() const { return x_ == endX_ && z_ == endZ_; }

  // The next cell along the line; returns its node.
  int32_t Step() {
    if (xMajor_) {
      if (error_ >= 0) {
        z_ += stepZ_;
        error_ -= twiceDx_;
      }
      x_ += stepX_;
      error_ += twiceDz_;
    } else {
      if (error_ >= 0) {
        x_ += stepX_;
        error_ -= twiceDz_;
      }
      z_ += stepZ_;
      error_ += twiceDx_;
    }
    node_ = stride_ * z_ + x_;
    return node_;
  }

  // Whether the walk reached the destination's column (x major) or row.
  bool AtEnd() const { return xMajor_ ? x_ == endX_ : z_ == endZ_; }

  int32_t node() const { return node_; }

 private:
  int32_t stride_;
  int32_t x_ = 0;
  int32_t z_ = 0;
  int32_t node_ = 0;
  int32_t endX_ = 0;
  int32_t endZ_ = 0;
  int32_t twiceDx_ = 0;
  int32_t twiceDz_ = 0;
  int32_t stepX_ = 0;
  int32_t stepZ_ = 0;
  int32_t error_ = 0;
  bool xMajor_ = false;
};

}  // namespace

// _sceneVisibilityAStarPPCheck(scene, source, destination, flags, ignoreRegion, lastClear, tag, surfaceTable): whether
// the line from source to destination is clear: every cell along it connected to the one before (unless flags has
// kVisibilityCheckSkipConnection) and passed by _sceneVisibilityAStarCommonTestNode, the last cell only needing the
// connection. When it is blocked the position of the last clear node goes to lastClear (when given). 0 without a graph
// or off the grid.
int32_t _sceneVisibilityAStarPPCheck(app::appScene_s* scene, const ml::mlVec* source, const ml::mlVec* destination, uint32_t flags, const sceneRegion_s* ignoreRegion, ml::mlVec* lastClear, uint32_t tag, const astar::aStarSurfaceTable_s* surfaceTable) {
  const astar::aStarData_s* graph = scene->aStar.data;
  EndCells cells;
  if (graph == nullptr || !FindEndCells(graph, source, destination, &cells)) {
    return 0;
  }
  GridLine line(graph, cells);
  if (line.Empty()) {
    return 1;
  }
  int32_t previous = line.node();
  for (;;) {
    const int32_t node = line.Step();
    if ((flags & kVisibilityCheckSkipConnection) == 0 && _sceneVisibilityAStarCommonTestNodeConnection(graph, node, previous) == 0) {
      break;
    }
    if (line.AtEnd()) {
      return 1;
    }
    if (_sceneVisibilityAStarCommonTestNode(scene, graph, node, previous, flags, ignoreRegion, tag, surfaceTable) == 0) {
      break;
    }
    previous = node;
  }
  if (lastClear != nullptr) {
    const ml::mlVec& position = astar::Node(graph, previous)->position;
    *lastClear = position;
  }
  return 0;
}
DETIP_NATIVE(sub_8226FDB8, _sceneVisibilityAStarPPCheck);

// sceneVisibilityAStarCountObstructions(scene, source, destination, [unused] x4, surfaceTable): how many steps of the
// line from source to destination are blocked: each cell not connected to the one before counts, and each cell but the
// last that a solid check of _sceneVisibilityAStarCommonTestNode fails counts again. 0 for one cell, -1 without a graph
// or off the grid.
int32_t sceneVisibilityAStarCountObstructions(app::appScene_s* scene, const ml::mlVec* source, const ml::mlVec* destination, [[maybe_unused]] uint32_t unused3, [[maybe_unused]] uint32_t unused4, [[maybe_unused]] uint32_t unused5, [[maybe_unused]] uint32_t unused6, const astar::aStarSurfaceTable_s* surfaceTable) {
  const astar::aStarData_s* graph = scene->aStar.data;
  EndCells cells;
  if (graph == nullptr || !FindEndCells(graph, source, destination, &cells)) {
    return -1;
  }
  GridLine line(graph, cells);
  if (line.Empty()) {
    return 0;
  }
  int32_t count = 0;
  int32_t previous = line.node();
  for (;;) {
    const int32_t node = line.Step();
    if (_sceneVisibilityAStarCommonTestNodeConnection(graph, node, previous) == 0) {
      ++count;
    }
    if (line.AtEnd()) {
      return count;
    }
    if (_sceneVisibilityAStarCommonTestNode(scene, graph, node, previous, kVisibilityCheckSolid, nullptr, 0, surfaceTable) == 0) {
      ++count;
    }
    previous = node;
  }
}
DETIP_NATIVE(sub_82270078, sceneVisibilityAStarCountObstructions);

}  // namespace detip::native::scene
