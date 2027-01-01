#pragma once

// entity strategy, native: the scene's parts the interrupt part's files read (entity_strategy_interrupt_scene.cpp).

#include <cstdint>

#include "game/ds/ds_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;

}  // namespace detip::native::generator2

namespace detip::native::scene {

struct sceneRegion_s;
struct sceneRegionWorkspace_s;
struct scenePartitionInst_s;
struct scenePinataFoodSourceWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::table {

struct tableJointEffects_s;
struct tableInterruptMethodHandlers_s;

}  // namespace detip::native::table

namespace detip::native::entity::strategy {

// The scene's parts the interrupt part reads (entity_strategy_interrupt_scene.cpp, native only). They go through
// functions because the scene's type headers cannot be included beside actor_support.h yet: actor_body_pending.h and
// actor_pending.h declare sceneAStar_s and scenePathObjectSystem_s as structs, which scene_astar_types.h and
// scene_region_types.h make aliases.
uint8_t* entityScenePinataLoadBalanceCounter(app::appScene_s* scene, uint32_t context);  // the pinata workspace's flags
ds::dsHandleWorkspace_s* entityScenePinataTargetHandles(app::appScene_s* scene);
scene::scenePinataFoodSourceWorkspace_s* entityScenePinataFoodSources(app::appScene_s* scene);
garden::gardenMain_s* entityScenePinataGarden(app::appScene_s* scene);
generator2::generator2Generator_s* entityScenePinataGenerator(app::appScene_s* scene);
const table::tableJointEffects_s* entityScenePinataJointEffects(app::appScene_s* scene);
const table::tableInterruptMethodHandlers_s* entityScenePinataInterruptMethods(app::appScene_s* scene);
uint32_t entityScenePinataHasControllers(app::appScene_s* scene);  // its controllers set: fights are enabled
scene::sceneRegionWorkspace_s* entitySceneGetRegions(app::appScene_s* scene);
const scene::sceneRegion_s* entitySceneFindRegion(app::appScene_s* scene, uint32_t regionId);  // the first region of the id
scene::scenePartitionInst_s* entitySceneFindClosestFood(app::appScene_s* scene, const ml::mlVec* pos, uint32_t mask, void* search, float radius);  // meCustomCallback's search
int32_t entitySceneAStarIsPositionRadiusAllClear(app::appScene_s* scene, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
const ml::mlVec* entitySceneAStarNodePosition(app::appScene_s* scene, uint32_t node);

}  // namespace detip::native::entity::strategy
