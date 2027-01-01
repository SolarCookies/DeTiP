// entity_strategy_pinata_animal_id_cheered, native: the Cheered strategy: an animal the player cheers cheers back.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateCheer = 24;
constexpr int32_t kSubStateDone = 160;
constexpr int32_t kSubStateDoneLast = 161;
constexpr uint32_t kBodyIsFlying = 1062;   // body flag: the body is in the air
constexpr uint32_t kBodyCheered = 1057;    // body flag
constexpr int32_t kLandFlyRegion = 3;
constexpr float kLandSeconds = 60.0f;
constexpr float kTurnSeconds = 2.0f;

}  // namespace

// entityStrategyPinataAnimalIdCheered_meSetSubState(strategy, subState): the cheer clears the goals, lands a flying
// animal, turns it to whoever cheered and plays the cheer transition before it stands; the done states stand quickly.
void entityStrategyPinataAnimalIdCheered_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  const int32_t state = static_cast<int32_t>(subState);
  if (state == kSubStateCheer) {
    actor::actorMindGoalListClear(mind);
    if (BodyFlag(body, kBodyIsFlying) != 0) {
      auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
      land->extra.runOnlyIfLastGoalFailed = 0;
      land->extra.canLandOnReluctantSurface = 0;
      land->extra._common.flyRegion = kLandFlyRegion;
      land->extra.timeOutTimer = kLandSeconds;
    }
    avatar::avatarInst_s* cheerer = reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->cheerTarget;
    if (cheerer != nullptr) {
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, cheerer, kTurnSeconds);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
    }
    AddTransitionGoal(mind, kTransitionCheer);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
  } else if (state >= kSubStateDone && state <= kSubStateDoneLast) {
    support::supportPinataActorStrategyStandQuick(strategy);
  }
}
DETIP_NATIVE(sub_824441F0, entityStrategyPinataAnimalIdCheered_meSetSubState);

// entityStrategyPinataAnimalIdCheeredInit(strategy): the body's +1057 flag cleared; the cheer starts.
void entityStrategyPinataAnimalIdCheeredInit(entityStrategyPinataAnimalInst_s* strategy) {
  BodyFlag(Actor(strategy), kBodyCheered) = 0;
  entityStrategyPinataAnimalIdCheered_meSetSubState(strategy, kSubStateCheer);
}
DETIP_NATIVE(sub_82444318, entityStrategyPinataAnimalIdCheeredInit);

// entityStrategyPinataAnimalIdCheeredTick(strategy): after the cheer the animal stands quickly, then it does
// something else.
void entityStrategyPinataAnimalIdCheeredTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  if (subState == kSubStateCheer) {
    if (GoalListEmpty(mind)) {
      strategy->subState = kSubStateDone;
      support::supportPinataActorStrategyStandQuick(strategy);
    }
  } else if (subState == kSubStateDone) {
    if (GoalListEmpty(mind)) {
      DoSomething(strategy);
    }
  }
}
DETIP_NATIVE(sub_82444330, entityStrategyPinataAnimalIdCheeredTick);

}  // namespace detip::native::entity
