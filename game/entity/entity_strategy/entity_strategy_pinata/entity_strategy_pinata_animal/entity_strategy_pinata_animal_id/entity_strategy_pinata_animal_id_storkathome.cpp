// entity_strategy_pinata_animal_id_storkathome, native: the StorkAtHome strategy: the stork hides at home until the
// next delivery is due, then picks up the delivery and sets off (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_storkathome.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_core.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id10;

namespace {

constexpr int32_t kStateHidden = 6;
constexpr int32_t kStrategyDeliver = 1136;

constexpr uint32_t kBodyHidden = 1051;      // body flag bytes
constexpr uint32_t kBodyOnPathNode = 1092;  // stage 1: attached; let go of as the delivery is picked up

// The body's flag set, stored only when it is clear, as the original does.
void SetBodyFlag(actor::actorBodyInst_s* body, uint32_t guestOffset) {
  if (BodyFlag(body, guestOffset) == 0) {
    BodyFlag(body, guestOffset) = 1;
  }
}

}  // namespace

// entityStrategyPinataAnimalIdStorkAtHomeInit(strategy): the hidden sub state; an enabled food source is disabled
// (taken out of the partition), the body hidden, the hidden transition played, and a delivery still in a scene removed.
void entityStrategyPinataAnimalIdStorkAtHomeInit(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* food = strategy->_selfFoodSource;
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = kStateHidden;
  if (food != nullptr && (food->flags & scene::kFoodSourceEnabled) != 0) {
    app::appScene_s* owner = static_cast<scene::scenePinataFoodSourceWorkspace_s*>(food->manager)->scene;
    food->flags &= ~scene::kFoodSourceEnabled;
    scene::_scenePartitionCubeRemoveOccupancy(app::appSceneGetPartitionCubeWorkspace(owner), &food->partition, &food->partition.occupiedMin, &food->partition.occupiedMax);
  }
  SetBodyFlag(ActorBody(actor), kBodyHidden);
  AddTransitionGoal(ActorMind(actor), kTransitionHidden);
  avatar::avatarInst_s* delivery = strategy->_storkDeliverEgg.egg;
  if (delivery == nullptr) {
    return;
  }
  if (delivery->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(delivery->tickTreeNode.childPtr, delivery);
    scene::meRemoveInst(delivery);
  }
  strategy->_storkDeliverEgg.egg = nullptr;
}
DETIP_NATIVE(sub_82498AB0, entityStrategyPinataAnimalIdStorkAtHomeInit);

// entityStrategyPinataAnimalIdStorkAtHomeTick(strategy): while hidden and a delivery is waiting and due, the delivery's
// egg attached to the stork, the body hidden, a path node let go of (its trigger avatar disabled), and the deliver
// strategy tried.
void entityStrategyPinataAnimalIdStorkAtHomeTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (strategy->subState != kStateHidden) {
    return;
  }
  garden::gardenMain_s* garden = app::appSceneGetGarden(actor->scene);
  if (static_cast<ds::dsLinkedListNode_s*>(StorkOf(garden)->deliverySentinel.nextPtr) == nullptr) {
    return;
  }
  if (scenecontrol::entitySceneControlPinataStorkGetNextDelivery(garden) == 0) {
    return;
  }
  scenecontrol::entitySceneControlPinataStorkInst_s* stork = StorkOf(garden);
  support::supportMsg_Send_AvatarAttach(stork->currentlyDelivering->eggAvatar, stork->storkActor);
  SetBodyFlag(ActorBody(actor), kBodyHidden);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlag(body, kBodyOnPathNode) != 0) {
    BodyFlag(body, kBodyOnPathNode) = 0;
    scene::scenePinataTriggerAvatar_s* trigger = pinataactor::PinataActorOf(actor)->triggerActivator;
    if (trigger != nullptr) {
      trigger->enabled = 0;
    }
  }
  TryToDo(strategy, kStrategyDeliver);
}
DETIP_NATIVE(sub_82498BA8, entityStrategyPinataAnimalIdStorkAtHomeTick);

}  // namespace detip::native::entity
