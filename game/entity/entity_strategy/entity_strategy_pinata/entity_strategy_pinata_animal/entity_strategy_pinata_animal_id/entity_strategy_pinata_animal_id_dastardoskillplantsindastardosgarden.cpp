// entity_strategy_pinata_animal_id_dastardoskillplantsindastardosgarden, native: the
// DastardosKillPlantsInDastardosGarden strategy: Dastardos kills the flowers of his own garden.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateWalk = 3;
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateKill = 66;
constexpr float kDieNow = -1.0f;  // 0x820F5ABC

// The first flower of his garden (the controller's +448 list), or null.
avatar::avatarInst_s* FirstFlower(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  scene::sceneControl_s* controller = DastardosController(workspace);
  return controller != nullptr ? FirstOf(scenecontrol::entitySceneControlPinataDastardosGetFirstFlowerInDastardosGarden(controller)) : nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenCanDo(strategy): 1 for Dastardos while his garden
// has flowers, else 0.
float entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (Tag(actor) == kTagDastardos && FirstFlower(Dastardos(actor)) != nullptr) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82449240, entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenCanDo);

// entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenInit(strategy): Dastardos walks to the first flower;
// without one he is done (sub state 43).
void entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(Actor(strategy));
  strategy->subState = static_cast<int32_t>(kSubStateWalk);
  avatar::avatarInst_s* flower = FirstFlower(workspace);
  if (flower != nullptr) {
    scenecontrol::entitySceneControlPinataDastardosWalkToFlower(workspace, flower);
    return;
  }
  entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGarden_meSetSubState(strategy, kSubStateDone);
}
DETIP_NATIVE(sub_82449290, entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenInit);

// entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenTick(strategy): at a flower (once the walk ended
// well and the goals ran out) he touches it; once the touch is over the flower dies, leaves his lists and he walks to
// the next; done, his ai picks what he does next.
void entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  if (subState == static_cast<int32_t>(kSubStateWalk)) {
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0 && reached != 0 && GoalListEmpty(ActorMind(actor))) {
      entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGarden_meSetSubState(strategy, kSubStateKill);
    }
  } else if (subState == static_cast<int32_t>(kSubStateDone)) {
    scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
  } else if (subState == static_cast<int32_t>(kSubStateKill)) {
    if (!GoalListEmpty(ActorMind(actor))) {
      return;
    }
    avatar::avatarInst_s* flower = FirstFlower(workspace);
    support::supportPinataMsg_Send_Die(flower, 0, kDieNow);
    scenecontrol::entitySceneControlPinataDastardosRemoveFlowerFromLists(workspace, flower);
    entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenInit(strategy);
  }
}
DETIP_NATIVE(sub_824492D8, entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGardenTick);

// entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGarden_meSetSubState(strategy, subState): the walk goes
// to the first flower (done when there is none); the kill touches the plant and waits until he stands.
void entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateWalk) {
    avatar::avatarInst_s* flower = FirstFlower(workspace);
    if (flower != nullptr) {
      scenecontrol::entitySceneControlPinataDastardosWalkToFlower(workspace, flower);
      return;
    }
    strategy->subState = static_cast<int32_t>(kSubStateDone);
  } else if (subState == kSubStateKill) {
    AddTransitionGoal(ActorMind(actor), kTransitionTouchPlant);
    AddWaitForBodyFlag(ActorMind(actor), kBodyFlagIsStanding, 1);
  }
}
DETIP_NATIVE(sub_82449418, entityStrategyPinataAnimalIdDastardosKillPlantsInDastardosGarden_meSetSubState);

}  // namespace detip::native::entity
