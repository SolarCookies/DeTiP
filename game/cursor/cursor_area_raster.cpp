// cursor_area_raster, native: the cursor area's rasterizer and the rectangle a ground action clamps on the surface: an
// area's polygon built into edges, filled scanline by scanline into cells, measured, and a ground action brushed over
// the cells (stage 1 game/cursor/cursor_camera.cpp, where the retail link order puts them before the camera).

#include <cmath>
#include <cstdint>
#include <utility>

#include "core/native.h"
#include "game/cursor/cursor_area.h"
#include "game/cursor/cursor_cookiecutter_pending.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_types.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cursor {

namespace {

namespace fpu = ml::fpu;

// cursorCameraClampRectToSurface's step: a border counts four world units.
constexpr int32_t kBorderShift = 2;

}  // namespace

// cursorCameraClampRectToSurface(surface, rect, border) (name proposed): the rectangle grown by border times 4 on each
// side, turned into the surface's vertex coordinates and clamped there.
void cursorCameraClampRectToSurface(diggablesurface::diggablesurfaceInst_s* surface, const cursorAreaBounds_s* rect, int32_t border) {
  const float grow = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(border) << kBorderShift));
  const float minX = rect->minX - grow;
  const float minZ = rect->minZ - grow;
  const float maxX = rect->maxX + grow;
  const float maxZ = rect->maxZ + grow;
  int32_t lowX = 0;
  int32_t lowZ = 0;
  int32_t highX = 0;
  int32_t highZ = 0;
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, fpu::ConvertToInt32TowardZero(static_cast<double>(minX)), fpu::ConvertToInt32TowardZero(static_cast<double>(minZ)), &lowX, &lowZ);
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, fpu::ConvertToInt32TowardZero(static_cast<double>(maxX)), fpu::ConvertToInt32TowardZero(static_cast<double>(maxZ)), &highX, &highZ);
  diggablesurface::diggablesurfaceInstClampVertexCoords(surface, lowX, lowZ, highX, highZ);
}
DETIP_NATIVE(sub_822C1318, cursorCameraClampRectToSurface);

namespace {

// A vertex's position scaled (y and z multiplied in the original's operand order).
ml::mlVec ScaledPoint(const cursorAreaVertex_s& vertex, float scale) {
  return vertex.pos * scale;
}

// The next block of a list, which grows by its step when it is full (dsList2Insert as the original inlines it).
template <typename T>
T* InsertBlock(ds::dsList2_s* list) {
  if (list->top == list->max) {
    ds::meRealloc(list, list->allocSize);
  }
  uint8_t* const block = list->top;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = block + list->blockSize;
  return reinterpret_cast<T*>(block);
}

}  // namespace

// cursorAreaBuildEdges(vertices, count, scale, pos, rot, edges) (name proposed): the edge list emptied and an edge added
// for each side of the polygon that is not level in z, its ends scaled (when scale is above zero) and moved by pos and
// rot (when either is given), its near end first.
void cursorAreaBuildEdges(const cursorAreaVertex_s* vertices, uint32_t count, float scale, const ml::mlVec* pos, const ml::mlRot_s* rot, ds::dsList2_s* edges) {
  edges->listSize = 0;
  edges->top = edges->base;
  if (count == 0) {
    return;
  }
  for (uint32_t index = 0; index < count; ++index) {
    const cursorAreaVertex_s& vertex = vertices[index];
    const cursorAreaVertex_s& next = vertices[(index + 1) % count];
    // A NaN scale uses the vertices as they are (the compare is unordered false).
    ml::mlVec a = scale > 0.0f ? ScaledPoint(vertex, scale) : vertex.pos;
    ml::mlVec b = scale > 0.0f ? ScaledPoint(next, scale) : next.pos;
    if (pos != nullptr || rot != nullptr) {
      ml::mlVecMovePosAndRotRelativeToPoint(&a, nullptr, &a, nullptr, pos, rot);
      ml::mlVecMovePosAndRotRelativeToPoint(&b, nullptr, &b, nullptr, pos, rot);
    }
    if (a.z > b.z) {
      std::swap(a, b);
    } else if (a.z == b.z) {
      continue;
    }
    const float run = b.x - a.x;
    const float rise = b.z - a.z;
    cursorAreaEdge_s* edge = InsertBlock<cursorAreaEdge_s>(edges);
    edge->nearZ = a.z;
    edge->farZ = b.z;
    edge->x = a.x;
    edge->slope = run / rise;
  }
}
DETIP_NATIVE(sub_822C0B40, cursorAreaBuildEdges);

namespace {

// The cursor actions that brush the ground at a point, and the kinds of action 27 that brush sand and snow.
constexpr int32_t kActionBrush = 27;
constexpr int32_t kActionBrushTwice = 29;
constexpr int32_t kActionBrushWide = 120;
constexpr int32_t kKindSand = 665;
constexpr int32_t kKindSnow = 666;

// The grass brush's modes and masks the brushes use.
constexpr uint32_t kBrushGrow = 1;
constexpr uint32_t kBrushWide = 3;
constexpr uint32_t kMaskShort = 1;
constexpr uint32_t kMaskLong = 2;
constexpr uint32_t kMaskWide = 11;
constexpr uint32_t kSandMode = 1;

// One brush of the surface's grass at pos and the same brush sent to the other boxes, the surface's tag counts then
// marked stale.
void BrushSurface(diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* pos, float radius, uint32_t mode, uint32_t mask, uint32_t user, uint32_t remote) {
  diggablesurface::meApplyGrassBrush(surface, pos->x, pos->z, radius, mode, mask, 0, user);
  diggablesurface::meApplyGrassRemoteBrush(pos->x, pos->z, radius, mode, mask, remote);
  surface->tagCountCacheInvalid = 1;
}

}  // namespace

// cursorAreaBrushAtPoint(action, surface, pos, kind, user, radius) (name proposed): the ground at pos brushed for a
// cursor action: 120 a wide brush, 29 two brushes, 27 one (or a sand or snow brush for kinds 665 and 666). Other
// actions do nothing. The original takes a third argument it never reads; it is left out.
void cursorAreaBrushAtPoint(int32_t action, diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* pos, int32_t kind, uint32_t user, float radius) {
  if (action == kActionBrush) {
    if (kind == kKindSand || kind == kKindSnow) {
      diggablesurface::diggablesurfaceSandAndSnowApplyLocalBrush(surface, pos, radius, kSandMode, kind == kKindSnow ? 1u : 0u, 0);
      return;
    }
    BrushSurface(surface, pos, radius, kBrushGrow, kMaskShort, user, 0);
  } else if (action == kActionBrushTwice) {
    BrushSurface(surface, pos, radius, kBrushGrow, kMaskShort, user, 0);
    BrushSurface(surface, pos, radius, kBrushGrow, kMaskLong, user, 1);
  } else if (action == kActionBrushWide) {
    BrushSurface(surface, pos, radius, kBrushWide, kMaskWide, 0, 0);
  }
}
DETIP_NATIVE(sub_822C0D30, cursorAreaBrushAtPoint);

namespace {

// The height every rasterized cell takes.
constexpr float kCellHeight = 3.0f;  // 0x8212B3DC

// The x of up to this many active edges are sorted on a row (the original's array in its frame).
constexpr uint32_t kRowMaxCrossings = 80;

}  // namespace

// cursorAreaRasterizeEdges(bounds, cell, edges, active, cells, count) (name proposed): a scanline fill of the edges over
// the bounds, a row every `cell` in z from the least z. On each row the active edges step along their slope (and leave
// once past their end), the edges the row reaches move from `edges` to `active`, their x are sorted and each pair spans
// cells `cell` apart from its left x. Each cell is counted in *count and, when `cells` is given, written there as
// (x, 3.0, z).
void cursorAreaRasterizeEdges(const cursorAreaBounds_s* bounds, float cell, ds::dsList2_s* edges, ds::dsList2_s* active, ml::mlVec* cells, uint32_t* count) {
  float z = bounds->minZ;
  active->listSize = 0;
  *count = 0;
  active->top = active->base;
  if (!(z < bounds->maxZ)) {
    return;
  }
  float xs[kRowMaxCrossings];
  do {
    // The active edges stepped to this row; an edge past its end is removed (the last moves into its place).
    for (auto* edge = reinterpret_cast<cursorAreaActiveEdge_s*>(active->base.get()); reinterpret_cast<uint8_t*>(edge) < active->top.get();) {
      const float end = edge->end;
      edge->x += edge->slope * cell;
      if (end < z) {
        ds::dsList2RemoveBlockQuick(active, edge);
      } else {
        ++edge;
      }
    }
    // The edges this row reaches made active at their x on it, and taken out of the edge list.
    for (auto* edge = reinterpret_cast<cursorAreaEdge_s*>(edges->base.get()); reinterpret_cast<uint8_t*>(edge) < edges->top.get();) {
      if (edge->nearZ > z || edge->farZ < z) {
        ++edge;
        continue;
      }
      cursorAreaActiveEdge_s* entry = InsertBlock<cursorAreaActiveEdge_s>(active);
      entry->end = edge->farZ;
      entry->slope = edge->slope;
      entry->x = edge->x + (z - edge->nearZ) * edge->slope;
      ds::dsList2RemoveBlockQuick(edges, edge);
    }
    // The row's x sorted, and each pair (left, right) filled from left in steps of `cell` while short of right.
    uint32_t crossings = 0;
    for (auto* edge = reinterpret_cast<cursorAreaActiveEdge_s*>(active->base.get()); reinterpret_cast<uint8_t*>(edge) < active->top.get(); ++edge) {
      xs[crossings] = edge->x;
      ++crossings;
    }
    if (crossings != 0) {
      crt::qsort(xs, crossings, sizeof(float), cursorAreaCompareX);
      if (static_cast<int32_t>(crossings - 1) > 0) {
        const uint32_t pairs = ((crossings - 2) >> 1) + 1;
        for (uint32_t pair = 0; pair < pairs; ++pair) {
          float x = xs[pair * 2];
          if (!(x < xs[pair * 2 + 1])) {
            continue;
          }
          uint32_t filled = *count;
          do {
            if (cells != nullptr) {
              ml::mlVec& out = cells[filled];
              out = {x, kCellHeight, z};
            }
            x += cell;
            ++filled;
          } while (x < xs[pair * 2 + 1]);
          *count = filled;
        }
      }
    }
    z += cell;
  } while (z < bounds->maxZ);
}
DETIP_NATIVE(sub_822C0EF8, cursorAreaRasterizeEdges);

namespace {

// The measure's cells are three units on a side.
constexpr float kMeasureCell = 3.0f;  // 0x8212B3DC
constexpr float kMeasureCellArea = 9.0f;  // 0x82161580

// What the measure keeps between calls (globals of the original): the bounds it last measured over (0x83EB1EF4), the
// area it last measured (0x83EB1EF0) and how many measurements there were (0x83E9CDE4).
cursorAreaBounds_s g_measureBounds;
float g_measuredArea = 0.0f;
uint32_t g_measureCount = 0;

}  // namespace

// cursorAreaMeasure(vertices, count, edges, active, measured) (name proposed): the polygon's edges built and rasterized
// over its bounds in cells of 3, and its area kept: the cells it covers times 9. Sets *measured and counts the
// measurement. Returns the area.
float cursorAreaMeasure(const cursorAreaVertex_s* vertices, uint32_t count, ds::dsList2_s* edges, ds::dsList2_s* active, uint32_t* measured) {
  uint32_t cells = 0;
  cursorAreaBuildEdges(vertices, count, 0.0f, nullptr, nullptr, edges);
  cursorAreaGetBounds(vertices, static_cast<int32_t>(count), nullptr, nullptr, &g_measureBounds);
  const float minZ = g_measureBounds.minZ;
  const float depth = g_measureBounds.maxZ - minZ;
  cursorAreaBounds_s bounds;
  bounds.maxX = g_measureBounds.maxX;
  g_measuredArea = 0.0f;
  bounds.minZ = minZ + depth * 0.0f;
  bounds.minX = g_measureBounds.minX;
  bounds.maxZ = depth + bounds.minZ;
  cursorAreaRasterizeEdges(&bounds, kMeasureCell, edges, active, nullptr, &cells);
  const float covered = static_cast<float>(cells);
  *measured = 1;
  ++g_measureCount;
  const float area = (covered + g_measuredArea) * kMeasureCellArea;
  g_measuredArea = area;
  return area;
}
DETIP_NATIVE(sub_822C1208, cursorAreaMeasure);

namespace {

// The cell actions brushed over all the cells at once (flatten and smooth at strength 0, raise at 18), the dig modes
// they take, and the dig brush's arguments it never reads.
constexpr int32_t kActionCellsFlatten = 75;
constexpr int32_t kActionCellsRaise = 76;
constexpr int32_t kActionCellsSmooth = 77;
constexpr float kRaiseStrength = 18.0f;  // 0x8212B3E0
constexpr uint32_t kDigModeRaise = 0;
constexpr uint32_t kDigModeLevel = 3;

}  // namespace

// cursorAreaApplyActionToCells(action, cell, count, kind, cells, bounds, surface, user) (name proposed): inside one lock
// of the surface's fin vertex buffer, a cell action brushed over the cells: 75 and 77 in one dig brush of strength 0,
// 76 in one of strength 18, any other action cell by cell (cursorAreaBrushAtPoint, with the kind and user). The
// bounds, grown by the cell size, are then clamped to the surface. The count arrives as a float.
void cursorAreaApplyActionToCells(int32_t action, float cell, float count, int32_t kind, const ml::mlVec* cells, const cursorAreaBounds_s* bounds, diggablesurface::diggablesurfaceInst_s* surface, uint32_t user) {
  const uint32_t buffer = surface->finIndex;
  diggablesurface::diggablesurfaceFinVertex_s* locked = surface->finLockedData[buffer];
  diggablesurface::diggableSurfaceLockVB(surface, buffer, &locked);
  surface->finLockedData[buffer] = locked;
  ml::mlVec low{bounds->minX, 0.0f, bounds->minZ};
  ml::mlVec high{bounds->maxX, 0.0f, bounds->maxZ};
  if (action == kActionCellsFlatten || action == kActionCellsRaise || action == kActionCellsSmooth) {
    const bool raise = action == kActionCellsRaise;
    const float strength = raise ? kRaiseStrength : 0.0f;
    // fctidz of the count; the brush takes its low word.
    const uint32_t cellCount = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(count)));
    diggablesurface::diggablesurfaceDigApplyAreaBrush(surface, cells, cellCount, strength, strength, raise ? kDigModeRaise : kDigModeLevel, &low, &high);
  } else {
    // The original counts in an integer it turns into a float each turn.
    for (uint32_t index = 0; static_cast<float>(index) < count; ++index) {
      cursorAreaBrushAtPoint(action, surface, &cells[index], kind, user, cell);
    }
  }
  cursorCameraClampRectToSurface(surface, bounds, fpu::ConvertToInt32TowardZero(static_cast<double>(cell)));
  diggablesurface::diggableSurfaceUnlockVB(surface, surface->finIndex);
}
DETIP_NATIVE(sub_822C13F0, cursorAreaApplyActionToCells);

}  // namespace detip::native::cursor
