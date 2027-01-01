// entity_strategy_pinata_animal_id_seedosthrowweeds, native: Seedos throws the weed seeds the garden asked for: he
// walks to a random point in the garden, throws one weed seed there, and after the last one laughs at the camera and
// goes home (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedosthrowweeds.cpp).

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/generator/generator.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kInterruptedFlag = 8;  // in the unhandled interrupts' first mask: the strategy was interrupted
constexpr uint32_t kBodyInGarden = 1139;  // body flag byte
constexpr int32_t kNoSeed = 1;

constexpr uint32_t kStateWalk = 3;
constexpr uint32_t kStateDone = 43;
constexpr uint32_t kStateThrow = 134;
constexpr uint32_t kStateLaugh = 138;

constexpr float kWalkMin = 64.0f;   // 0x821613F0
constexpr float kWalkMax = 512.0f;  // 0x821612C4

// A walk to a random point of the garden, anywhere when Seedos is outside it; 0 when there is none.
uint32_t WalkToRandomPoint(entityStrategyPinataAnimalInst_s* strategy) {
  const uint32_t outside = BodyFlag(Body(strategy), kBodyInGarden) == 0 ? 1u : 0u;
  return entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, kWalkMin, kWalkMax, outside, 0);
}

// Walking on: the walk sub state, done when no point is left to walk to.
void WalkOn(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = static_cast<int32_t>(kStateWalk);
  if (WalkToRandomPoint(strategy) == 0) {
    entityStrategyPinataAnimalIdSeedosThrowWeeds_meSetSubState(strategy, kStateDone);
  }
}

// The laugh: a turn to the camera, then the laugh transition.
void AddLaughGoals(actor::actorMindInst_s* mind) {
  ml::mlVec camera;
  cam::camMainGetPos(&camera);
  actor::actorMindGoalListClear(mind);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
  AddTransitionGoal(mind, kTransitionLaugh);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

}  // namespace

// entityStrategyPinataAnimalIdSeedosThrowWeedsInit(strategy): the weed seeds asked for counted, the seed picked by the
// player's seed generator and its assets loaded, boundaries crossed, then the walk to the first point (none: done).
void entityStrategyPinataAnimalIdSeedosThrowWeedsInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
  strategy->_seedosThrowWeeds.numWeedSeeds = SeedosOf(garden)->runtime.weedsToThrow;
  player::playerInst_s* player = SeedPlayer();
  const int32_t points = player::playerInstGetPointsBlock(player) != 0 ? static_cast<int32_t>(player::playerInstGetPoints(player)) : 0;
  const int32_t seedTag = generator::generatorSeedGeneratorGetSeedTag(garden, points, 1);
  strategy->_seedosThrowSeed.seedTag = seedTag;
  char name[128];
  uint8_t aid[8];
  stats::statsCommonGetStatsAidFromTag(seedTag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadUnit_s* unit = &strategy->propLoadUnit.unit;
  asset::assetDbPackageManagerInitLoadUnit(unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0, 1);
  AdjustSurfaceCosts(ActorMind(actor), 1);
  WalkOn(strategy);
}
DETIP_NATIVE(sub_82493B58, entityStrategyPinataAnimalIdSeedosThrowWeedsInit);

// entityStrategyPinataAnimalIdSeedosThrowWeedsTick(strategy): an interrupted throw hands the weed seeds left back to
// the garden as banked weeds. Else: at a point Seedos throws (or walks on when the walk failed); after a throw (once
// the seed's assets are in) the seed is made and he walks on until none is left, then laughs; after the laugh, and
// when done, he goes home.
void entityStrategyPinataAnimalIdSeedosThrowWeedsTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
  if ((strategy->_interrupt.unhandledInterruptMask.subMasks[0] & kInterruptedFlag) != 0) {
    scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(garden);
    seedos->runtime.weedsBanked += seedos->runtime.weedsToThrow;
    SeedosOf(garden)->runtime.weedsToThrow = 0;
    SeedosOf(garden)->runtime.weedsInterrupted = 1;
    return;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateWalk: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached == 0) {
        WalkOn(strategy);
        return;
      }
      actor::actorMindInst_s* throwMind = Mind(strategy);
      strategy->subState = static_cast<int32_t>(kStateThrow);
      AddTransitionGoal(throwMind, kTransitionThrow);
      AddWaitForBodyFlag(throwMind, kBodyFlagIsStanding, 1);
      return;
    }
    case kStateThrow: {
      if (!GoalListEmpty(mind) || asset::assetDbPackageManagerIsUnitLoaded(&strategy->propLoadUnit.unit) == 0) {
        return;
      }
      support::supportPinataMsg_Send_ActorInteruptDastardos(actor, 0.0f);
      const int32_t seedTag = strategy->_seedosThrowSeed.seedTag;
      if (seedTag != kNoSeed) {
        support::supportPinataAvatarSeedCreateFromHelper(seedTag, actor);
        scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(garden);
        --seedos->runtime.weedsToThrow;
      }
      const int32_t left = strategy->_seedosThrowWeeds.numWeedSeeds - 1;
      strategy->_seedosThrowWeeds.numWeedSeeds = left;
      if (left > 0) {
        WalkOn(strategy);
        return;
      }
      actor::actorMindInst_s* laughMind = Mind(strategy);
      strategy->subState = static_cast<int32_t>(kStateLaugh);
      AddLaughGoals(laughMind);
      return;
    }
    case kStateLaugh:
      if (GoalListEmpty(mind)) {
        support::supportPinataHelperTryToGoHome(strategy);
      }
      return;
    case kStateDone:
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82493CB8, entityStrategyPinataAnimalIdSeedosThrowWeedsTick);

// entityStrategyPinataAnimalIdSeedosThrowWeeds_meSetSubState(strategy, state): walking starts the walk to a random
// point (none: done); throwing plays the throw, laughing turns to the camera and laughs, each until standing.
void entityStrategyPinataAnimalIdSeedosThrowWeeds_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateWalk) {
    if (WalkToRandomPoint(strategy) == 0) {
      strategy->subState = static_cast<int32_t>(kStateDone);
    }
    return;
  }
  if (state == kStateThrow) {
    AddTransitionGoal(mind, kTransitionThrow);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  } else if (state == kStateLaugh) {
    AddLaughGoals(mind);
  }
}
DETIP_NATIVE(sub_824941B8, entityStrategyPinataAnimalIdSeedosThrowWeeds_meSetSubState);

}  // namespace detip::native::entity
