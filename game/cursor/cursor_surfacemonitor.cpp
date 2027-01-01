// cursor_surfacemonitor, native: what the cursor knows of the diggable surface under it (cursorSurfaceMonitor_s): set
// up on the scene's surface, grabbing again when the cursor moves to another vertex, whether a surface kind is
// targeted, the grab itself (a grid of the vertices round the cursor with their heights and surface kinds, and how
// much of each kind the cursor's reach covers), the fix up of a lone vertex's kind, and the ground height under a
// point read from the grid (stage 1 game/cursor/cursor_surfacemonitor.cpp).

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_movement.h"
#include "game/cursor/cursor_camera_pending.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_surfacemonitor.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"

namespace detip::native::cursor {

namespace {

namespace fpu = ml::fpu;
using diggablesurface::diggablesurfaceInst_s;

// The vertices a grab spans: the grid is this many vertices wide, in cells of the vertex step.
constexpr int32_t kGrabSpan = 40;

// The vertex step from the garden's largest width: a vertex every 1/128 of it.
constexpr float kStepScale = 0.0078125f;  // 0x82161130

// The diggable surface avatar's class.
constexpr int32_t kSurfaceAvatarClass = 23;

// The diggable surface: 129 by 129 vertices.
constexpr int32_t kVertices = 129;

// The surface kinds the grab spreads to neighbours that can take them: short grass (665, 666), grass (667), the last
// grass (677) and long grass (669).
constexpr uint32_t kSurfaceGrassShort = 665;
constexpr uint32_t kSurfaceGrass = 667;
constexpr uint32_t kSurfaceLongGrass = 669;
constexpr uint32_t kSurfaceGrassLast = 677;

constexpr float kLastVertex = std::bit_cast<float>(0x43000000u);     // 0x82161134, 128
constexpr float kReach = std::bit_cast<float>(0x41A00000u);          // 0x8215C718, 20: half the grab span in world units
constexpr float kEdgeWeight = std::bit_cast<float>(0x3E000000u);     // 0x821611F4, 0.125
constexpr float kLowestStart = std::bit_cast<float>(0x42240000u);    // 0x8216173C, 41
constexpr float kHighestStart = std::bit_cast<float>(0xC1F80000u);   // 0x82161740, -31
constexpr float kGrassLift = std::bit_cast<float>(0x3F400000u);      // 0x8212BF74, 0.75: the cursor rides above grass
constexpr float kLongGrassLift = std::bit_cast<float>(0x40400000u);  // 0x8212B3DC, 3
constexpr int32_t kLowMarkStart = -31;
constexpr int32_t kHighMarkStart = 41;

// The marker's inner ring (the first of its two wedge avatars), whose size is the reach when there is a marker.
constexpr uint32_t kMarkerInnerRing = 0;

// The scene's diggable surface: its diggable surface avatar's ground when that avatar is of the surface class, else
// null.
diggablesurfaceInst_s* SceneSurface(const app::appScene_s* scene) {
  avatar::avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(scene);
  if (background == nullptr || static_cast<int32_t>(background->objectInstance.defId) != kSurfaceAvatarClass) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// divw with the traps the compiler put round each division by the vertex step (twllei on a zero divisor, twlgei on
// INT_MIN / -1): either stops the program, as the guest's trap does.
int32_t DivideWord(int32_t value, int32_t divisor) {
  if (divisor == 0 || (value == INT_MIN && divisor == -1)) {
    std::abort();
  }
  return value / divisor;
}

// The absolute difference of two vertex coordinates, wrapping as the original's neg does.
int32_t Distance(int32_t a, int32_t b) {
  const int32_t difference = static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
  return difference < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(difference)) : difference;
}

// A vertex coordinate clamped to 0..128 with fsel, as a float, and turned back toward zero.
int32_t ClampVertex(int32_t value) {
  const float asFloat = static_cast<float>(value);
  const float clamped = std::min(std::max(0.0f, asFloat), kLastVertex);
  return fpu::ConvertToInt32TowardZero(clamped);
}

// The ground's own lift at a position: the garden's paving factor in the garden, else the sub garden's trap height
// (by the scene's app scene type, 29 when not found).
float GroundLift(garden::gardenMain_s* garden, const ml::mlVec* pos) {
  app::appScene_s* scene = garden->scene;
  if (support::supportSceneIsThisASubGardenScene(scene) == 0) {
    return garden::gardenPavingGetPavingFactorAtPos(garden, pos);
  }
  return traps::trapsManagerIsTrapHere(util::AppSceneType(scene), pos);
}

// How much a surface kind lifts the cursor: grass 0.75, long grass 3, else 0.
float KindLift(uint32_t kind) {
  if (kind == kSurfaceGrass) {
    return kGrassLift;
  }
  return kind == kSurfaceLongGrass ? kLongGrassLift : 0.0f;
}

// A bilinear blend of four corner values.
float Blend(float v00, float v01, float v10, float v11, float u, float v, float keepU, float keepV) {
  return v11 * v * u + v10 * keepV * u + v00 * keepV * keepU + v01 * keepU * v;
}

// The cell given kind and marked fixed up.
void FixUpCell(cursorSurfaceCell_s* cell, uint32_t kind) {
  cell->kind = kind;
  cell->fixedUp = 1;
}

// cursorSurfaceMonitor_meGetCanWeFixUpSurfaceAtIndex, as the grab asks it.
bool CanFixUp(cursorSurfaceMonitor_s* monitor, uint32_t kind, int32_t x, int32_t z) {
  return cursorSurfaceMonitor_meGetCanWeFixUpSurfaceAtIndex(monitor, static_cast<int32_t>(kind), x, z) != 0;
}

// A grabbed cell's kind read from the surface and, for grass and long grass, spread to the neighbours that can take
// it: long grass back a row and back a column, both forward a row, grass on to the diagonal when it had a forward row,
// and both forward a column.
void SpreadKind(cursorSurfaceMonitor_s* monitor, cursorSurfaceCell_s* cell, int32_t row, int32_t column, int32_t vx, int32_t vz) {
  const uint32_t kind = diggablesurface::diggablesurfaceInstGetSurfaceTypeAtVertex(monitor->surface, vx, vz);
  cell->kind = kind;
  const bool grass = kind == kSurfaceGrassShort || kind == kSurfaceGrassShort + 1 || kind == kSurfaceGrass || kind == kSurfaceGrassLast;
  const bool longGrass = kind == kSurfaceLongGrass;
  if (!grass && !longGrass) {
    return;
  }
  if (longGrass && row > 0 && vx > monitor->lowX) {
    if (CanFixUp(monitor, kind, vx - 1, vz)) {
      FixUpCell(cell - monitor->width, kind);
    }
  }
  const int32_t below = monitor->width;
  if (row < below - 1 && vx < monitor->highX) {
    const uint32_t own = longGrass ? cell->kind : kind;
    if (CanFixUp(monitor, own, vx + 1, vz)) {
      FixUpCell(cell + below, own);
    }
    // Grass goes on to the diagonal neighbour only when it had a forward row: the original's grass case (0x822E4CE8)
    // jumps past both checks to the shared end (0x822E4E7C) otherwise, so its x is always vx + 1.
    if (grass) {
      const int32_t diagonal = monitor->width;
      if (column < diagonal - 1 && vz < monitor->highZ) {
        const uint32_t ownDiagonal = cell->kind;
        if (CanFixUp(monitor, ownDiagonal, vx + 1, vz + 1)) {
          FixUpCell(cell + diagonal + 1, ownDiagonal);
        }
      }
    }
  }
  if (longGrass && column > 0 && vz > monitor->lowZ) {
    const uint32_t own = cell->kind;
    if (CanFixUp(monitor, own, vx, vz - 1)) {
      FixUpCell(cell - 1, own);
    }
  }
  if (column < monitor->width - 1 && vz < monitor->highZ) {
    const uint32_t own = cell->kind;
    if (CanFixUp(monitor, own, vx, vz + 1)) {
      FixUpCell(cell + 1, own);
    }
  }
}

// A grabbed cell in reach counted to its kind: a whole one inside, a share at the reach's edge (an eighth of the two
// shares that stay within the reach), and its height against the kind's highest and lowest.
void CountCell(cursorSurfaceMonitor_s* monitor, const cursorSurfaceCell_s* cell) {
  cursorSurfaceKinds_s* kinds = &monitor->kinds;
  const float reach = kinds->reach;
  const float distanceX = std::fabs(cell->pos.x - monitor->pos.x);
  const float distanceZ = std::fabs(cell->pos.z - monitor->pos.z);
  if (distanceX > reach || distanceZ > reach) {
    return;
  }
  // The kind's index in its tag class; the original indexes past the 14 kinds for a tag outside them.
  const uint32_t kindIndex = support::supportPinataTagClassifyGetOffsetFromStartOfClass(static_cast<int32_t>(cell->kind)) & 0xFFFFu;
  cursorSurfaceKind_s* entry = &kinds->kinds[kindIndex];
  const float amount = entry->amount;
  if (amount == 0.0f) {
    entry->highest = kHighestStart;
    entry->lowest = kLowestStart;
  }
  const float stepF = static_cast<float>(monitor->step);
  const float inner = kinds->reach - stepF;
  if (distanceX > inner || distanceZ > inner) {
    const float outerReach = kinds->reach;
    const float shareX = (outerReach - distanceX) / stepF;
    const float shareZ = (outerReach - distanceZ) / stepF;
    const float x = std::min(1.0f, shareX);
    const float z = std::min(1.0f, shareZ);
    const float weight = (z + x) * kEdgeWeight;
    entry->amount = amount + weight;
    kinds->total += weight;
  } else {
    entry->amount = amount + 1.0f;
    kinds->total += 1.0f;
  }
  const float height = cell->pos.y;
  entry->highest = std::max(entry->highest, height);
  entry->lowest = std::min(entry->lowest, cell->pos.y);
}

}  // namespace

// cursorSurfaceMonitorInit(holder, cursor, scene): a monitor made for the scene's diggable surface (none without one):
// its grab grid sized by the garden's vertex step, and a first grab at the cursor's position.
void cursorSurfaceMonitorInit(Ptr<cursorSurfaceMonitor_s>* holder, cursorInst_s* cursor, app::appScene_s* scene) {
  garden::gardenMain_s* garden = scene->game->garden;
  diggablesurfaceInst_s* surface = SceneSurface(garden->scene);
  if (surface == nullptr) {
    *holder = nullptr;
    return;
  }
  auto* monitor = static_cast<cursorSurfaceMonitor_s*>(gl::glMemAlloc(sizeof(cursorSurfaceMonitor_s)));
  monitor->changed = 0;
  monitor->changedCallback = nullptr;
  monitor->changedData = nullptr;
  monitor->cursor = cursor;
  monitor->surface = surface;
  const float scaled = static_cast<float>(garden->gardenMaxWidth) * kStepScale;
  const int32_t step = fpu::ConvertToInt32TowardZero(scaled);
  const int32_t width = DivideWord(kGrabSpan, step);
  monitor->width = width;
  monitor->step = step;
  const uint32_t cells = static_cast<uint32_t>(width) * static_cast<uint32_t>(width);
  monitor->grid = static_cast<cursorSurfaceCell_s*>(gl::glMemAlloc(cells * static_cast<uint32_t>(sizeof(cursorSurfaceCell_s))));
  cursorSurfaceMonitor_meDoFullGrabAtPos(monitor, &monitor->cursor->position);
  *holder = monitor;
}
DETIP_NATIVE(sub_822E4630, cursorSurfaceMonitorInit);

// cursorSurfaceMonitorNotifyPosChange(monitor, pos, force): a new grab at pos when forced or when pos is on another
// vertex than the last grab.
void cursorSurfaceMonitorNotifyPosChange(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, uint32_t a) {
  if (a == 0) {
    const int32_t x = fpu::ConvertToInt32TowardZero(pos->x);
    const int32_t z = fpu::ConvertToInt32TowardZero(pos->z);
    // The conversions are where the original stores them; the clamp writes the vertex over them.
    int32_t vertexX = x;
    int32_t vertexZ = z;
    diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(monitor->surface, x, z, &vertexX, &vertexZ);
    if (!(Distance(vertexX, monitor->vertexX) > 0) && !(Distance(vertexZ, monitor->vertexZ) > 0)) {
      return;
    }
  }
  cursorSurfaceMonitor_meDoFullGrabAtPos(monitor, pos);
}
DETIP_NATIVE(sub_822E4730, cursorSurfaceMonitorNotifyPosChange);

// cursorSurfaceMonitorSurfaceTargeted(monitor, surface): whether the surface kind of the tag (its index in its tag
// class, which the original inlines) is targeted, its amount above zero. The original reads past the 14 kinds for a
// tag outside them.
int32_t cursorSurfaceMonitorSurfaceTargeted(cursorSurfaceMonitor_s* monitor, uint32_t surface) {
  const uint32_t kind = support::supportPinataTagClassifyGetOffsetFromStartOfClass(static_cast<int32_t>(surface));
  return monitor->kinds.kinds[kind].amount > 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_822E47E0, cursorSurfaceMonitorSurfaceTargeted);

// cursorSurfaceMonitor_meGetCanWeFixUpSurfaceAtIndex(monitor, kind, x, z): whether the vertex (x, z), whose own kind
// is not long grass, could be fixed up to kind: when one of its eight neighbours on the surface already has it.
uint32_t cursorSurfaceMonitor_meGetCanWeFixUpSurfaceAtIndex(cursorSurfaceMonitor_s* monitor, int32_t kind, int32_t x, int32_t z) {
  const diggablesurfaceInst_s* surface = monitor->surface;
  const int32_t own = static_cast<int32_t>(diggablesurface::diggablesurfaceInstGetSurfaceTypeAtVertex(surface, x, z));
  if (kind == own) {
    return 0;
  }
  if (own == static_cast<int32_t>(kSurfaceLongGrass) && kind != static_cast<int32_t>(kSurfaceLongGrass)) {
    return 0;
  }
  constexpr int32_t kNeighbours[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
  int32_t matches = 0;
  for (const auto& offset : kNeighbours) {
    const int32_t nx = x + offset[0];
    const int32_t nz = z + offset[1];
    if (nx < 0 || nx >= kVertices || nz < 0 || nz >= kVertices) {
      continue;
    }
    if (static_cast<int32_t>(diggablesurface::diggablesurfaceInstGetSurfaceTypeAtVertex(surface, nx, nz)) == kind) {
      ++matches;
    }
  }
  return matches > 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822E5100, cursorSurfaceMonitor_meGetCanWeFixUpSurfaceAtIndex);

// cursorSurfaceMonitorGetHeightAtPos(monitor, pos, height): the ground height at pos: inside the grab grid the cells'
// heights blended between the four round it (and in height, when asked, their kinds' lifts blended the same way); off
// the grid the surface's own height plus the ground's lift, and the kind's lift at pos.
float cursorSurfaceMonitorGetHeightAtPos(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, float* height) {
  const cursorSurfaceCell_s* grid = monitor->grid;
  const float px = pos->x;
  bool inside = false;
  if (!(grid->pos.x > px)) {
    const int32_t width = monitor->width;
    const cursorSurfaceCell_s* last = grid + static_cast<uint32_t>(width * width) - 1;
    if (!(grid->pos.z > pos->z) && last->pos.x > px) {
      inside = last->pos.z > pos->z;
    }
  }
  if (!inside) {
    diggablesurfaceInst_s* surface = monitor->surface;
    garden::gardenMain_s* garden = surface->garden;
    const float surfaceHeight = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, pos);
    const float groundLift = GroundLift(garden, pos);
    const float total = cheats::cheatsCursorGroundHeight(monitor, pos, groundLift + surfaceHeight);  // native only: the cheat No Clip (game/cheats)
    if (height == nullptr) {
      return total;
    }
    const uint32_t kind = diggablesurface::diggablesurfaceInstGetSurfaceTypeAtWorldPosition(monitor->surface, pos);
    *height = KindLift(kind);
    return total;
  }
  grid = monitor->grid;
  const float pz = pos->z;
  const int32_t step = monitor->step;
  const int32_t columns = monitor->width;
  const float fromX = px - grid->pos.x;
  const float fromZ = pz - grid->pos.z;
  const float stepF = static_cast<float>(step);
  const int32_t vx = fpu::ConvertToInt32TowardZero(fromX);
  const int32_t vz = fpu::ConvertToInt32TowardZero(fromZ);
  const int32_t column = DivideWord(vz, step);
  const int32_t row = DivideWord(vx, step);
  const cursorSurfaceCell_s* cell = grid + (columns * row + column);
  const cursorSurfaceCell_s* next = grid + ((row + 1) * columns + column);
  const float u = (px - cell->pos.x) / stepF;
  const float v = (pz - cell->pos.z) / stepF;
  const float keepU = 1.0f - u;
  const float keepV = 1.0f - v;
  const float blended = Blend(cell[0].pos.y, cell[1].pos.y, next[0].pos.y, next[1].pos.y, u, v, keepU, keepV);
  if (height != nullptr) {
    *height = Blend(KindLift(cell[0].kind), KindLift(cell[1].kind), KindLift(next[0].kind), KindLift(next[1].kind), u, v, keepU, keepV);
  }
  return blended;
}
DETIP_NATIVE(sub_822E5338, cursorSurfaceMonitorGetHeightAtPos);

// cursorSurfaceMonitor_meDoFullGrabAtPos(monitor, pos): the grab redone round pos (or the last position): the vertex
// under it, the grabbed range 20 world units round it, the kinds block cleared (keeping the kind covered most) and its
// reach set (the marker's inner ring's size when there is a marker), and the grid filled: each cell's position, height
// with the ground's lift, and kind, grass kinds spreading to neighbours that can be fixed up; each cell in reach adds
// to its kind's amount and heights. The kind covered most is picked, the callback told when it changed. While the grid
// fills, the grabbed vertex is held one on in x and z (clamped), as the original keeps it.
void cursorSurfaceMonitor_meDoFullGrabAtPos(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos) {
  cursorSurfaceKinds_s* kinds = &monitor->kinds;
  diggablesurfaceInst_s* surface = monitor->surface;
  garden::gardenMain_s* garden = surface->garden;
  if (pos != nullptr) {
    monitor->pos = *pos;
  }
  const int32_t x0 = fpu::ConvertToInt32TowardZero(monitor->pos.x);
  const int32_t z0 = fpu::ConvertToInt32TowardZero(monitor->pos.z);
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(monitor->surface, x0, z0, &monitor->vertexX, &monitor->vertexZ);
  const int32_t nextX = monitor->vertexX + 1;
  const int32_t nextZ = monitor->vertexZ + 1;
  monitor->vertexX = nextX;
  monitor->vertexZ = nextZ;
  monitor->vertexX = ClampVertex(nextX);
  monitor->vertexZ = ClampVertex(monitor->vertexZ);
  const float highX = monitor->pos.x + kReach;
  const float highZ = monitor->pos.z + kReach;
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(monitor->surface, fpu::ConvertToInt32TowardZero(highX), fpu::ConvertToInt32TowardZero(highZ), &monitor->highX, &monitor->highZ);
  ml::mlVec corner{};
  const float lowX = monitor->pos.x - kReach;
  const float lowZ = monitor->pos.z - kReach;
  corner = {lowX, monitor->pos.y, lowZ};
  diggablesurface::diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(monitor->surface, fpu::ConvertToInt32TowardZero(lowX), fpu::ConvertToInt32TowardZero(lowZ), &monitor->lowX, &monitor->lowZ);
  diggablesurface::diggablesurfaceInstGetWorldPositionFromVertexCoords(monitor->surface, monitor->vertexX, monitor->vertexZ, &corner);
  const int32_t keptMost = kinds->most;
  const float originX = corner.x - kReach;
  const float originZ = corner.z - kReach;
  gl::glMemClear1(kinds, 0, sizeof(cursorSurfaceKinds_s));
  kinds->most = keptMost;
  kinds->reach = static_cast<float>(monitor->step);
  const cursorMarker_s* marker = monitor->cursor->marker;
  if (marker != nullptr) {
    kinds->reach = entity::CursorAvatarOf(cursorMarkerGetWedge(marker, kMarkerInnerRing))->size.target;
  }
  // The original stores single zero bytes, halves or words for a grid of 1, 2 or 4 bytes; a grid of 24 byte cells is
  // never one of those.
  const int32_t cells = monitor->width;
  gl::glMemClear1(monitor->grid, 0, static_cast<uint32_t>(cells * cells) * static_cast<uint32_t>(sizeof(cursorSurfaceCell_s)));
  int32_t vx = monitor->vertexX - DivideWord(monitor->width, 2);
  for (int32_t row = 0; row < monitor->width; ++row, ++vx) {
    int32_t vz = monitor->vertexZ - DivideWord(monitor->width, 2);
    for (int32_t column = 0; column < monitor->width; ++column, ++vz) {
      cursorSurfaceCell_s* cell = monitor->grid + (row * monitor->width + column);
      cell->pos.x = static_cast<float>(monitor->step * row) + originX;
      cell->pos.z = static_cast<float>(monitor->step * column) + originZ;
      if (monitor->lowX > vx || vx > monitor->highX || monitor->lowZ > vz || vz > monitor->highZ) {
        cell->outside = 1;
        continue;
      }
      const float vertexHeight = surface->field.heightField[vx * kVertices + vz];
      cell->pos.y = vertexHeight;
      const float ground = GroundLift(garden, &cell->pos);
      cell->pos.y = ground + vertexHeight;
      if (cell->fixedUp == 0) {
        SpreadKind(monitor, cell, row, column, vx, vz);
      }
      CountCell(monitor, cell);
    }
  }
  int32_t most = 0;
  int32_t lowMark = kLowMarkStart;
  int32_t highMark = kHighMarkStart;
  for (int32_t kind = 0; kind < kCursorSurfaceKinds; ++kind) {
    const cursorSurfaceKind_s& entry = kinds->kinds[kind];
    if (kinds->kinds[most].amount < entry.amount) {
      most = kind;
    }
    if (static_cast<float>(lowMark) < entry.highest) {
      lowMark = kind;
    }
    if (static_cast<float>(highMark) > entry.lowest) {
      highMark = kind;
    }
  }
  if (kinds->most != most && monitor->changedCallback != nullptr) {
    monitor->changedCallback(most + kCursorSurfaceTagFirst, monitor->changedData.get());
  }
  kinds->highMark = highMark;
  kinds->lowMark = lowMark;
  kinds->most = most;
  monitor->changed = 0;
  --monitor->vertexZ;
  --monitor->vertexX;
}
DETIP_NATIVE(sub_822E4868, cursorSurfaceMonitor_meDoFullGrabAtPos);

// cursorSurfaceMonitorSetChangedCallback(monitor, callback, data): the kind covered most changed callback and its data
// set (+252, +256), as the spade writes them inline.
void cursorSurfaceMonitorSetChangedCallback(cursorSurfaceMonitor_s* monitor, cursorSurfaceMonitorChangedFunc callback, void* data) {
  monitor->changedCallback = callback;
  monitor->changedData = data;
}

// cursorSurfaceMonitorGetKindMost(monitor): the kind the reach covers most (+208), as the spade reads it inline.
int32_t cursorSurfaceMonitorGetKindMost(const cursorSurfaceMonitor_s* monitor) {
  return monitor->kinds.most;
}

}  // namespace detip::native::cursor
