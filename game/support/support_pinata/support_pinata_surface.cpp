// support_pinata_surface, native: the surface under a point for the gameplay code: the scene's diggable surface asked
// for its surface type, as the byte the A* nodes and the plants keep; the surface byte of a surface tag; and the
// snapping of a placed item (paving and the like) to the garden's grid of 16 unit cells: to a cell's centre, an edge or
// a corner.

#include <algorithm>
#include <cstdint>
#include <iterator>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

namespace {

// The class of the background a diggable surface hangs on (objDefId_e).
constexpr uint32_t kDefIdPinataBg = 23;

// The surface tag of each surface byte (the A* node's surface; 0x820D37B8): the null tag where a byte has none. Retail
// quirk: a byte past the table reads the guest's constant data after it; natively it reads as the null tag.
constexpr uint32_t kSurfaceTypes = 27;
constexpr int32_t kSurfaceTagOfType[kSurfaceTypes] = {1, 1, 1, 670, 665, 668, 667, 671, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 664, 669, 666, 672, 673, 674, 675, 676, 677};

// The surface byte of each surface tag counted from its class's start (0x820D37A4, 14 tags and the padding after
// them). Retail quirk: a tag outside the table reads the guest's data after it; natively it reads as surface 0.
constexpr uint32_t kSurfaceTagEntries = 20;
constexpr uint8_t kSurfaceOfTag[kSurfaceTagEntries] = {18, 4, 20, 6, 5, 19, 3, 7, 21, 22, 23, 24, 25, 26, 0, 0, 0, 0, 0, 0};

// The garden's grid: 16 unit cells.
constexpr float kCellsPerUnit = 0.0625f;  // 0x821611C8
constexpr float kCellSize = 16.0f;        // 0x8200843C
constexpr float kHalfCell = 8.0f;         // 0x82152408

// The scene's diggable surface: the garden's background (its scene's first background, of class pinatabg) and its
// surface; null when there is none.
const diggablesurface::diggablesurfaceInst_s* DiggableSurface(app::appScene_s* scene) {
  const garden::gardenMain_s* const garden = scene->game->garden;
  if (garden == nullptr) {
    return nullptr;
  }
  const avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background == nullptr || background->objectInstance.defId != kDefIdPinataBg) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The cell a coordinate falls in (fctiwz).
int32_t Cell(float units) {
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(units * kCellsPerUnit));
}

// A cell clamped to the grid's [0, count].
int32_t ClampCell(int32_t cell, int32_t count) {
  if (cell < 0) {
    return 0;
  }
  return std::min(cell, count);
}

}  // namespace

// supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(scene, pos, excludedType): the surface byte of the vertex
// nearest pos, the excluded surface byte left out (as its tag); 0 when the scene has no diggable surface.
uint32_t supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(app::appScene_s* scene, const ml::mlVec* pos, uint32_t excludedType) {
  const diggablesurface::diggablesurfaceInst_s* const surface = DiggableSurface(scene);
  if (surface == nullptr) {
    return 0;
  }
  const uint32_t type = excludedType & 0xFFu;
  const int32_t excluded = type < kSurfaceTypes ? kSurfaceTagOfType[type] : kTagNull;
  const uint32_t tag = diggablesurface::diggablesurfaceInstGetSurfaceTypeAtWorldPositionWithExclusions(surface, pos, static_cast<uint32_t>(excluded));
  return supportPinataSurfaceGetTypeFromTag(tag);
}
DETIP_NATIVE(sub_825A0290, supportPinataSurfaceGetDiggableSurfaceTypeAtPosition);

// supportPinataSurfaceSnapPosition(garden, pos): pos moved to the centre of its cell when that lies on the garden's
// grid (its width, from its half width out). Returns 1 when it did.
uint32_t supportPinataSurfaceSnapPosition(const garden::gardenMain_s* garden, ml::mlVec* pos) {
  const float offset = static_cast<float>(garden->gardenHalfWidth);
  const float x = pos->x + offset;
  pos->x = x;
  const float z = pos->z + offset;
  pos->z = z;
  const float width = static_cast<float>(garden->gardenWidth);
  const float extent = width * kCellsPerUnit;
  const int32_t count = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(extent));
  const int32_t cellX = Cell(x);
  const int32_t cellZ = Cell(z);
  uint32_t snapped = 0;
  if (cellX >= 0 && cellX < count && cellZ >= 0 && cellZ < count) {
    snapped = 1;
    pos->z = (static_cast<float>(cellZ) + 0.5f) * kCellSize;
    pos->x = (static_cast<float>(cellX) + 0.5f) * kCellSize;
  }
  pos->x -= offset;
  pos->z -= offset;
  return snapped;
}
DETIP_NATIVE(sub_8259FE20, supportPinataSurfaceSnapPosition);

// supportPinataSurfaceSnapEdgePosition(pos, edge, width, offset): pos moved onto the nearest cell edge of a grid
// `width` units wide: edges 1 and 3 run along z (x on a cell line, z at a cell's middle), 0 and 2 along x. Returns 0
// for an edge past 3, else 1.
uint32_t supportPinataSurfaceSnapEdgePosition(ml::mlVec* pos, uint32_t edge, float width, float offset) {
  const int32_t count = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(width * kCellsPerUnit));
  if (edge > 3) {
    return 0;
  }
  if (edge == 1 || edge == 3) {
    const float x = pos->x + offset;
    const float z = pos->z + offset;
    pos->x = x;
    pos->z = z;
    const int32_t cellZ = ClampCell(Cell(z), count);
    const int32_t cellX = ClampCell(Cell(x + kHalfCell), count);
    pos->x = static_cast<float>(cellX) * kCellSize - offset;
    pos->z = (static_cast<float>(cellZ) + 0.5f) * kCellSize - offset;
    return 1;
  }
  const float x = pos->x + offset;
  const float z = pos->z + offset;
  pos->x = x;
  pos->z = z;
  const int32_t cellX = ClampCell(Cell(x), count);
  const int32_t cellZ = ClampCell(Cell(z + kHalfCell), count);
  pos->z = static_cast<float>(cellZ) * kCellSize - offset;
  pos->x = (static_cast<float>(cellX) + 0.5f) * kCellSize - offset;
  return 1;
}
DETIP_NATIVE(sub_8259FF38, supportPinataSurfaceSnapEdgePosition);

// supportPinataSurfaceSnapToGridCorner(garden, pos): pos moved to the nearest cell corner on the grid of the garden's
// largest size (its max width, from its max half width out). Returns 1.
uint32_t supportPinataSurfaceSnapToGridCorner(const garden::gardenMain_s* garden, ml::mlVec* pos) {
  const float offset = static_cast<float>(garden->gardenMaxHalfWidth);
  const float x = pos->x + offset;
  pos->x = x;
  const float z = pos->z + offset;
  pos->z = z;
  const float width = static_cast<float>(garden->gardenMaxWidth);
  const float extent = width * kCellsPerUnit;
  const int32_t count = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(extent));
  const int32_t cellX = ClampCell(Cell(x), count);
  const int32_t cellZ = ClampCell(Cell(z), count);
  pos->x = static_cast<float>(cellX) * kCellSize - offset;
  pos->z = static_cast<float>(cellZ) * kCellSize - offset;
  return 1;
}
DETIP_NATIVE(sub_825A0190, supportPinataSurfaceSnapToGridCorner);

// supportPinataSurfaceGetTypeFromTag(tag): the surface byte of a surface tag, by its place in its tag class.
uint32_t supportPinataSurfaceGetTypeFromTag(uint32_t tag) {
  const int32_t type = supportPinataTagClassify(static_cast<int32_t>(tag));
  const uint32_t first = type == kTagClassNone ? 1u : static_cast<uint32_t>(supportPinataTagClassFirstTag(type));
  const uint32_t index = (tag - first - 1u) & 0xFFFFu;
  return index < kSurfaceTagEntries ? kSurfaceOfTag[index] : 0u;
}
DETIP_NATIVE(sub_825A0318, supportPinataSurfaceGetTypeFromTag);

// supportPinataSurfaceGetTagFromType(type): the surface tag of an A* surface type (SurfaceTypeToTagTable, 0x820D37B8;
// TagNull, 1, for a type with no surface tag and past the table). Inlined in the original.
int32_t supportPinataSurfaceGetTagFromType(uint32_t type) {
  constexpr int32_t kTagNull = 1;
  constexpr int32_t kTagOfSurface[] = {1, 1, 1, 670, 665, 668, 667, 671, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 664, 669, 666, 672, 673, 674, 675, 676, 677};
  return type < std::size(kTagOfSurface) ? kTagOfSurface[type] : kTagNull;
}

}  // namespace detip::native::support
