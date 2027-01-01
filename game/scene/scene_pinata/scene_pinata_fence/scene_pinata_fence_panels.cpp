// scene_pinata_fence_panels, native: the fence panels of the pinata garden, kept as a byte grid of panel bits (two
// layers of rows: panels along x, then along z), and what they do to the A* nodes around them: the moves of the nodes
// beside a panel, their free space through the pinata game's proximity maps, and the nodes a gate is passed through by.

#include "game/scene/scene_pinata_target.h"

#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/imap/imap_types.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_target_pending.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_avatar.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kHalfCell = 8.0f;        // 0x82152408
constexpr float kInverseCell = 0.0625f;  // 0x821611C8
constexpr float kGateReach = 16.0f;      // 0x8200843C, how far past a gate its far side is looked for
constexpr float kEpsilon = 0.0001f;      // 0x82161404

// The grid is this much larger than the garden, in cells of 16.
constexpr int32_t kGridMargin = 32;
constexpr int32_t kCellSize = 16;

// The panel layers: the panels facing along x (dir 0 and 2) and along z (dir 1 and 3).
constexpr int32_t kLayerFacingX = 0;
constexpr int32_t kLayerFacingZ = 1;
constexpr int32_t kLayers = 2;

// The four fence directions (+x, -z, -x, +z); another leaves a position where it is.
constexpr uint32_t kLastDir = 3;

// Whether a fence direction faces along x.
bool FacesX(uint32_t dir) {
  return dir == 0 || dir == 2;
}

// The grid byte of a cell: (rows * layer + row) * rowSize + column into the grid.
uint8_t& Cell(const scenePinataFencePanels_s* panels, int32_t column, int32_t row, int32_t layer) {
  return panels->grid[(panels->rows * layer + row) * panels->rowSize + column];
}

// The scene's graph, the PP kind (the owner scene's sceneAStarWorkspace_s data).
astar::aStarDataPP_s* OwnerGrid(const scenePinataFencePanels_s* panels) {
  return reinterpret_cast<astar::aStarDataPP_s*>(panels->owner->aStar.data.get());
}

// The fine grid's node at a position (meGetClosestNodeToPositionOnLayer, clamped to the grid), as width * z + x.
int32_t FineNode(const astar::aStarDataPP_s* grid, const ml::mlVec* pos) {
  const int32_t width = grid->numberOfNodesBaseX;
  int32_t x = 0;
  int32_t z = 0;
  astar::meGetClosestNodeToPositionOnLayer(pos, grid->nodeSize, grid->minBaseX, grid->minBaseZ, width, grid->numberOfNodesBaseZ, &x, &z);
  return width * z + x;
}

}  // namespace

// scenePinataFencePanelsAddNoAStar(panels, pos, dir, bits): the panel bits set in the cell of a panel at pos, without
// telling the A* graph.
void scenePinataFencePanelsAddNoAStar(scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, uint32_t bits) {
  if (panels->grid == nullptr) {
    return;
  }
  int32_t column = 0;
  int32_t row = 0;
  int32_t layer = 0;
  meGetIndexes(panels, pos, dir, &column, &row, &layer);
  uint8_t& cell = Cell(panels, column, row, layer);
  cell = static_cast<uint8_t>(cell | bits);
}
DETIP_NATIVE(sub_8253EBB8, scenePinataFencePanelsAddNoAStar);

// scenePinataFencePanelsGetPanelsHere(panels, pos, dir): the panel bits of the cell of a panel at pos, 0 without a
// grid.
uint32_t scenePinataFencePanelsGetPanelsHere(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir) {
  if (panels->grid == nullptr) {
    return 0;
  }
  int32_t column = 0;
  int32_t row = 0;
  int32_t layer = 0;
  meGetIndexes(panels, pos, dir, &column, &row, &layer);
  return Cell(panels, column, row, layer);
}
DETIP_NATIVE(sub_8253ED20, scenePinataFencePanelsGetPanelsHere);

// meGetIndexes(panels, pos, dir, column, row, layer): the grid cell of a fence panel at pos facing dir: pos moved by
// half the grid's span, half a cell back along x (dir 0 and 2, layer 0) or z (dir 1 and 3, layer 1), in cells rounded
// to nearest (fctid) and then cut (fctiwz). Another dir leaves the layer as it was and moves nothing.
void meGetIndexes(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, int32_t* column, int32_t* row, int32_t* layer) {
  float x = static_cast<float>(panels->spanX) * 0.5f + pos->x;
  float z = static_cast<float>(panels->spanZ) * 0.5f + pos->z;
  if (dir <= kLastDir) {
    const bool facesX = FacesX(dir);
    if (facesX) {
      x -= kHalfCell;
    } else {
      z -= kHalfCell;
    }
    *layer = facesX ? kLayerFacingX : kLayerFacingZ;
  }
  const float cellX = static_cast<float>(ml::fpu::ConvertToInt64(x * kInverseCell));
  const float cellZ = static_cast<float>(ml::fpu::ConvertToInt64(z * kInverseCell));
  *column = ml::fpu::ConvertToInt32TowardZero(cellX);
  *row = ml::fpu::ConvertToInt32TowardZero(cellZ);
}
DETIP_NATIVE(sub_8253E388, meGetIndexes);

// scenePinataFencePanelsConstruct(owner, garden): the panels of a garden: a grid 32 units larger than the garden, of
// 16 unit cells, cleared, in two layers (none for a garden without a size).
scenePinataFencePanels_s* scenePinataFencePanelsConstruct(app::appScene_s* owner, garden::gardenMain_s* garden) {
  scenePinataFencePanels_s* const panels = static_cast<scenePinataFencePanels_s*>(gl::glMemAllocCleared(sizeof(scenePinataFencePanels_s)));
  panels->owner = owner;
  panels->garden = garden;
  const int32_t size = garden::gardenMainGetMaxSize(garden);
  panels->size = size;
  panels->spanX = size + kGridMargin;
  panels->spanZ = panels->spanX;
  const int32_t columns = panels->spanX / kCellSize + 1;
  const int32_t rows = panels->spanX / kCellSize + 1;
  panels->rowSize = columns;
  panels->rows = rows;
  if (size > 0) {
    panels->grid = static_cast<uint8_t*>(gl::glMemAllocCleared(static_cast<uint32_t>(rows * columns * kLayers)));
  }
  return panels;
}
DETIP_NATIVE(sub_8253E898, scenePinataFencePanelsConstruct);

namespace {

// A panel cell changed from `before` to `after`: when its blocking panels came or went, the A* node radii beside it
// are worked out again and its influence map cell is logged dirty. The original then stores the panels' update word
// back unchanged, which does nothing.
void PanelsChanged(const scenePinataFencePanels_s* panels, const app::appScene_s* scene, const ml::mlVec* pos, uint32_t dir, uint32_t before, uint32_t after, uint32_t added) {
  const bool blockedBefore = (before & ~kScenePinataFencePanelOpening) != 0;
  const bool blockedAfter = (after & ~kScenePinataFencePanelOpening) != 0;
  if (blockedBefore == blockedAfter) {
    return;
  }
  meUpdateNodeRadiiForAdjacentNodes(panels, pos, dir, added);
  scenePinataIMapWorkspace_s* const imap = scene->game->iMap;
  if (imap == nullptr) {
    return;
  }
  const imap::imapInst_s* const inst = imap->inst;
  imap::imapCoord_s coord;
  if (inst != nullptr && imap::imapDataCellGetIMapCoordsFromWp(inst->data, pos, &coord) != 0) {
    meAddCellToDirtyList(imap, &coord);
  }
}

}  // namespace

// scenePinataFencePanelsAdd(panels, inst, pos, dir, bits): the panel bits set in the cell of a panel at pos, the A*
// nodes beside it and the influence map told when it now blocks.
void scenePinataFencePanelsAdd(scenePinataFencePanels_s* panels, avatar::avatarInst_s* inst, const ml::mlVec* pos, uint32_t dir, uint32_t bits) {
  const app::appScene_s* const scene = avatar::avatarInstGetScene(inst);
  if (panels->grid == nullptr) {
    return;
  }
  int32_t column = 0;
  int32_t row = 0;
  int32_t layer = 0;
  meGetIndexes(panels, pos, dir, &column, &row, &layer);
  uint8_t& cell = Cell(panels, column, row, layer);
  const uint32_t before = cell;
  const uint32_t after = (before | bits) & 0xFF;
  cell = static_cast<uint8_t>(after);
  PanelsChanged(panels, scene, pos, dir, before, after, 1);
}
DETIP_NATIVE(sub_8253EAB0, scenePinataFencePanelsAdd);

// scenePinataFencePanelsRemove(panels, inst, pos, dir, bits): the panel bits cleared in the cell of a panel at pos, the
// A* nodes beside it and the influence map told when it no longer blocks.
void scenePinataFencePanelsRemove(scenePinataFencePanels_s* panels, avatar::avatarInst_s* inst, const ml::mlVec* pos, uint32_t dir, uint32_t bits) {
  const app::appScene_s* const scene = avatar::avatarInstGetScene(inst);
  if (panels->grid == nullptr) {
    return;
  }
  int32_t column = 0;
  int32_t row = 0;
  int32_t layer = 0;
  meGetIndexes(panels, pos, dir, &column, &row, &layer);
  uint8_t& cell = Cell(panels, column, row, layer);
  const uint32_t before = cell;
  const uint32_t after = (before & ~bits) & 0xFF;
  cell = static_cast<uint8_t>(after);
  PanelsChanged(panels, scene, pos, dir, before, after, 0);
}
DETIP_NATIVE(sub_8253EC20, scenePinataFencePanelsRemove);

// scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(panels, out, pos, dir): the two A* nodes on either side of a panel
// at pos (half a cell across it: along z for dir 0 and 2, along x for 1 and 3).
void scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(const scenePinataFencePanels_s* panels, int32_t* out, const ml::mlVec* pos, uint32_t dir) {
  const astar::aStarDataPP_s* const grid = OwnerGrid(panels);
  ml::mlVec sides[2] = {*pos, *pos};
  if (dir <= kLastDir) {
    float ml::mlVec::* const axis = FacesX(dir) ? &ml::mlVec::z : &ml::mlVec::x;
    sides[0].*axis = sides[0].*axis - kHalfCell;
    sides[1].*axis = sides[1].*axis + kHalfCell;
  }
  for (int i = 0; i < 2; ++i) {
    out[i] = FineNode(grid, &sides[i]);
  }
}
DETIP_NATIVE(sub_8253EDA0, scenePinataFencePanelsGetNodesAdjacentToPanelAtPos);

// scenePinataFencePanelsGetNodesForPathingThroughGate(panels, out, gateNode, pos, dir, wanted, nearOnly): the nodes
// either side of a gate at pos into out[0..1], and when wanted, the overlay grid's node half a cell past it into
// *gateNode and (unless nearOnly) the two nodes either side of a panel 16 units past it into out[2..3] (all 0
// otherwise).
void scenePinataFencePanelsGetNodesForPathingThroughGate(const scenePinataFencePanels_s* panels, int32_t* out, int32_t* gateNode, const ml::mlVec* pos, uint32_t dir, uint32_t wanted, uint32_t nearOnly) {
  scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(panels, out, pos, dir);
  *gateNode = 0;
  out[2] = 0;
  out[3] = 0;
  if (wanted == 0) {
    return;
  }
  const ml::mlVec& direction = support::supportPinataGetCursorOffsets()[dir];
  const astar::aStarDataPP_s* const grid = OwnerGrid(panels);
  ml::mlVec near;
  near = direction * kHalfCell + *pos;
  ml::mlVec far;
  far = direction * kGateReach + *pos;
  const int32_t width = grid->numberOfNodesOverlayX;
  int32_t x = 0;
  int32_t z = 0;
  astar::meGetClosestNodeToPositionOnLayer(&near, grid->nodeSize, grid->minOverlayX, grid->minOverlayZ, width, grid->numberOfNodesOverlayZ, &x, &z);
  *gateNode = width * z + grid->numberOfNodesBase + x;
  if (nearOnly == 0) {
    scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(panels, out + 2, &far, dir);
  }
}
DETIP_NATIVE(sub_8253EEB8, scenePinataFencePanelsGetNodesForPathingThroughGate);

// meUpdateNodeRadiiForAdjacentNodes(panels, pos, dir, added): the proximity maps of the two A* nodes beside a panel at
// pos stepped for the panel coming (added) or going, told which side of the node it is on: 2 or 1 when it lies off the
// node along -x or +x, else 4 or 3 along -z or +z, else 0.
void meUpdateNodeRadiiForAdjacentNodes(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, uint32_t added) {
  app::appScene_s* const owner = panels->owner;
  scenePinataAStarPPWorkspace_s* const pp = &owner->game->aStar;
  const astar::aStarData_s* const grid = owner->aStar.data;
  int32_t nodes[2] = {};
  scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(panels, nodes, pos, dir);
  for (int i = 0; i < 2; ++i) {
    const int32_t node = nodes[i];
    const ml::mlVec* const nodePos = reinterpret_cast<const ml::mlVec*>(grid->nodes + static_cast<int32_t>(grid->nodeStride) * node);
    const float dx = pos->x - nodePos->x;
    const float dz = pos->z - nodePos->z;
    uint32_t side = 0;
    bool decided = false;
    if (dx - kEpsilon > 0.0f || dx + kEpsilon < 0.0f) {
      const float sign = dx >= 0.0f ? 1.0f : -1.0f;
      if (sign == -1.0f) {
        side = 2;
        decided = true;
      } else if (sign == 1.0f) {
        side = 1;
        decided = true;
      }
    }
    if (!decided && (dz - kEpsilon > 0.0f || dz + kEpsilon < 0.0f)) {
      const float sign = dz >= 0.0f ? 1.0f : -1.0f;
      if (sign == -1.0f) {
        side = 4;
      } else if (sign == 1.0f) {
        side = 3;
      }
    }
    meApplyProximityMapStep(pp, pp->sceneAStar->data, node, side, added);
  }
}
DETIP_NATIVE(sub_8253F7A8, meUpdateNodeRadiiForAdjacentNodes);

namespace {

constexpr float kAroundOffset = 8.1f;  // 0x821616D8, a little over half a cell

// The six points around a panel facing dir, as (x, z) steps of kAroundOffset: three on each side of it, for a panel
// facing x, then for one facing z.
constexpr int32_t kAroundFacingX[6][2] = {{-1, 1}, {0, 1}, {1, 1}, {-1, -1}, {0, -1}, {1, -1}};
constexpr int32_t kAroundFacingZ[6][2] = {{1, -1}, {1, 0}, {1, 1}, {-1, -1}, {-1, 0}, {-1, 1}};

// A component moved by one step of kAroundOffset.
float Step(float value, int32_t step) {
  if (step > 0) {
    return value + kAroundOffset;
  }
  if (step < 0) {
    return value - kAroundOffset;
  }
  return value;
}

}  // namespace

// scenePinataFencePanelsGetNodesAroundPanelAtPos(panels, out, pos, dir) (name proposed): the six A* nodes around a
// panel at pos, three on either side of it (pos itself six times for a dir above 3).
void scenePinataFencePanelsGetNodesAroundPanelAtPos(const scenePinataFencePanels_s* panels, int32_t* out, const ml::mlVec* pos, uint32_t dir) {
  const astar::aStarDataPP_s* const grid = OwnerGrid(panels);
  ml::mlVec points[6];
  for (ml::mlVec& point : points) {
    point = *pos;
  }
  if (dir <= kLastDir) {
    const auto& steps = FacesX(dir) ? kAroundFacingX : kAroundFacingZ;
    for (int i = 0; i < 6; ++i) {
      points[i].x = Step(points[i].x, steps[i][0]);
      points[i].z = Step(points[i].z, steps[i][1]);
    }
  }
  for (int i = 0; i < 6; ++i) {
    out[i] = FineNode(grid, &points[i]);
  }
}
DETIP_NATIVE(sub_8253F5B0, scenePinataFencePanelsGetNodesAroundPanelAtPos);

// scenePinataFencePanelsUpdateAllNodeRadii(panels) (name proposed): when the panels changed, the moves of the A* node
// under the centre of every grid cell but the last row and column worked out again, the change then cleared.
void scenePinataFencePanelsUpdateAllNodeRadii(scenePinataFencePanels_s* panels) {
  if (panels->grid == nullptr || panels->updates == 0) {
    return;
  }
  ml::mlVec pos;
  for (int32_t row = 0; row < panels->rows - 1; ++row) {
    if (!(panels->rowSize - 1 > 0)) {
      continue;
    }
    pos.y = 0.0f;
    const float cellZ = static_cast<float>(row * kCellSize) + kHalfCell;
    for (int32_t column = 0; column < panels->rowSize - 1; ++column) {
      const float cellX = static_cast<float>(column * kCellSize) + kHalfCell;
      astar::aStarDataPP_s* const grid = OwnerGrid(panels);
      pos.x = cellX - static_cast<float>(panels->spanX) * 0.5f;
      pos.z = cellZ - static_cast<float>(panels->spanZ) * 0.5f;
      scenePinataFencePanelsUpdateNodeRadius(panels, FineNode(grid, &pos), grid);
    }
  }
  panels->updates = 0;
}
DETIP_NATIVE(sub_8253E938, scenePinataFencePanelsUpdateAllNodeRadii);

namespace {

// An A* node's moves (aStarNodeData_s.connectionMask): a bit per direction it may step in, cleared by the panels
// around it.
constexpr uint32_t kMoveWest = 0x01;
constexpr uint32_t kMoveEast = 0x02;
constexpr uint32_t kMoveNorth = 0x04;
constexpr uint32_t kMoveSouth = 0x08;
constexpr uint32_t kMoveNorthWest = 0x10;
constexpr uint32_t kMoveNorthEast = 0x20;
constexpr uint32_t kMoveSouthWest = 0x40;
constexpr uint32_t kMoveSouthEast = 0x80;
constexpr uint32_t kMoveAll = 0xFF;

// The grid index along one axis of a position already moved by half the grid's span, rounded as meGetIndexes does: to
// nearest (fctid), then cut (fctiwz).
int32_t PanelIndex(float value) {
  return ml::fpu::ConvertToInt32TowardZero(static_cast<float>(ml::fpu::ConvertToInt64(value * kInverseCell)));
}

// Whether the grid's row (counting through both layers) holds no blocking panel at the column.
bool PanelOpen(const scenePinataFencePanels_s* panels, int32_t row, int32_t column) {
  return (panels->grid[panels->rowSize * row + column] & ~kScenePinataFencePanelOpening) == 0;
}

// The panels of one side of a node: the one beside it and its two neighbours along the panel's line (before and after
// it), each open where the grid ends.
struct PanelSide {
  bool beside = true;
  bool before = true;
  bool after = true;
};

// A side in the first layer (dir 0 and 2) at (row, column): its neighbours west and east.
PanelSide SideInFirstLayer(const scenePinataFencePanels_s* panels, int32_t row, int32_t column) {
  PanelSide side;
  side.beside = PanelOpen(panels, row, column);
  if (column > 0) {
    side.before = PanelOpen(panels, row, column - 1);
  }
  if (column < panels->rowSize - 1) {
    side.after = PanelOpen(panels, row, column + 1);
  }
  return side;
}

// A side in the second layer (dir 1 and 3, its rows after the first layer's `rows`) at (row, column): its neighbours
// south and north.
PanelSide SideInSecondLayer(const scenePinataFencePanels_s* panels, int32_t rows, int32_t row, int32_t column) {
  PanelSide side;
  side.beside = PanelOpen(panels, rows + row, column);
  if (row > 0) {
    side.before = PanelOpen(panels, rows + row - 1, column);
  }
  if (row < rows - 1) {
    side.after = PanelOpen(panels, rows + row + 1, column);
  }
  return side;
}

}  // namespace

// scenePinataFencePanelsUpdateNodeRadius(panels, node, grid): the moves of an A* node of the fine grid worked out from
// the panels on its four sides: a blocked side bars its own direction and both diagonals through it, and a blocked
// panel next to a side bars the diagonal passing it. Nothing for a node below 0. Each position is built up a half cell
// at a time from the last, as the original rounds it.
void scenePinataFencePanelsUpdateNodeRadius(const scenePinataFencePanels_s* panels, int32_t node, astar::aStarDataPP_s* grid) {
  if (node < 0) {
    return;
  }
  astar::aStarNodeData_s* const nodeData = reinterpret_cast<astar::aStarNodeData_s*>(grid->data.nodes + static_cast<int32_t>(grid->data.nodeStride) * node);
  const float x = nodeData->position.x;
  const float halfSpanX = static_cast<float>(panels->spanX) * 0.5f;
  const float halfSpanZ = static_cast<float>(panels->spanZ) * 0.5f;
  // South (z - 8) and north (z + 8) of the node, in the column west of its centre.
  const float southZ = nodeData->position.z - kHalfCell;
  const float spanNodeX = halfSpanX + x;
  const int32_t southRow = PanelIndex(halfSpanZ + southZ);
  const int32_t southColumn = PanelIndex(spanNodeX - kHalfCell);
  const PanelSide south = SideInFirstLayer(panels, southRow, southColumn);
  const float centreZ = southZ + kHalfCell;
  const float northZ = centreZ + kHalfCell;
  const int32_t northColumn = PanelIndex(spanNodeX - kHalfCell);
  const int32_t northRow = PanelIndex(halfSpanZ + northZ);
  const PanelSide north = SideInFirstLayer(panels, northRow, northColumn);
  // West (x - 8) and east (x + 8) of the node, in the row south of its centre.
  const int32_t rows = panels->rows;
  const float backZ = northZ - kHalfCell;
  const float westX = x - kHalfCell;
  const float spanBackZ = halfSpanZ + backZ;
  const int32_t westColumn = PanelIndex(halfSpanX + westX);
  const int32_t westRow = PanelIndex(spanBackZ - kHalfCell);
  const PanelSide west = SideInSecondLayer(panels, rows, westRow, westColumn);
  const float centreX = westX + kHalfCell;
  const float eastX = centreX + kHalfCell;
  const int32_t eastRow = PanelIndex(spanBackZ - kHalfCell);
  const int32_t eastColumn = PanelIndex(halfSpanX + eastX);
  const PanelSide east = SideInSecondLayer(panels, rows, eastRow, eastColumn);
  uint32_t moves = kMoveAll;
  if (!north.beside) {
    moves &= ~(kMoveNorth | kMoveNorthWest | kMoveNorthEast);
  }
  if (!south.beside) {
    moves &= ~(kMoveSouth | kMoveSouthWest | kMoveSouthEast);
  }
  if (!west.beside) {
    moves &= ~(kMoveWest | kMoveNorthWest | kMoveSouthWest);
  }
  if (!east.beside) {
    moves &= ~(kMoveEast | kMoveNorthEast | kMoveSouthEast);
  }
  if (!west.after || !north.before) {
    moves &= ~kMoveNorthWest;
  }
  if (!east.after || !north.after) {
    moves &= ~kMoveNorthEast;
  }
  if (!west.before || !south.before) {
    moves &= ~kMoveSouthWest;
  }
  if (!east.before || !south.after) {
    moves &= ~kMoveSouthEast;
  }
  nodeData->connectionMask = static_cast<uint8_t>(moves);
}
DETIP_NATIVE(sub_8253E468, scenePinataFencePanelsUpdateNodeRadius);

namespace {

// The six points along a gate: steps of 8 to either side of its middle, the A* layer each point's node is looked for
// on, and which of them are taken back through the gate by a step of 8 (the original's table of six vector pointers
// at 0x82BF7EB0, each the static step or null).
constexpr int kGateSides = 6;
constexpr uint32_t kGateSideLayers[kGateSides] = {1, 2, 1, 1, 2, 1};  // 0x8213CAB4
constexpr bool kGateSideStepsBack[kGateSides] = {true, false, true, true, false, true};
constexpr float kGateBack = -8.0f;          // 0x821613D8, how far behind the gate its middle is
constexpr float kMinusTwentyFour = -24.0f;  // 0x821618EC
constexpr float kTwentyFour = 24.0f;        // 0x821611D8

// The gate's statics (the original's at 0x83E9CE28 to 0x83E9CE4C and their guard at 0x83EB1AD8): the side offsets, set
// up the first time, and the last step through a gate.
struct GateSides {
  bool setUp = false;
  float offsets[kGateSides] = {};
  ml::mlVec step = {};
};

GateSides& GetGateSides() {
  static GateSides sides;
  return sides;
}

// The side offsets set up the first time: -24, -16, -8, 8, 16 and 24.
void SetUpGateSideOffsets(GateSides& sides, float back) {
  if (sides.setUp) {
    return;
  }
  sides.offsets[3] = kHalfCell;
  sides.offsets[2] = back;
  sides.setUp = true;
  sides.offsets[0] = kMinusTwentyFour;
  sides.offsets[1] = -16.0f;
  sides.offsets[4] = kGateReach;
  sides.offsets[5] = kTwentyFour;
}

}  // namespace

// scenePinataFencePanelsGetGateSideNodes(panels, pos, dir, count): a new node list of the A* nodes along a gate at pos
// facing dir: six points 8 behind it, 8, 16 and 24 to either side (along z for dir 0 and 2, along x for 1 and 3), the
// first, third, fourth and last taken back through the gate by 8, each looked up on its layer; the middle count of
// them go into the list, each entry the node times 2.
astar::aStarNodeList_s* scenePinataFencePanelsGetGateSideNodes(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, int32_t count) {
  astar::aStarData_s* const grid = panels->owner->aStar.data;
  const int32_t first = (kGateSides - count) / 2;
  const int32_t end = kGateSides - first;
  GateSides& sides = GetGateSides();
  SetUpGateSideOffsets(sides, kGateBack);
  astar::aStarNodeList_s* const list = static_cast<astar::aStarNodeList_s*>(gl::glMemAlloc(sizeof(astar::aStarNodeList_s)));
  ds::dsList2ConstructX(&list->nodeList, sizeof(uint16_t), count, 0);
  const ml::mlVec& direction = support::supportPinataGetCursorOffsets()[dir];
  list->data = grid;
  const ml::mlVec middle = direction * kGateBack + *pos;
  ml::mlVec points[kGateSides];
  for (ml::mlVec& point : points) {
    point = middle;
  }
  if (dir <= kLastDir) {
    const bool sidesAlongZ = FacesX(dir);
    for (int i = 0; i < kGateSides; ++i) {
      if (sidesAlongZ) {
        points[i].z = sides.offsets[i] + middle.z;
      } else {
        points[i].x = sides.offsets[i] + middle.x;
      }
    }
  }
  sides.step = direction * kHalfCell;
  for (int i = 0; i < kGateSides; ++i) {
    if (!kGateSideStepsBack[i]) {
      continue;
    }
    points[i].x -= sides.step.x;
    points[i].y = middle.y - sides.step.y;
    points[i].z -= sides.step.z;
  }
  // Retail quirk: a point whose layer lookup fails leaves its node as the stack held it; natively it stays 0.
  int32_t nodes[kGateSides] = {};
  for (int i = 0; i < kGateSides; ++i) {
    astar::aStarDataPPGetClosestNodeToPositionForceLayer(grid, kGateSideLayers[i], &points[i], &nodes[i]);
  }
  for (int32_t i = first; i < end; ++i) {
    // dsList2Insert, inlined.
    uint16_t* const entry = static_cast<uint16_t*>(ds::dsList2Insert(&list->nodeList));
    *entry = static_cast<uint16_t>((static_cast<uint32_t>(nodes[i]) & 0x7FFF) << astar::kNodeListUnitNodeShift);
  }
  return list;
}
DETIP_NATIVE(sub_8253EFF8, scenePinataFencePanelsGetGateSideNodes);

}  // namespace detip::native::scene
