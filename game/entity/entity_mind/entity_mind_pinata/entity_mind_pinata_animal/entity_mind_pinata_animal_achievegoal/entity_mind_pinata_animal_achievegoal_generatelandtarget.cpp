// entity_mind_pinata_animal_achievegoal_generatelandtarget, native: the animal mind's goal that picks a flight target
// to land on.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_generatelandtarget.h"

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The pinata body flags that have the search look for kind 3 targets rather than kind 2 (+0x41D and +0x42B).
constexpr uint32_t kFlagSearchKind3A = pinataactor::kFlagResident;
constexpr uint32_t kFlagSearchKind3B = 27;

}  // namespace

// entityMindPinataAnimalAchieveGoal_GenerateLandTarget(mind, extra): the nearest flight target ahead of the animal (in
// the goal's group when it has one) of the goal's filter type, within its angle tolerance and height, searched as kind
// 3 when body flag 13 or 27 is set, else as kind 2, becomes the body's land target. 2 (done), or 5 (failed) when
// nothing was found.
uint32_t entityMindPinataAnimalAchieveGoal_GenerateLandTarget(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_GenerateLandTarget_Extra_s* extra) {
  avatar::avatarInst_s* actor = Actor(mind);
  uint32_t status = 2;
  uint32_t found = 0;
  scene::scenePinataTargetHandle_s handle{};
  scene::scenePinataTargetHandle_s result{};
  entityBodyPinataInst_s* body = Body(actor);
  const float cosAngleTolerance = extra->cosAngleTolerance;
  const float maxHeight = extra->maxHeight;
  const uint32_t kind = (PinataFlag(body, kFlagSearchKind3A) != 0 || PinataFlag(body, kFlagSearchKind3B) != 0) ? 3u : 2u;
  ds::dsHandleUnit_s* group = extra->handle;
  scene::scenePinataTargetHandle_s* target = nullptr;
  if (group != nullptr) {
    handle = group;
    target = support::supportPinataFlightTargetFindNearestForwardInGroup(&result, actor, &handle, extra->filterType, cosAngleTolerance, maxHeight, kind, &found);
  } else {
    target = support::supportPinataFlightTargetFindNearestForward(&result, actor, extra->filterType, cosAngleTolerance, maxHeight, kind, &found);
  }
  ds::dsHandleUnit_s* nearest = *target;
  if (found == 0 && nearest == nullptr) {
    status = 5;
  }
  app::appScene_s* scene = BodyAvatar(body)->scene;
  if (scene != nullptr) {
    scenePinataTargetGroupHandleValidate(&scene->game->targets, &body->landTarget);  // entityBodyPinataGetLandTarget
  }
  if (body->landTarget.get() != nearest) {
    handle = nearest;
    entityBodyPinataSetLandTarget(body, &handle);
  }
  return status;
}
DETIP_NATIVE(sub_823912D0, entityMindPinataAnimalAchieveGoal_GenerateLandTarget);

}  // namespace detip::native::entity
