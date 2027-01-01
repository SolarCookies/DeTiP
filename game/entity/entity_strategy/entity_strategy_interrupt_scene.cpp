// entity strategy, native: the scene's parts the interrupt part's files read, in a file of their own because the
// scene's type headers cannot be included beside actor_support.h yet (entity_strategy_interrupt_scene.h says why).
// Native only: each stands for a field read or a loop the original inlines.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_interrupt_scene.h"
#include "game/generator2/generator2_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "game/table/table_types.h"

namespace detip::native::entity::strategy {

namespace {

scene::sceneMainPinataWorkspace_s* Pinata(app::appScene_s* scene) {
  return scene->game;
}

}  // namespace

uint8_t* entityScenePinataLoadBalanceCounter(app::appScene_s* scene, uint32_t context) {
  return &Pinata(scene)->flags[context];
}

ds::dsHandleWorkspace_s* entityScenePinataTargetHandles(app::appScene_s* scene) {
  return Pinata(scene)->targets.handleWorkspace;
}

scene::scenePinataFoodSourceWorkspace_s* entityScenePinataFoodSources(app::appScene_s* scene) {
  return &Pinata(scene)->foodSource;
}

garden::gardenMain_s* entityScenePinataGarden(app::appScene_s* scene) {
  return Pinata(scene)->garden;
}

generator2::generator2Generator_s* entityScenePinataGenerator(app::appScene_s* scene) {
  return Pinata(scene)->generator;
}

const table::tableJointEffects_s* entityScenePinataJointEffects(app::appScene_s* scene) {
  return &Pinata(scene)->tables.jointEffects;
}

const table::tableInterruptMethodHandlers_s* entityScenePinataInterruptMethods(app::appScene_s* scene) {
  return Pinata(scene)->tables.interruptMethods;
}

uint32_t entityScenePinataHasControllers(app::appScene_s* scene) {
  return Pinata(scene)->controllers != nullptr ? 1u : 0u;
}

scene::sceneRegionWorkspace_s* entitySceneGetRegions(app::appScene_s* scene) {
  return &scene->region;
}

// The first region of the scene's list with the id, as the strategies' loops over the region list find it.
const scene::sceneRegion_s* entitySceneFindRegion(app::appScene_s* scene, uint32_t regionId) {
  const ds::dsList2_s& regions = scene->region.regionList;
  const auto* end = reinterpret_cast<const scene::sceneRegion_s*>(static_cast<const uint8_t*>(regions.top));
  for (const auto* region = reinterpret_cast<const scene::sceneRegion_s*>(static_cast<const uint8_t*>(regions.base)); region < end; ++region) {
    if (region->regionId == regionId) {
      return region;
    }
  }
  return nullptr;
}

scene::scenePartitionInst_s* entitySceneFindClosestFood(app::appScene_s* scene, const ml::mlVec* pos, uint32_t mask, void* search, float radius) {
  return scene::scenePartitionFindClosest(&scene->partition, pos, 0, mask, scene::meCustomCallback, search, radius);
}

int32_t entitySceneAStarIsPositionRadiusAllClear(app::appScene_s* scene, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable) {
  return scene::sceneAStarIsPositionRadiusAllClear(&scene->aStar, position, radius, surfaceTable);
}

// A node's position: the graph's nodes, a node stride apart, start with it.
const ml::mlVec* entitySceneAStarNodePosition(app::appScene_s* scene, uint32_t node) {
  const astar::aStarData_s* data = scene->aStar.data;
  return reinterpret_cast<const ml::mlVec*>(static_cast<const uint8_t*>(data->nodes) + node * data->nodeStride);
}

}  // namespace detip::native::entity::strategy
