// entity_strategy_pinata_animal_id_dastardosathome, native: the DastardosAtHome strategy: Dastardos in his house.

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/scene/scene_pinata_foodsource_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kPathObjectSpeedSet = 16;  // the path object's flag: its extra cost radius was set

void AbilityModify(avatar::avatarInst_s* actor, uint32_t ability, uint32_t on) {
  support::supportPinataMsg_Send_AbilityModify(actor, ability, on);
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosAtHomeCanDo(strategy): 1 for Dastardos, else 0.
float entityStrategyPinataAnimalIdDastardosAtHomeCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tag == kTagDastardos ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82446D38, entityStrategyPinataAnimalIdDastardosAtHomeCanDo);

// entityStrategyPinataAnimalIdDastardosAtHomeRelease(strategy): leaving home, Dastardos gets his abilities back (3, 4
// and 5 on; 17, 23, 9, 122 and 2 off), his controller's move away radius as his path object's extra cost radius when
// it is set, and his food source is edible again.
void entityStrategyPinataAnimalIdDastardosAtHomeRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* record = scene::scenePinataGetGarden(actor->scene);
  strategy->subState = 0;
  AbilityModify(actor, 3, 1);
  AbilityModify(actor, 4, 1);
  AbilityModify(actor, 17, 0);
  AbilityModify(actor, 23, 0);
  AbilityModify(actor, 5, 1);
  AbilityModify(actor, 9, 0);
  AbilityModify(actor, 122, 0);
  AbilityModify(actor, 2, 0);
  const scenecontrol::entitySceneControlPinataDastardosInst_s* controller = garden::gardenMainGetDastardosWorkspace(record)->dastardosControllerInst;
  if (controller != nullptr) {
    const float radius = controller->actorMoveAwayRadius;
    if (!(radius == 0.0f)) {
      scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
      *scene::scenePathObjectGetExtraCostRadius(pathObject) = radius;
      *scene::scenePathObjectGetFlags(pathObject) = *scene::scenePathObjectGetFlags(pathObject) | kPathObjectSpeedSet;
    }
  }
  scene::scenePinataFoodSource_s* source = strategy->_selfFoodSource;
  if (source != nullptr && (source->flags & scene::kFoodSourceEnabled) == 0) {
    scene::scenePartitionCubeWorkspace_s* partition = scene::appSceneGetPartition(source->manager->scene);
    source->flags |= scene::kFoodSourceEnabled;
    scene::_scenePartitionCubeUpdateOccupancy(partition, &source->partition);
  }
}
DETIP_NATIVE(sub_82446D60, entityStrategyPinataAnimalIdDastardosAtHomeRelease);

}  // namespace detip::native::entity
