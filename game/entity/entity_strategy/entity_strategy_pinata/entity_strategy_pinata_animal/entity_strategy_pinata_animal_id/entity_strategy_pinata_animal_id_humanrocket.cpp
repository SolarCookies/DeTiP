// entity_strategy_pinata_animal_id_humanrocket, native: the HumanRocket strategy: the animal is launched by the player
// (its Release is in entity_strategy_pinata_animal_id_hunt.cpp, as in stage 1).

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kSubStateLaunch = 33;
constexpr uint8_t kBodyLaunched = 0x40;  // the actor body's flag byte 1 bit set while launched

}  // namespace

// entityStrategyPinataAnimalIdHumanRocketInit(strategy): the body launched (its hit resolver disabled once more, its
// launched flag set, gravity off, its deflection surface mask cleared), the animal unavailable for interaction, then
// the goals: stand quickly, play the human rocket transition and wait to stand.
void entityStrategyPinataAnimalIdHumanRocketInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  ++body->_hit.hitResolverDisabled;
  uint8_t* bits = body->_flag.bitArray.base;
  bits[1] = static_cast<uint8_t>(bits[1] | kBodyLaunched);
  actor->_deflect.surfaceMask = 0;
  support::supportPinataActorMoveSetOptionalGravity(body, 0);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = kSubStateLaunch;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, kGoalGetStandingQuick);
  AddTransitionThenStand(mind, kTransitionHumanRocket);
}
DETIP_NATIVE(sub_8246BD18, entityStrategyPinataAnimalIdHumanRocketInit);

}  // namespace detip::native::entity
