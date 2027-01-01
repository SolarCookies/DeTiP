// scene_pinata_imap, native: the pinata garden's influence map of passability: the cells whose passability changed are
// logged (a ring around a point, or a box), and each tick they are reset to fully passable with the actors' astar
// registrations redone. A cell keeps eight passability values, one per influence.

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "game/ds/ds_list.h"
#include "game/imap/imap.h"
#include "game/imap/imap_types.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_astar_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/profile.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

using imap::imapCoord_s;
using imap::imapData_s;
constexpr float kFullyPassable = 1.0f;  // what a logged cell's values are reset to

// The map data of the workspace.
const imapData_s* MapData(const scenePinataIMapWorkspace_s* imap) {
  return imap->inst->data;
}

// The box from min to max kept one unit inside the map's bounds across, its heights as they are.
void ClampedBox(const imapData_s* data, const ml::mlVec& min, const ml::mlVec& max, ml::mlVec* low, ml::mlVec* high) {
  const float boundMinX = data->minWp.x + 1.0f;
  const float boundMinZ = data->minWp.z + 1.0f;
  const float boundMaxX = data->maxWp.x - 1.0f;
  const float boundMaxZ = data->maxWp.z - 1.0f;
  *low = {std::min(std::max(boundMinX, min.x), boundMaxX), min.y, std::min(std::max(boundMinZ, min.z), boundMaxZ)};
  *high = {std::min(std::max(boundMinX, max.x), boundMaxX), max.y, std::min(std::max(boundMinZ, max.z), boundMaxZ)};
}

// The cells from `from` to `to` (x then z, both inclusive, unsigned) given to `visit` in turn, x outer. The last cell's
// coordinates are read before the first visit.
template <typename Visit>
void ForEachCell(const imapCoord_s& from, const imapCoord_s& to, Visit visit) {
  const uint32_t lastX = to.x;
  imapCoord_s cell{from.x, 0};
  if (cell.x > lastX) {
    return;
  }
  const uint32_t firstZ = from.z;
  const uint32_t lastZ = to.z;
  do {
    cell.z = firstZ;
    while (cell.z <= lastZ) {
      visit(cell);
      ++cell.z;
    }
    ++cell.x;
  } while (cell.x <= lastX);
}

#if DETIP_NATIVE_POINTER_BITS == 32
// The scene's actor list the tick walks (+1652, obj.actorListSentinel.nextPtr).
static_assert(offsetof(app::appScene_s, obj) + offsetof(sceneObjWorkspace_s, actorListSentinel) + offsetof(ds::dsLinkedListNode_s, nextPtr) == 1652);
#endif

}  // namespace

// meAddCellToDirtyList(imap, cell): the cell added to the dirty list unless it is already there. The add is a tail
// call in the original.
void meAddCellToDirtyList(scenePinataIMapWorkspace_s* imap, const imapCoord_s* cell) {
  const ds::dsList_s* const list = imap->dirtyList;
  const uint8_t* const end = list->top.get();
  for (const uint8_t* entry = list->base.get(); entry < end; entry += list->blockSize) {
    const imapCoord_s* const coord = reinterpret_cast<const imapCoord_s*>(entry);
    if (coord->x == cell->x && coord->z == cell->z) {
      return;
    }
  }
  ds::dsListInsertAndSetBlock(&imap->dirtyList, cell);
}
DETIP_NATIVE(sub_82541918, meAddCellToDirtyList);

// scenePinataIMapWorkspace_Serialise(stream, imap): its map's and its search's pointers. Returns 1.
int32_t scenePinataIMapWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataIMapWorkspace_s* imap) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataIMapWorkspace_s));
  RWPointer(stream, &imap->inst, "imap");
  RWPointer(stream, &imap->search, "astar");
  return 1;
}
DETIP_NATIVE(sub_82541968, scenePinataIMapWorkspace_Serialise);

// scenePinataIMapTick(imap): when cells were logged dirty, every actor of the scene is taken off the astar graph, each
// dirty cell's eight passability values are reset to 1, the actors are made to affect the graph again, and the dirty
// list is emptied.
void scenePinataIMapTick(scenePinataIMapWorkspace_s* imap) {
  DETIP_ZONE("scenePinataIMapTick");
  if (imap == nullptr || imap->inst == nullptr) {
    return;
  }
  const imapData_s* const data = MapData(imap);
  const uint32_t count = imap->dirtyList->listSize;
  if (count != 0) {
    ds::dsLinkedListNode_s* node = imap->scene->obj.actorListSentinel.nextPtr;
    while (node != nullptr) {
      ds::dsLinkedListNode_s* const next = node->nextPtr;
      actor::actorInstAStarUnregister(avatar::avatarInstFromSceneListNode(node));
      node = next;
    }
  }
  if (count != 0) {
    for (uint32_t i = 0; i < count; ++i) {
      const ds::dsList_s* const list = imap->dirtyList;
      const imapCoord_s* const entry = reinterpret_cast<const imapCoord_s*>(list->base.get() + static_cast<std::ptrdiff_t>(list->blockSize) * static_cast<std::ptrdiff_t>(i));
      const uint32_t cell = entry->z * data->depth + entry->x;
      for (uint32_t k = 0; k < kPinataIMapPassabilityValues; ++k) {
        imap::imapDataCellSetInfluenceValue(data, k, cell, kFullyPassable);
        imap::imapDataCellSetInfluenceValue(data, k + kPinataIMapPassabilityValues, cell, kFullyPassable);
      }
    }
    support::supportPinataAStarAllActorsAffectAStar(imap->scene, 1);
  }
  ds::dsList_s* const list = imap->dirtyList;
  list->listSize = 0;
  list->top = list->base;
}
DETIP_NATIVE(sub_825411E8, scenePinataIMapTick);

// scenePinataIMapLogPassibilityDirtyDonut(imap, pos, innerRadius, radius): the cells of the ring around pos logged
// dirty: each cell inside the box around the ring (kept one unit inside the map) with one of four of its corners
// between the two radii. A zero radius logs only the cell at pos, when it is on the map.
void scenePinataIMapLogPassibilityDirtyDonut(scenePinataIMapWorkspace_s* imap, const ml::mlVec* pos, float innerRadius, float radius) {
  if (imap->inst == nullptr) {
    return;
  }
  if (radius == 0.0f) {
    imapCoord_s cell{};
    if (imap::imapDataCellGetIMapCoordsFromWp(MapData(imap), pos, &cell) != 0) {
      meAddCellToDirtyList(imap, &cell);
    }
    return;
  }
  const imapData_s* const data = MapData(imap);
  const float outer2 = radius * radius;
  const float inner2 = innerRadius * innerRadius;
  const ml::mlVec reach{radius, 0.0f, radius};
  ml::mlVec low;
  ml::mlVec high;
  ClampedBox(data, *pos - reach, *pos + reach, &low, &high);
  imapCoord_s fromCell{};
  imapCoord_s toCell{};
  imap::imapDataCellGetIMapCoordsFromWp(data, &low, &fromCell);
  imap::imapDataCellGetIMapCoordsFromWp(data, &high, &toCell);
  const auto inRing = [&](const ml::mlVec& corner) {
    const float distance2 = DistanceSq(corner, *pos);
    return !(inner2 > distance2) && !(outer2 < distance2);
  };
  ForEachCell(fromCell, toCell, [&](const imapCoord_s& cell) {
    ml::mlVec min{};
    ml::mlVec max{};
    imap::imapDataCellGetMinMaxWp(data, &min, &max, &cell);
    if (inRing(min) || inRing({min.x, min.y, max.z}) || inRing(max) || inRing({max.x, min.y, min.z})) {
      meAddCellToDirtyList(imap, &cell);
    }
  });
}
DETIP_NATIVE(sub_825413E0, scenePinataIMapLogPassibilityDirtyDonut);

// scenePinataIMapLogPassibilityDirtyXZBox(imap, min, max): every cell of the box from min to max (kept one unit inside
// the map) logged dirty, the dirty list's add inlined.
void scenePinataIMapLogPassibilityDirtyXZBox(scenePinataIMapWorkspace_s* imap, const ml::mlVec* min, const ml::mlVec* max) {
  if (imap->inst == nullptr) {
    return;
  }
  const imapData_s* const data = MapData(imap);
  ml::mlVec low;
  ml::mlVec high;
  ClampedBox(data, *min, *max, &low, &high);
  imapCoord_s fromCell{};
  imapCoord_s toCell{};
  imap::imapDataCellGetIMapCoordsFromWp(data, &low, &fromCell);
  imap::imapDataCellGetIMapCoordsFromWp(data, &high, &toCell);
  ForEachCell(fromCell, toCell, [&](const imapCoord_s& cell) { meAddCellToDirtyList(imap, &cell); });
}
DETIP_NATIVE(sub_82541658, scenePinataIMapLogPassibilityDirtyXZBox);

// scenePinataIMapGetCellPassability(imap, cell, entry, crossing): the cell's eight passability values, influences 0
// to 3 into entry and 4 to 7 into crossing (0 where the cell has none).
void scenePinataIMapGetCellPassability(scenePinataIMapWorkspace_s* imap, uint32_t cell, float* entry, float* crossing) {
  const imapData_s* const data = MapData(imap);
  for (uint32_t k = 0; k < kPinataIMapPassabilityValues; ++k) {
    entry[k] = imap::imapDataCellGetInfluenceValue(data, k, cell);
    crossing[k] = imap::imapDataCellGetInfluenceValue(data, k + kPinataIMapPassabilityValues, cell);
  }
}
DETIP_NATIVE(sub_825417E8, scenePinataIMapGetCellPassability);

}  // namespace detip::native::scene
