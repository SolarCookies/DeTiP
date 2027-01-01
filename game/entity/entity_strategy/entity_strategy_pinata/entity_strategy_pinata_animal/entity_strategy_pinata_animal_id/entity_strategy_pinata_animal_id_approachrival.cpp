// entity_strategy_pinata_animal_id_approachrival, native: the ApproachRival strategy: an animal walks up to a rival.

#include <algorithm>

#include "core/native.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdApproachRival = 1053;
constexpr int32_t kStrategyIdFight = 1141;

constexpr uint32_t kSubStateApproach = 3;
constexpr uint32_t kSubStateFight = 4;
constexpr uint32_t kSubStateGiveUp = 17;
constexpr uint32_t kSubStateLost = 40;
constexpr uint32_t kSubStateTooFar = 43;
constexpr uint32_t kSubStateScout = 127;
constexpr uint32_t kSubStateTaunt = 138;

constexpr uint32_t kBodyApproaching = 1114;  // body flag: set while it walks up to the rival
constexpr float kApproachRange = 128.0f;

// The scout's state for finding the rival again around a point, with blockage criteria kind (0 or 2), the range as
// its attempts and an urgency of 1 (stage 1 names the fields flags, kind, range, time and point).
void SetUpScout(entityStrategyPinataAnimalInst_s* strategy, int32_t kind, uint32_t range, const ml::mlVec& point) {
  entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
  scout.urgency = 1.0f;
  scout.blockageCriteria = kind;
  scout.mode = 0;
  scout.attemptsRemaining = static_cast<int32_t>(range);
  scout.destinationWp = point;
}

}  // namespace

// entityStrategyPinataAnimalIdApproachRivalIntendToDo(strategy): 1 when the body has a rival (kept as the next
// target), else 0.
float entityStrategyPinataAnimalIdApproachRivalIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* rival = AnimalBody(strategy)->rivalTarget;
  strategy->_next.target = rival;
  if (rival != nullptr && cheats::cheatsNoFights()) {  // native only: the cheat No Fights (game/cheats)
    return 0.0f;
  }
  return rival != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8243F008, entityStrategyPinataAnimalIdApproachRivalIntendToDo);

// entityStrategyPinataAnimalIdApproachRivalInit(strategy): the actor's rampage hits and the scout's mode cleared, the
// approach starts (sub state 138), 5 seconds on the general timer.
void entityStrategyPinataAnimalIdApproachRivalInit(entityStrategyPinataAnimalInst_s* strategy) {
  pinataactor::PinataActorOf(Actor(strategy))->rampageHits = 0;
  strategy->_scout.mode = 0;
  entityStrategyPinataAnimalIdApproachRival_meSetSubState(strategy, kSubStateTaunt);
  strategy->generalTimer = 5.0f;
}
DETIP_NATIVE(sub_8243F038, entityStrategyPinataAnimalIdApproachRivalInit);

// entityStrategyPinataAnimalIdApproachRivalRelease(strategy): the body's +1114 flag cleared, reluctant surfaces avoided
// again, and the strategy blocked for 10 seconds.
void entityStrategyPinataAnimalIdApproachRivalRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  BodyFlag(actor, kBodyApproaching) = 0;
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 0);
  constexpr float kBlockTime = 10.0f;
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdApproachRival, kBlockTime);
}
DETIP_NATIVE(sub_8243F088, entityStrategyPinataAnimalIdApproachRivalRelease);

// entityStrategyPinataAnimalIdApproachRivalMessage(strategy, msg): the rival going away (160, 316, 317, the avatar at
// +4) ends the approach (sub state 17).
void entityStrategyPinataAnimalIdApproachRivalMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  struct Msg {
    obj::objMsg_s header;
    Ptr<avatar::avatarInst_s> avatar;
  };
  const int32_t id = static_cast<int32_t>(msg->id);
  if (id != 160 && id != 316 && id != 317) {
    return;
  }
  if (strategy->_now.target != actor::AsMsg<Msg>(msg)->avatar) {
    return;
  }
  entityStrategyPinataAnimalIdApproachRival_meSetSubState(strategy, kSubStateGiveUp);
  strategy->_now.target = nullptr;
}
DETIP_NATIVE(sub_8243F468, entityStrategyPinataAnimalIdApproachRivalMessage);

// meBeginApproachAnimal(strategy, target): the animal walks up to target (crossing reluctant surfaces, breaking through
// what it can within 128 of it). The move's result, 0 without a target.
static uint32_t meBeginApproachAnimal(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (target == nullptr) {
    return 0;
  }
  const float distance = avatar::avatarPosGetDistanceToAvatar(actor, target);
  const float reach = std::min(distance, kApproachRange);
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, reach, 0);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy)->moveMask = 3;
  return static_cast<uint32_t>(entityStrategyPinataAnimalMoveToActorX(&move, target));
}
DETIP_NATIVE(sub_8243FA10, meBeginApproachAnimal);

// entityStrategyPinataAnimalIdApproachRivalTick(strategy): in 3 the animal walks up to the rival (breaking through what
// it can within 128 of it), then fights (4) or scouts for it (127) when it got lost; the scout finds it (40) or gives
// up (17). The taunt (138) goes on to the approach, and the give ups (17, 43) pick something else, once the mind's
// goals are done.
void entityStrategyPinataAnimalIdApproachRivalTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateApproach: {
      const float distance = avatar::avatarPosGetDistanceToAvatar(actor, strategy->_now.target);
      const float reach = std::min(distance, kApproachRange);
      support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, reach, 0);
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      BodyFlag(actor, kBodyApproaching) = 0;
      entityStrategyPinataAnimalIdApproachRival_meSetSubState(strategy, result != 0 ? kSubStateFight : kSubStateScout);
      return;
    }
    case kSubStateScout:
      if (entityStrategyPinataAnimalScoutTick(strategy, &result) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdApproachRival_meSetSubState(strategy, result != 0 ? kSubStateLost : kSubStateGiveUp);
      return;
    case kSubStateLost:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdApproachRival_meSetSubState(strategy, kSubStateTaunt);
      }
      return;
    case kSubStateTaunt:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdApproachRival_meSetSubState(strategy, kSubStateApproach);
      }
      return;
    case kSubStateGiveUp:
    case kSubStateTooFar:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8243F0E8, entityStrategyPinataAnimalIdApproachRivalTick);

// entityStrategyPinataAnimalIdApproachRival_meSetSubState(strategy, subState): the approach (3) walks up to a rival
// within 128 (else 43), or scouts (127) when it cannot; the fight (4) tries to fight a normal rival or attack a hungry
// one (else 17); the scout (127) looks around a safe spot in front of the rival with the range of the animal's
// aggression (else 17); the taunt (138) faces the rival and taunts; the give ups (17, 40) are a disappointed stand. A
// sub state that leads to another sets that one in turn, as the original loops.
void entityStrategyPinataAnimalIdApproachRival_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  for (;;) {
    uint32_t next = kSubStateGiveUp;
    switch (subState) {
      case kSubStateApproach: {
        actor::actorBodyInst_s* body = ActorBody(actor);
        const float distance = avatar::avatarPosGetDistanceToAvatar(actor, strategy->_now.target);
        if (!(distance < kApproachRange)) {
          next = kSubStateTooFar;
          break;
        }
        BodyFlag(body, kBodyApproaching) = 1;
        if (meBeginApproachAnimal(strategy, strategy->_now.target) != 0) {
          return;
        }
        next = kSubStateScout;
        BodyFlag(body, kBodyApproaching) = 0;
        break;
      }
      case kSubStateFight: {
        avatar::avatarInst_s* rival = strategy->_now.target;
        const uint32_t state = rival->_pinata.tagClass;
        if (state == 0) {
          if (support::supportPinataAnimalTryToFight(actor, rival, kStrategyIdFight) != 0) {
            return;
          }
        } else if (state == 2) {
          if (support::supportPinataActorTryToAttack(actor, rival, kStrategyIdFight, 0) != 0) {
            return;
          }
        }
        break;
      }
      case kSubStateScout: {
        actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
        const float reach = body->actor->scale.z * body->radius * 2.0f;
        ml::mlVec pos;
        if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, nullptr, strategy->_now.target, 1, 0, 0.0f, reach) == 0) {
          break;
        }
        const int32_t aggression = pinataactor::pinataactorStatsGetAggressionLevel(Actor(strategy));
        const uint32_t range = strategy->_table.aggressionScouts[aggression];
        SetUpScout(strategy, 0, range, pos);
        if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
          return;
        }
        SetUpScout(strategy, 2, range, pos);
        if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
          return;
        }
        break;
      }
      case kSubStateTaunt:
        actor::actorMindGoalListClear(mind);
        AddGoal(mind, actor::actorMindGoalId_GetStanding);
        support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_now.target, 1.0f);
        AddTransitionGoal(mind, kTransitionTaunt);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      case kSubStateGiveUp:
      case kSubStateLost:
        AddGoal(mind, actor::actorMindGoalId_GetStanding);
        AddTransitionGoal(mind, kTransitionDisappoint);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      default:
        return;
    }
    subState = next;
    actor = Actor(strategy);
    mind = ActorMind(actor);
    strategy->subState = static_cast<int32_t>(subState);
  }
}
DETIP_NATIVE(sub_8243F540, entityStrategyPinataAnimalIdApproachRival_meSetSubState);

}  // namespace detip::native::entity
