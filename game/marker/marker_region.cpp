// marker_region, native: the region markers of a level, made into the scene's regions when the level is set up: a
// sphere region and a box region.

#include "game/marker/marker.h"
#include "game/marker/marker_pending.h"
#include "game/obj/obj.h"
#include "core/native.h"

namespace detip::native::marker {

// markerRegionExecute(marker, scene): a sphere region of the marker's region id, flags, unique id, camera settings and
// tag (by its name) at its position, with its radius and the radius squared kept beside it. Always 0.
int32_t markerRegionExecute(const marker_Region_Structure_s* marker, app::appScene_s* scene) {
  const int32_t tag = static_cast<int32_t>(obj::objTagGetFromName(marker->tag));
  const float radius = marker->radius;
  scene::sceneRegion_s* region = scene::meMakeRegion(app::appSceneGetRegions(scene), scene::kSceneRegionTypeCircle, marker->regionId, marker->flags, marker->common.uniqueId, marker->cameraMode, marker->distance, marker->pivot, marker->alert, tag);
  region->circle.position = marker->common.pos;
  region->circle.radius = radius;
  region->circle.radSqr = radius * radius;
  return 0;
}
DETIP_NATIVE(sub_82241950, markerRegionExecute);

// markerRegionBoxExecute(marker, scene): a box region of the marker's region id, flags, unique id, camera settings and
// tag (by its name) centred on its position, with its three half sizes and its yaw. Always 0.
int32_t markerRegionBoxExecute(const marker_RegionBox_Structure_s* marker, app::appScene_s* scene) {
  const int32_t tag = static_cast<int32_t>(obj::objTagGetFromName(marker->tag));
  scene::sceneRegionInsertRegionBox(app::appSceneGetRegions(scene), marker->regionId, marker->flags, marker->common.uniqueId, &marker->common.pos, marker->radiusX, marker->radiusY, marker->radiusZ, marker->common.pyr.y, marker->cameraMode, marker->distance, marker->pivot, marker->alert, tag);
  return 0;
}
DETIP_NATIVE(sub_822419F8, markerRegionBoxExecute);

}  // namespace detip::native::marker
