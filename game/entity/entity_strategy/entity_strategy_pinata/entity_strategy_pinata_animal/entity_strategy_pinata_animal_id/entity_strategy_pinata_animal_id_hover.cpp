// entity_strategy_pinata_animal_id_hover, native: the Hover strategy: a flier hovers for a while, then lands.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kSubStateHover = 86;
constexpr int32_t kSubStateLand = 160;

constexpr float kLandSeconds = 60.0f;     // 0x821611C0
constexpr float kShortRestShare = 0.25f;  // 0x8212F904

// The landing goals: land anywhere (any fly region, within 60 seconds), then stand.
void AddLandGoals(actor::actorMindInst_s* mind) {
  AddLandAnywhere(mind, kLandSeconds, 0);
  AddGoal(mind, kGoalGetStanding);
}

}  // namespace

// entityStrategyPinataAnimalIdHoverIntendToDo(strategy): 1 for an animal that can fly, else 0.
float entityStrategyPinataAnimalIdHoverIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  return (JuiceFlags(Actor(strategy)) & kJuiceCanFly) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8246BAE0, entityStrategyPinataAnimalIdHoverIntendToDo);

// entityStrategyPinataAnimalIdHoverInit(strategy): the hovering starts (sub state 86).
void entityStrategyPinataAnimalIdHoverInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdHover_meSetSubState(strategy, kSubStateHover);
}
DETIP_NATIVE(sub_8246BB10, entityStrategyPinataAnimalIdHoverInit);

// entityStrategyPinataAnimalIdHoverTick(strategy): a hovering animal lands once nothing holds it in the air (the body's
// +1052, +1061 and +1064 flags clear) and its goals ran out; landed, it does something else.
void entityStrategyPinataAnimalIdHoverTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  const uint8_t* flags = ActorBodyFlags(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (subState == kSubStateHover) {
    if (flags[kFlagHunted] != 0 || flags[kFlagHoldsInAir] != 0 || flags[kFlagFrozen] != 0 || !GoalListEmpty(mind)) {
      return;
    }
    actor::actorMindInst_s* landMind = MindThroughBody(actor);
    strategy->subState = kSubStateLand;
    AddLandGoals(landMind);
  } else if (subState == kSubStateLand) {
    if (GoalListEmpty(mind)) {
      DoSomething(strategy);
    }
  }
}
DETIP_NATIVE(sub_8246BB18, entityStrategyPinataAnimalIdHoverTick);

// entityStrategyPinataAnimalIdHover_meSetSubState(strategy, subState): hovering waits for one of the animal's pauses
// (a quarter of it while it has a parent to keep near); landing lands anywhere and stands.
void entityStrategyPinataAnimalIdHover_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  const int32_t state = static_cast<int32_t>(subState);
  if (state == kSubStateHover) {
    stats::statsActorAnimal_s* stats = ActorStats(actor);
    float shortest;
    float longest;
    stats::statsActorMovementGetRandomPause(stats != nullptr ? &stats->actorCommon : nullptr, &shortest, &longest);
    if (static_cast<avatar::avatarInst_s*>(strategy->_parent.currentParent) != nullptr) {
      shortest *= kShortRestShare;
      longest *= kShortRestShare;
    }
    AddWaitGoal(mind, shortest, longest);
  } else if (state == kSubStateLand) {
    AddLandGoals(mind);
  }
}
DETIP_NATIVE(sub_8246BC08, entityStrategyPinataAnimalIdHover_meSetSubState);

}  // namespace detip::native::entity
