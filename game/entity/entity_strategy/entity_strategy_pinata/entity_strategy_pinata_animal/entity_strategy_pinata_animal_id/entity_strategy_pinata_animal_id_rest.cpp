// entity_strategy_pinata_animal_id_rest, native: the strategy where an animal lies down for a rest (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_rest.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "ml/ml_rnd.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagHurt = 12;     // +1052
constexpr uint32_t kFlagBusy = 21;     // +1061
constexpr uint32_t kFlagResting = 28;  // +1068
constexpr uint32_t kFlagTired = 80;    // +1120: an animal that is not tired cannot rest
constexpr uint32_t kFlagAwake = 99;    // +1139

constexpr uint32_t kJuiceCanRest = 0x10;  // the juice's runtime flags (+540)

constexpr int32_t kStateRest = 140;
constexpr int32_t kStateRestLie = 122;  // lying down for the rest's time
constexpr int32_t kStateRestDone = 160;

constexpr uint32_t kStrategyIdRest = 1189;
constexpr float kShortRestShare = 0.25f;  // 0x8212F904

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

// The stats of an actor (its own juice's stats unit, guest actor +0xAD0), whose movement gives the rest times.
const stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorCommon_s>(pinataactor::OwnJuiceStats(actor));
}

}  // namespace

// entityStrategyPinataAnimalIdRest_meSetSubState(strategy, subState): 140 may turn the animal about (by the
// parameters' chance) unless it is awake; 122 stands it and plays the rest transition, then waits the owner's rest
// times (a quarter of them for a short rest, or the time asked for); 160 stands it.
void entityStrategyPinataAnimalIdRest_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Body(strategy)->actor;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  if (static_cast<int32_t>(state) == kStateRestLie) {
    float pauseMin = 0.0f;
    float pauseMax = 0.0f;
    stats::statsActorMovementGetRandomPause(ActorStats(actor), &pauseMin, &pauseMax);
    float shortest;
    float longest;
    // A young animal with a parent rests a quarter of the time.
    if (strategy->_parent.currentParent != nullptr) {
      shortest = pauseMin * kShortRestShare;
      longest = pauseMax * kShortRestShare;
    } else {
      longest = pauseMax;
      shortest = pauseMin;
    }
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    AddTransitionGoal(mind, kTransitionRest);
    const float asked = strategy->restTimer;
    if (asked > 0.0f) {
      longest = asked;
      shortest = asked;
    }
    AddWaitGoal(mind, shortest, longest);
  } else if (static_cast<int32_t>(state) == kStateRest) {
    if (Flags(ActorBody(actor))[kFlagAwake] != 0) {
      return;
    }
    const auto* params = reinterpret_cast<const RestParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdRest));
    if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), params->turnChance)) {
      const ml::mlVec origin = {0.0f, 0.0f, 0.0f};
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &origin, 0);
    }
  } else if (static_cast<int32_t>(state) == kStateRestDone) {
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
  }
}
DETIP_NATIVE(sub_8248ADD0, entityStrategyPinataAnimalIdRest_meSetSubState);

// entityStrategyPinataAnimalIdRestTick(strategy): the rest moves on as each part's goals run out: 140 to lying down,
// lying down (unless hurt or busy) to standing, standing to whatever the animal does next.
void entityStrategyPinataAnimalIdRestTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t state = strategy->subState;
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const bool idle = GoalListEmpty(mind);
  if (state == kStateRestLie) {
    if (Flags(body)[kFlagHurt] != 0 || Flags(body)[kFlagBusy] != 0 || !idle) {
      return;
    }
    actor::actorMindInst_s* ownMind = MindThroughBody(actor);
    strategy->subState = kStateRestDone;
    actor::actorMindGoalListClear(ownMind);
    AddGoal(ownMind, actor::actorMindGoalId_GetStanding);
  } else if (state == kStateRest) {
    if (idle) {
      entityStrategyPinataAnimalIdRest_meSetSubState(strategy, kStateRestLie);
    }
  } else if (state == kStateRestDone) {
    if (idle) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
  }
}
DETIP_NATIVE(sub_8248ACE8, entityStrategyPinataAnimalIdRestTick);

// entityStrategyPinataAnimalIdRestCanDo(strategy): 0 unless the juice allows resting; then 1 for a normal or hungry
// animal with a body whose flag 80 is clear, else 1 while awake.
float entityStrategyPinataAnimalIdRestCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if ((juice->runtime.hasFlagsTo & kJuiceCanRest) == 0) {
    return 0.0f;
  }
  const uint32_t tagClass = actor->_pinata.tagClass;
  if ((tagClass == 0 || tagClass == 2) && body != nullptr && Flags(body)[kFlagTired] == 0) {
    return 1.0f;
  }
  return Flags(body)[kFlagAwake] != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824411E8, entityStrategyPinataAnimalIdRestCanDo);

// entityStrategyPinataAnimalIdRestInit(strategy): the body marked resting, then the rest state.
void entityStrategyPinataAnimalIdRestInit(entityStrategyPinataAnimalInst_s* strategy) {
  Flags(Body(strategy))[kFlagResting] = 1;
  entityStrategyPinataAnimalIdRest_meSetSubState(strategy, kStateRest);
}
DETIP_NATIVE(sub_8248ACD0, entityStrategyPinataAnimalIdRestInit);

}  // namespace detip::native::entity
