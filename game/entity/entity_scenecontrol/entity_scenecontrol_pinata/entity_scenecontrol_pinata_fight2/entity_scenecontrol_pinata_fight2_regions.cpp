// entity_scenecontrol_pinata_fight2_regions, native: two pieces entityScenecontrolPinataFight2LogicMoveBackToFightPosition
// inlines, kept apart because they read the scene's regions and an avatar's path object, whose types header
// (scene_region_types.h) clashes with the actor's pending headers the logic file includes. Native only and unmarked:
// the original reads the fields in place.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/scene/scene_region_types.h"

namespace detip::native::app {

scene::sceneRegionWorkspace_s* appSceneGetRegions(appScene_s* scene);  // +0xB08 (scene_access.h)

}  // namespace detip::native::app

namespace detip::native::entity::scenecontrol {

// The first region with the id in the scene's region list (blocks of sceneRegion_s), null when there is none.
const scene::sceneRegion_s* FightSceneRegionOfId(app::appScene_s* scene, uint32_t regionId) {
  const ds::dsList2_s& regions = app::appSceneGetRegions(scene)->regionList;
  for (const uint8_t* entry = regions.base; entry < regions.top.get(); entry += sizeof(scene::sceneRegion_s)) {
    const auto* const region = reinterpret_cast<const scene::sceneRegion_s*>(entry);
    if (region->regionId == regionId) {
      return region;
    }
  }
  return nullptr;
}

// The surfaces an avatar's path search may cross (its path object's A* instance's surface table).
const astar::aStarSurfaceTable_s* FightAvatarPathSurfaces(const avatar::avatarInst_s* avatar) {
  return &avatar->_pathObject.pathObject->aStarInstance->surfaces;
}

}  // namespace detip::native::entity::scenecontrol
