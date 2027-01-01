// entity_strategy_pinata_animal_id_stand, native: the strategy where an animal just stands about (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_stand.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id10;

namespace {

constexpr int32_t kStateStand = 134;
constexpr int32_t kStateDone = 160;

// Tried instead of a long pause (stage 1 calls it the walk; strategy 1189 is the Rest).
constexpr int32_t kStrategyRest = 1189;

// The interrupts the Stand handles itself (0x820E6DEC), two masks with the group in the top nibble.
constexpr uint32_t kStandInterrupts[2] = {0x100007E2u, 0x20000000u};
constexpr uint32_t kInterruptBits = 0x0FFFFFFFu;
constexpr uint32_t kStandClearedBits = 0xF00007E2u;
constexpr uint32_t kStandFirstGroup = 0x10000000u;
constexpr uint32_t kStandSecondGroup = 0x20000000u;

// The body flags that keep the animal from settling (the original's names, pinataactor_body_flag_names.h).
constexpr uint32_t kBodyIsClaimed = 1052;
constexpr uint32_t kBodyIsTargetted = 1061;
constexpr uint32_t kBodyIsCursorSelected = 1064;

constexpr float kLongPause = 2.5f;  // 0x820E75DC

// One of the interrupts the Stand handles is waiting.
bool HasStandInterrupt(const entityStrategyPinataAnimalInst_s* strategy) {
  for (uint32_t i = 0; i < 2; ++i) {
    if (((kStandInterrupts[i] & strategy->_interrupt.unhandledInterruptMask.subMasks[i]) & kInterruptBits) != 0) {
      return true;
    }
  }
  return false;
}

}  // namespace

// entityStrategyPinataAnimalIdStandTick(strategy): once the body settles (none of its +1052, +1061 and +1064 flags
// set) and the goals are done the stand ends; while it is unsettled the interrupts the Stand handles are dropped. After
// the stand the animal picks something else to do.
void entityStrategyPinataAnimalIdStandTick(entityStrategyPinataAnimalInst_s* strategy) {
  const bool interrupted = HasStandInterrupt(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t state = strategy->subState;
  if (state == kStateStand) {
    if (BodyFlag(body, kBodyIsClaimed) == 0 && BodyFlag(body, kBodyIsTargetted) == 0 && BodyFlag(body, kBodyIsCursorSelected) == 0) {
      if (!GoalListEmpty(mind)) {
        return;
      }
      actor::actorMindInst_s* ownMind = MindThroughBody(Actor(strategy));
      strategy->subState = kStateDone;
      actor::actorMindGoalListClear(ownMind);
      return;
    }
    if (interrupted) {
      uint32_t* masks = strategy->_interrupt.unhandledInterruptMask.subMasks;
      const uint32_t first = masks[0];
      masks[1] = (masks[1] & kInterruptBits) | kStandSecondGroup;
      masks[0] = (first & ~kStandClearedBits) | kStandFirstGroup;
    }
  } else if (state == kStateDone) {
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_82498878, entityStrategyPinataAnimalIdStandTick);

// entityStrategyPinataAnimalIdStand_meSetSubState(strategy, state): the stand: the animal gets standing and waits a
// random pause from its stats; a pause over 2.5 seconds is spent resting instead when that strategy can start. The
// done state clears the goals.
void entityStrategyPinataAnimalIdStand_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  strategy->subState = static_cast<int32_t>(state);
  if (static_cast<int32_t>(state) == kStateStand) {
    float least = 0.0f;
    float most = 0.0f;
    stats::statsActorMovementGetRandomPause(ActorStats(actor), &least, &most);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    const float pause = least + (most - least) * actor::RandomUnit();
    if (!(pause <= kLongPause) && TryToDo(strategy, kStrategyRest) != 0) {
      return;
    }
    AddWaitGoal(mind, pause, pause);
  } else if (static_cast<int32_t>(state) == kStateDone) {
    actor::actorMindGoalListClear(mind);
  }
}
DETIP_NATIVE(sub_82498978, entityStrategyPinataAnimalIdStand_meSetSubState);

// entityStrategyPinataAnimalIdStandInit(strategy): standing.
void entityStrategyPinataAnimalIdStandInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdStand_meSetSubState(strategy, kStateStand);
}
DETIP_NATIVE(sub_82498870, entityStrategyPinataAnimalIdStandInit);

}  // namespace detip::native::entity
