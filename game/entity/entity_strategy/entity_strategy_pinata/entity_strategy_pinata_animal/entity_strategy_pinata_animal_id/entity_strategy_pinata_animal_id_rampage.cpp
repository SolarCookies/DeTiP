// entity_strategy_pinata_animal_id_rampage, native: the strategy where an enraged animal rampages through the garden
// (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_rampage.cpp).

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagCalm = 16;       // +1056: set, the animal is calmed and cannot rampage
constexpr uint32_t kFlagEnraged = 23;    // +1063
constexpr uint32_t kFlagTrampling = 74;  // +1114
constexpr uint32_t kFlagTired = 80;      // +1120
constexpr uint32_t kFlagInGarden = 99;   // +1139: also the first visit

// The rampage's sub states (entityStrategyPinataAnimalIdRampage_meSetSubState).
constexpr int32_t kStateStart = 3;
constexpr int32_t kStateFight = 8;
constexpr int32_t kStateFindPosition = 55;
constexpr int32_t kStateRoam = 125;
constexpr int32_t kStateWait = 151;

constexpr uint32_t kMsgYoinkA = 160;  // an avatar taken
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;

constexpr int32_t kStrategyFight = 1141;
constexpr uint32_t kStatusAchieved = 2;  // actorMindGoal_Status_e

// The search for a target to rampage at (0x82134520): the avatars of any pinata class (0) the fight test accepts.
constexpr scene::scenePinataSearchFlags_s kRampageSearch = {0x800, 0x4, 0};
constexpr int32_t kRampageClass = 0;

constexpr float kApproachUrgency = 2.0f;    // 0x820E6F80
constexpr float kNoRadius = -1.0f;          // 0x820F5ABC
constexpr float kFirstVisitReach = 128.0f;  // 0x82161134
constexpr float kFirstVisitExtra = 45.0f;   // 0x820E74E4
constexpr float kRoamRadius = 256.0f;       // 0x821611CC
constexpr float kWaitShortest = 1.0f;       // 0x8215C734
constexpr float kWaitLongest = 2.0f;        // 0x820E6F80

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

}  // namespace

// entityStrategyPinataAnimalIdRampageTick(strategy): while the animal is enraged and in the garden the rampage runs its
// sub state: chasing the target (fight it on reaching it, else wait), the fight over (wait), finding a position and
// roaming to it (then chase again), and waiting for the mind's goals to finish. Otherwise, or without a target, the
// animal picks something else to do.
void entityStrategyPinataAnimalIdRampageTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(body->actor);
  if (Flags(body)[kFlagEnraged] == 0 || Flags(body)[kFlagInGarden] == 0) {
    DoSomething(strategy);
    return;
  }
  switch (strategy->subState) {
    case kStateStart: {
      if (strategy->_fight.wantedTarget == nullptr) {
        DoSomething(strategy);
        return;
      }
      const int32_t moved = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      if (moved == 0 && reached != 0) {
        return;
      }
      if (moved != 0 && reached != 0) {
        entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, kStateFight);
        return;
      }
      actor::actorMindGoalListClear(mind);
      entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, kStateWait);
      return;
    }

    case kStateFight:
      actor::actorMindGoalListClear(mind);
      entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, kStateWait);
      return;

    case kStateFindPosition:
      support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, strategy->generalTimer, 0);
      if (!GoalListEmpty(mind)) {
        return;
      }
      entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, mind->_goal.lastExitStatus == kStatusAchieved ? kStateRoam : kStateWait);
      return;

    case kStateRoam: {
      support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, strategy->generalTimer, 0);
      const int32_t moved = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      if (moved == 0 && reached != 0) {
        return;
      }
      entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, kStateStart);
      return;
    }

    case kStateWait:
      if (!GoalListEmpty(mind)) {
        return;
      }
      entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, kStateStart);
      return;

    default:
      return;
  }
}
DETIP_NATIVE(sub_82486FF8, entityStrategyPinataAnimalIdRampageTick);

// entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, state): the sub state kept, and set up: the approach to
// the target (finding a position when there is none), the fight with the target (unless the animal is no pest it may
// spare), finding a position, roaming through what it can break (a run at no place in particular), and a wait of 1 to
// 2.
void entityStrategyPinataAnimalIdRampage_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = state;
  switch (state) {
    case kStateStart:
      if (entityStrategyPinataAnimalIdRampage_meSetupApproach(strategy) == 0) {
        entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, kStateFindPosition);
      }
      return;

    case kStateFight: {
      // A rested (flag 80 clear) animal of tag class 0 or 2 fights only a pest.
      const uint32_t tagClass = actor->_pinata.tagClass;
      if (tagClass == 0 || tagClass == 2) {
        actor::actorBodyInst_s* body = ActorBody(actor);
        if (body != nullptr && Flags(body)[kFlagTired] == 0 && support::supportPinataTagIsPest(actor->_pinata.tag) == 0) {
          return;
        }
      }
      support::supportPinataAnimalTryToFight(Actor(strategy), strategy->_fight.wantedTarget, kStrategyFight);
      return;
    }

    case kStateFindPosition:
      meFindPosition(strategy);
      return;

    case kStateRoam: {
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      context.decel = 0;
      context.ignoreCloseEnoughCheck = 1;
      meMoveToPosition(&context, nullptr);
      support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, strategy->generalTimer, 0);
      return;
    }

    case kStateWait:
      AddWaitGoal(ActorMind(actor), kWaitShortest, kWaitLongest);
      return;

    default:
      return;
  }
}
DETIP_NATIVE(sub_824873F8, entityStrategyPinataAnimalIdRampage_meSetSubState);

// entityStrategyPinataAnimalIdRampage_meSetupApproach(strategy): the closest avatar the animal can fight becomes the
// rampage target, and the animal runs at it (walking or running, decelerating not, in garden region 3). 1 when there
// is a target.
int32_t entityStrategyPinataAnimalIdRampage_meSetupApproach(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  float distance = 0.0f;
  avatar::avatarInst_s* target = scene::meFindClose(actor->scene, actor, nullptr, 1, scene::meMatchPinataClass, &kRampageClass, &kRampageSearch, 0, 0.0f, &distance, 1, scene::meIsCanFightCallback, actor, nullptr);
  strategy->_fight.wantedTarget = target;
  if (target != nullptr) {
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.moveMask = 3;
    context.urgency = kApproachUrgency;
    context.decel = 0;
    context.radiusThreshold = kNoRadius;
    context.forceGardenRegion = 3;
    entityStrategyPinataAnimalMoveToActorX(&context, target);
  }
  return strategy->_fight.wantedTarget != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_824877E0, entityStrategyPinataAnimalIdRampage_meSetupApproach);

// meFindPosition(strategy): the animal gets standing and roams: on its first visit it generates a random destination
// within its reach (up to 128) and 45 more, else it moves to a random point within 256; either way the obstacles it
// can break through on the way are ignored, and the radius is kept as the rampage timer.
void meFindPosition(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  avatar::avatarInst_s* actor = mind->actor;
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float reach = body->actor->scale.z * body->radius;
  if (Flags(body)[kFlagInGarden] != 0) {
    const float least = std::min(reach, kFirstVisitReach);
    const float most = least + kFirstVisitExtra;
    strategy->generalTimer = most;
    support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, most, 0);
    auto* goal = GoalAs<actor::actorMindGoal_GenerateRandomDestination_s>(actorMindGoalAdd(mind, actor::actorMindGoalId_GenerateRandomDestination));
    goal->extra.distMin = least;
    goal->extra.distMax = most;
    goal->extra.relativeToSetupPosition = 0;
    return;
  }
  strategy->generalTimer = kRoamRadius;
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, kRoamRadius, 0);
  entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, 0.0f, kRoamRadius, 1, 0);
}
DETIP_NATIVE(sub_824878E8, meFindPosition);

// entityStrategyPinataAnimalIdRampageCanDo(strategy): 1 for an enraged animal that is not calmed, else 0.
float entityStrategyPinataAnimalIdRampageCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  uint8_t* flags = Flags(Body(strategy));
  return (flags[kFlagEnraged] != 0 && flags[kFlagCalm] == 0) ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82486F78, entityStrategyPinataAnimalIdRampageCanDo);

// entityStrategyPinataAnimalIdRampageInit(strategy): the hit count and timer reset, the body tramples, then the start
// state.
void entityStrategyPinataAnimalIdRampageInit(entityStrategyPinataAnimalInst_s* strategy) {
  pinataactor::PinataActorOf(Actor(strategy))->rampageHits = 0;
  actor::actorBodyInst_s* body = Body(strategy);
  strategy->generalTimer = 0.0f;
  Flags(body)[kFlagTrampling] = 1;
  entityStrategyPinataAnimalIdRampage_meSetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_82486FB0, entityStrategyPinataAnimalIdRampageInit);

// entityStrategyPinataAnimalIdRampageMessage(strategy, msg): a yoink of the rampage target forgets it.
void entityStrategyPinataAnimalIdRampageMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgYoinkA && msg->id != kMsgYoinkB && msg->id != kMsgYoinkC) {
    return;
  }
  if (reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar == strategy->_fight.wantedTarget) {
    strategy->_fight.wantedTarget = nullptr;
  }
}
DETIP_NATIVE(sub_824873B0, entityStrategyPinataAnimalIdRampageMessage);

}  // namespace detip::native::entity
