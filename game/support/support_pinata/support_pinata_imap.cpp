// support_pinata_imap, native: influence map cells and the A* waypoints inside them.

#include <cstdint>

#include "core/native.h"
#include "game/imap/imap.h"
#include "game/imap/imap_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::support {

// supportPinataIMapCellGetUnoccupiedAStarWp(imap, cell, outWp, regionId, radius, surfaceTable, scene): an unoccupied A*
// position inside the cell's box (and the garden scene's region regionId, when there is one), adjusted for the radius
// and written to outWp. Returns the node found, 0 for none.
int32_t supportPinataIMapCellGetUnoccupiedAStarWp(const imap::imapInst_s* imap, const imap::imapCoord_s* cell, ml::mlVec* outWp, uint32_t regionId, float radius, const astar::aStarSurfaceTable_s* surfaceTable, app::appScene_s* scene) {
  ml::mlVec min;
  ml::mlVec max;
  imap::imapDataCellGetMinMaxWp(imap->data, &min, &max, cell);
  const ds::dsList2_s& regions = garden::gardenMainGetScene(garden::gardenMainGetGarden())->region.regionList;
  const scene::sceneRegion_s* region = nullptr;
  const uint8_t* const end = regions.top;
  for (const uint8_t* entry = regions.base; entry < end; entry += regions.blockSize) {
    const auto* const candidate = reinterpret_cast<const scene::sceneRegion_s*>(entry);
    if (candidate->regionId == regionId) {
      region = candidate;
      break;
    }
  }
  const int32_t node = scene::sceneAStarGetUnoccupiedPositionWithinXZBoxSource(&scene->aStar, nullptr, &min, &max, region, nullptr, outWp, 0u, 0u, radius, surfaceTable);
  if (node != 0) {
    supportPinataAStarNodeAdjustWp(outWp, outWp, 0u, scene, radius);
  }
  return node;
}
DETIP_NATIVE(sub_8257E420, supportPinataIMapCellGetUnoccupiedAStarWp);

}  // namespace detip::native::support
