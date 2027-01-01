// entity_strategy_pinata_animal_id_dastardoskillplantsindedosgarden, native: the DastardosKillPlantsInDedosGarden
// strategy: Dastardos kills the flowers of Dedos' garden.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateWalk = 3;   // walking to the next flower
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateKill = 66;  // touching the flower
constexpr float kDieDelay = -1.0f;      // 0x820F5ABC

// The first flower still to kill (the controller's +432 list), or null.
avatar::avatarInst_s* FlowerToKill(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  scene::sceneControl_s* controller = DastardosController(workspace);
  return controller != nullptr ? FirstOf(scenecontrol::entitySceneControlPinataDastardosGetFirstFlowerInDedosGarden(controller)) : nullptr;
}

// The flower being killed (the first of the controller's +448 list), or null.
avatar::avatarInst_s* FlowerBeingKilled(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  scene::sceneControl_s* controller = DastardosController(workspace);
  return controller != nullptr ? FirstOf(scenecontrol::entitySceneControlPinataDastardosGetFirstFlowerInDastardosGarden(controller)) : nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenInit(strategy): Dastardos walks to the first flower of
// Dedos's garden (the controller's +432 list); without one he is done (sub state 43).
void entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(Actor(strategy));
  strategy->subState = static_cast<int32_t>(kSubStateWalk);
  avatar::avatarInst_s* flower = FlowerToKill(workspace);
  if (flower != nullptr) {
    scenecontrol::entitySceneControlPinataDastardosWalkToFlower(workspace, flower);
    return;
  }
  entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGarden_meSetSubState(strategy, kSubStateDone);
}
DETIP_NATIVE(sub_82449518, entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenInit);

// entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenTick(strategy): once at a flower (3) he touches it (66);
// after the touch the flower dies, comes off his lists and he walks to the next one (done without one, 43); when done
// the ai picks what he does next. Stage 1 quirk kept: the flower killed is the first of the +448 list, not the one he
// walked to.
void entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  if (subState == static_cast<int32_t>(kSubStateWalk)) {
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0 && reached != 0 && GoalListEmpty(ActorMind(actor))) {
      entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGarden_meSetSubState(strategy, kSubStateKill);
    }
  } else if (subState == static_cast<int32_t>(kSubStateDone)) {
    scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
  } else if (subState == static_cast<int32_t>(kSubStateKill)) {
    if (!GoalListEmpty(ActorMind(actor))) {
      return;
    }
    avatar::avatarInst_s* flower = FlowerBeingKilled(workspace);
    support::supportPinataMsg_Send_Die(flower, 0, kDieDelay);
    scenecontrol::entitySceneControlPinataDastardosRemoveFlowerFromLists(workspace, flower);
    scenecontrol::entitySceneControlPinataDastardosWorkspace_s* again = Dastardos(Actor(strategy));
    strategy->subState = static_cast<int32_t>(kSubStateWalk);
    avatar::avatarInst_s* next = FlowerToKill(again);
    if (next != nullptr) {
      scenecontrol::entitySceneControlPinataDastardosWalkToFlower(again, next);
      return;
    }
    entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGarden_meSetSubState(strategy, kSubStateDone);
  }
}
DETIP_NATIVE(sub_82449560, entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGardenTick);

// entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGarden_meSetSubState(strategy, subState): 3 walks to the first
// flower to kill (43, done, without one); 66 plays the touch plant transition and waits until he stands.
void entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateWalk) {
    avatar::avatarInst_s* flower = FlowerToKill(workspace);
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
DETIP_NATIVE(sub_824496A0, entityStrategyPinataAnimalIdDastardosKillPlantsInDedosGarden_meSetSubState);

}  // namespace detip::native::entity
