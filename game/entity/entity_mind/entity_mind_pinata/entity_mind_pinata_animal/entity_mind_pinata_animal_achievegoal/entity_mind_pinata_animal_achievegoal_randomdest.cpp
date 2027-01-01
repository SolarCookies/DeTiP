// entity_mind_pinata_animal_achievegoal_randomdest, native: the animal mind's goals that pick a random free spot to go
// to, anywhere within a ring around the animal (or its home) or within a sector in front of it.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_randomdest.h"

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "game/ml/ml_angle.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_pinata_target.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The scene region kind of the garden, which the ring search keeps to.
constexpr uint32_t kRegionGarden = 3;

constexpr uint32_t kSearchFlags = 28;                     // the grab's flags each search passes
constexpr float kNoMinimum = 0.0f;                        // 8215C724

constexpr uint32_t kGoalSucceeded = 2;
constexpr uint32_t kGoalFailed = 5;

// The first of the scene's regions of the garden's kind, or null.
const scene::sceneRegion_s* GardenRegion(app::appScene_s* scene) {
  const ds::dsList2_s& regions = scene->region.regionList;
  const auto* end = reinterpret_cast<const scene::sceneRegion_s*>(regions.top.get());
  for (const auto* region = reinterpret_cast<const scene::sceneRegion_s*>(regions.base.get()); region < end; ++region) {
    if (static_cast<int32_t>(region->regionId) == static_cast<int32_t>(kRegionGarden)) {
      return region;
    }
  }
  return nullptr;
}

// The surface table the animal's searches cost the A* data with: its path object's A* instance's, null without one.
const astar::aStarSurfaceTable_s* SurfaceTable(avatar::avatarInst_s* actor) {
  astar::aStarInst_s* instance = actor->_pathObject.pathObject->aStarInstance;
  return instance != nullptr ? &instance->surfaces : nullptr;
}

}  // namespace

// entityMindPinataAnimalAchieveGoal_GenerateRandomDestination(mind, goal): a free spot within the goal's ring around
// the animal (or around its home) as the mind's destination (sceneAStarGetUnoccupiedPositionWithinRadiusSource, with
// room for the animal's body, kept out of the animal's own region). Returns 2 (achieved) or 5 (failed).
uint32_t entityMindPinataAnimalAchieveGoal_GenerateRandomDestination(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_GenerateRandomDestination_s* goal) {
  ml::mlVec centre{};
  ml::mlVec spot{};
  avatar::avatarInst_s* actor = Actor(mind);
  app::appScene_s* scene = actor->scene;
  if (goal->extra.relativeToSetupPosition != 0) {
    centre = ActorOf(actor)->initialPosition;
  } else {
    avatar::avatarPosGet(actor, &centre);
  }
  const scene::sceneRegion_s* region = GardenRegion(scene);
  const entityBodyPinataInst_s* body = Body(actor);
  const float reach = pinataactor::StandSpace(&body->pinataBody.actorBody);
  // The original also leaves the body's avatar and the goal in the registers the search's floats take the slots of;
  // the search never reads them.
  if (scene::sceneAStarGetUnoccupiedPositionWithinRadiusSource(&scene->aStar, nullptr, &centre, goal->extra.distMin, goal->extra.distMax, region, ActorOf(actor)->_region.setupExclusionRegion, &spot, kSearchFlags, actor->objectInstance.tag, reach, SurfaceTable(actor), 0u, 0u) == 0) {
    return kGoalFailed;
  }
  *Destination(mind) = spot;
  return kGoalSucceeded;
}
DETIP_NATIVE(sub_82393258, entityMindPinataAnimalAchieveGoal_GenerateRandomDestination);

// entityMindPinataAnimalAchieveGoal_GenerateRandomDestinationInFront(mind, goal): a free spot within a sector in front
// of the animal as the mind's destination: centred on its yaw turned by a random amount within the goal's yaw
// variation, between the goal's distances (the far one plus 0.5), searched in steps of the goal's angle step
// (supportAStarSearchForUnoccupiedWithSectorExpandEx). Returns 2 (achieved) or 5 (failed).
uint32_t entityMindPinataAnimalAchieveGoal_GenerateRandomDestinationInFront(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_GenerateRandomDestinationInFront_s* goal) {
  ml::mlRot_s rotation{};
  ml::mlVec spot{};
  ml::mlVec centre{};
  avatar::avatarInst_s* actor = Actor(mind);
  app::appScene_s* scene = actor->scene;
  avatar::avatarPosGet(actor, &centre);
  avatar::avatarRotGetPYR(actor, &rotation);
  const float yaw = ml::mlAngleAddRndRange(rotation.y, goal->extra.yawVariation);
  const entityBodyPinataInst_s* body = Body(actor);
  const float step = goal->extra.angleStep;
  const int32_t steps = fpu::ConvertToInt32TowardZero(ml::kPi / step);
  const float maxRadius = goal->extra.distAheadMax + 0.5f;
  const float reach = pinataactor::StandSpace(&body->pinataBody.actorBody);
  const actor::actorInst_s* part = ActorOf(actor);
  if (support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &centre, yaw, step, steps, goal->extra.distAheadMin, maxRadius, kNoMinimum, reach, part->_region.boundingRegion, part->_region.setupExclusionRegion, &spot, 0u, kSearchFlags, actor->objectInstance.tag, SurfaceTable(actor), 0u) == 0) {
    return kGoalFailed;
  }
  *Destination(mind) = spot;
  return kGoalSucceeded;
}
DETIP_NATIVE(sub_82393408, entityMindPinataAnimalAchieveGoal_GenerateRandomDestinationInFront);

}  // namespace detip::native::entity
