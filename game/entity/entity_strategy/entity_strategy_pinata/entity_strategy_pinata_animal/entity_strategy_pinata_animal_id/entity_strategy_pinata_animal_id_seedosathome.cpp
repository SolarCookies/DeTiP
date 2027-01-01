// entity_strategy_pinata_animal_id_seedosathome, native: Seedos hidden at home, until the garden calls for him (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedosathome.cpp).

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kTagSeedos = 387;
constexpr uint32_t kStateHome = 6;
constexpr int32_t kStrategyComeOut = 1136;
constexpr uint32_t kStrategyGardenBusy = 1202;  // the garden's helper strategy that keeps him in
constexpr uint32_t kBodyHidden = 1051;          // body flag byte

}  // namespace

// entityStrategyPinataAnimalIdSeedosAtHomeCanDo(strategy): 1 for Seedos, else 0.
float entityStrategyPinataAnimalIdSeedosAtHomeCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tag == kTagSeedos ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82492128, entityStrategyPinataAnimalIdSeedosAtHomeCanDo);

// entityStrategyPinataAnimalIdSeedosAtHomeInit(strategy): at home: his own food source disabled (taken out of the
// partition), the body hidden, the garden's call cleared and the hidden transition played.
void entityStrategyPinataAnimalIdSeedosAtHomeInit(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* food = strategy->_selfFoodSource;
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(kStateHome);
  if (food != nullptr && (food->flags & scene::kFoodSourceEnabled) != 0) {
    app::appScene_s* owner = static_cast<scene::scenePinataFoodSourceWorkspace_s*>(food->manager)->scene;
    food->flags &= ~scene::kFoodSourceEnabled;
    scene::_scenePartitionCubeRemoveOccupancy(app::appSceneGetPartitionCubeWorkspace(owner), &food->partition, &food->partition.occupiedMin, &food->partition.occupiedMax);
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlag(body, kBodyHidden) == 0) {
    BodyFlag(body, kBodyHidden) = 1;
  }
  SeedosOf(pinataactor::PinataActorOf(actor)->juice.garden)->runtime.isGoingHome = 0;
  AddTransitionGoal(ActorMind(actor), kTransitionHidden);
}
DETIP_NATIVE(sub_82492150, entityStrategyPinataAnimalIdSeedosAtHomeInit);

// entityStrategyPinataAnimalIdSeedosAtHomeTick(strategy): unless the garden keeps him in, a garden family helper comes
// out (hidden body, block times ignored, strategy 1136 tried); his journal entry is unlocked.
void entityStrategyPinataAnimalIdSeedosAtHomeTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != static_cast<int32_t>(kStateHome)) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(app::appSceneGetGarden(actor->scene));
  if (seedos->runtime.desiredOutsideGardenStrategy == kStrategyGardenBusy) {
    return;
  }
  if (support::supportPinataTagIsGardenFamilyHelper(actor->_pinata.tag) != 0) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    if (BodyFlag(body, kBodyHidden) == 0) {
      BodyFlag(body, kBodyHidden) = 1;
    }
    entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
    entityStrategyPinataSelectorTryToDo(strategy, kStrategyComeOut, &strategy->_selector);
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(kTagSeedos);
}
DETIP_NATIVE(sub_82492258, entityStrategyPinataAnimalIdSeedosAtHomeTick);

}  // namespace detip::native::entity
