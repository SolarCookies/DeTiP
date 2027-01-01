// entity_strategy_pinata_animal_id_seedoswaitforplayertalk, native: Seedos waits in the garden for the player to talk
// to him (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedoswaitforplayertalk.cpp).

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStateLeave = 43;
constexpr uint32_t kStateWait = 102;
constexpr uint32_t kStateIdle = 151;

constexpr int32_t kStrategyIdLookForSeeds = 1205;
constexpr int32_t kStrategyIdWaitForPlayerTalk = 1208;
constexpr uint32_t kInterruptMask = 0x10000400;
constexpr uint32_t kBodyInGarden = 1139;  // body flag byte
constexpr int32_t kAttempts = 5;

constexpr float kWalkMin = 32.0f;                                  // 0x8210A9EC
constexpr float kWalkMax = 256.0f;                                 // 0x821611CC
constexpr float kWaitChance = std::bit_cast<float>(0x3F19999Au);  // 0x820CC430: 0.6
constexpr float kWaitMaxSeconds = 3.0f;                            // 0x8212B3DC
constexpr float kOwedSeed = 30.0f;                                 // 0x820E74F4

// Seedos gives up waiting: the leave state, and he tries to go home.
void Leave(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = static_cast<int32_t>(kStateLeave);
  support::supportPinataHelperTryToGoHome(strategy);
}

}  // namespace

// entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkInit(strategy): five attempts, the timer reset, boundaries
// crossed, then waiting.
void entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_seedosWaitForPlayerTalk.numWaitsLeft = kAttempts;
  strategy->idTimer = 0.0f;
  AdjustSurfaceCosts(ActorMind(actor), 1);
  entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState(strategy, kStateWait);
}
DETIP_NATIVE(sub_824942F0, entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkInit);

// entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkTick(strategy): the first interrupt while he waits makes him
// cheer at once (the first ever also owes the player a seed, 30). Walking (102) he idles once there unless he is
// outside the garden, when he walks on; idling (151) he waits out the timer, then walks again while he has attempts
// left, else goes home (43).
void entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask) == 0) {
    strategy->beingWatered = 0;
  } else if (strategy->beingWatered == 0) {
    const int32_t subState = strategy->subState;
    if (subState == static_cast<int32_t>(kStateWait) || subState == static_cast<int32_t>(kStateIdle)) {
      // Added to the head in reverse: the cheer plays first, then the wait to stand.
      auto* wait = GoalAs<actor::actorMindGoal_WaitForFlag_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_WaitForFlag));
      CopyName(wait->extra.flag, kGoalFlagSize, kBodyFlagIsStanding);
      wait->extra.value = 1;
      CopyName(GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_GoToStateUsingButtons))->extra.transitionDb, kGoalTransitionSize, kTransitionCheer);
      garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
      scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(garden);
      if (seedos->runtime.beenWatered == 0) {
        seedos->runtime.beenWatered = 1;
        SeedosOf(garden)->runtime.wateredBonusTimer = kOwedSeed;
      }
    }
    strategy->beingWatered = 1;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateLeave:
      Leave(strategy);
      return;
    case kStateWait: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState(strategy, BodyFlag(ActorBody(actor), kBodyInGarden) == 0 ? kStateWait : kStateIdle);
      return;
    }
    case kStateIdle: {
      if (std::bit_cast<uint32_t>(strategy->idTimer) != 0) {
        const float left = strategy->idTimer - actor->_timer.secs;
        strategy->idTimer = std::max(left, 0.0f);
      }
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (strategy->idTimer > 0.0f) {
        entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState(strategy, kStateIdle);
        return;
      }
      const int32_t attempts = strategy->_seedosWaitForPlayerTalk.numWaitsLeft - 1;
      strategy->_seedosWaitForPlayerTalk.numWaitsLeft = attempts;
      if (attempts > 0) {
        entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState(strategy, kStateWait);
      } else {
        Leave(strategy);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82494388, entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkTick);

// entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState(strategy, state): 102 walks to a random point 32
// to 256 away, or inside the garden looks for seeds; failing both he idles (151): a new idle time from the parameters
// once the last ran out, then a wait of 1 to 3 seconds (six times in ten) or a fidget. 43 goes home.
void entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  const auto* params = reinterpret_cast<const SeedosWaitForPlayerTalkParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdWaitForPlayerTalk));
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateLeave) {
    support::supportPinataHelperTryToGoHome(strategy);
    return;
  }
  if (state == kStateWait) {
    if (entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, kWalkMin, kWalkMax, 1, 0) != 0) {
      return;
    }
    if (BodyFlag(Body(strategy), kBodyInGarden) == 0 && entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdLookForSeeds, &strategy->_selector) != 0) {
      return;
    }
    mind = Mind(strategy);
    params = reinterpret_cast<const SeedosWaitForPlayerTalkParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdWaitForPlayerTalk));
    strategy->subState = static_cast<int32_t>(kStateIdle);
    state = kStateIdle;
  }
  if (state != kStateIdle) {
    return;
  }
  if (!(strategy->idTimer > 0.0f)) {
    const float roll = actor::RandomUnit();
    const float low = params->idleTimeMin;
    const float span = params->idleTimeMax - low;
    strategy->idTimer = low + span * roll;
  }
  if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kWaitChance) != 0) {
    AddWaitGoal(mind, 1.0f, kWaitMaxSeconds);
    return;
  }
  AddTransitionThenStand(mind, kTransitionFidget);
}
DETIP_NATIVE(sub_82494558, entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState);

}  // namespace detip::native::entity
