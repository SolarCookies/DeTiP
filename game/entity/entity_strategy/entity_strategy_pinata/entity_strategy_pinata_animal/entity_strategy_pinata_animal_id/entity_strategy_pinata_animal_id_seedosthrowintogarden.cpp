// entity_strategy_pinata_animal_id_seedosthrowintogarden, native: Seedos throws the seeds he was asked for into the
// garden (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedosthrowintogarden.cpp).

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/generator/generator.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStateGoHome = 95;
constexpr uint32_t kStateThrow = 102;  // walking to the perimeter to throw from
constexpr uint32_t kStateThrowOne = 134;
constexpr uint32_t kStatePause = 151;
constexpr uint32_t kInterrupts = 0x10000080;  // the interrupts the throw answers
constexpr int32_t kNoSeed = 1;                // the seed tag generatorSeedGeneratorGetSeedTag gives for none

constexpr ml::mlVec kGardenCentre = {0.0f, 0.0f, 0.0f};  // 0x820EB760: the point he turns to

constexpr float kPauseMin = 2.0f;  // 0x820E6F80
constexpr float kPauseMax = 4.0f;  // 0x8216118C

}  // namespace

// entityStrategyPinataAnimalIdSeedosThrowIntoGardenInit(strategy): the garden's seed request taken, boundaries not
// crossed, then the throw.
void entityStrategyPinataAnimalIdSeedosThrowIntoGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(pinataactor::PinataActorOf(actor)->juice.garden);
  const int32_t seeds = seedos->runtime.weedsBanked;
  seedos->runtime.weedsBanked = 0;
  strategy->_seedosThrowWeeds.numWeedSeeds = seeds;
  AdjustSurfaceCosts(ActorMind(actor), 0);
  entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(strategy, kStateThrow);
}
DETIP_NATIVE(sub_82493748, entityStrategyPinataAnimalIdSeedosThrowIntoGardenInit);

// entityStrategyPinataAnimalIdSeedosThrowIntoGardenTick(strategy): Seedos walks to the perimeter (again when an
// interrupt cut the walk), throws one seed his player's seed generator picks into the garden per throw, pauses, and
// after the last seed goes home.
void entityStrategyPinataAnimalIdSeedosThrowIntoGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterrupts);
  const int32_t state = strategy->subState;
  if (state == static_cast<int32_t>(kStateThrow)) {
    uint32_t reachedWord = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reachedWord) == 0) {
      if (interrupted != 0) {
        entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(strategy, kStateThrow);
      }
      return;
    }
    const bool reached = interrupted == 0 && reachedWord != 0;
    entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(strategy, reached ? kStateThrowOne : kStateThrow);
    return;
  }
  if (state == static_cast<int32_t>(kStateThrowOne)) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    player::playerInst_s* player = SeedPlayer();
    const int32_t points = player::playerInstGetPointsBlock(player) != 0 ? static_cast<int32_t>(player::playerInstGetPoints(player)) : 0;
    const int32_t tag = generator::generatorSeedGeneratorGetSeedTag(garden, points, 1);
    if (tag != kNoSeed) {
      support::supportPinataAvatarSeedThrowIntoGarden(tag, actor);
    }
    const int32_t left = strategy->_seedosThrowWeeds.numWeedSeeds - 1;
    strategy->_seedosThrowWeeds.numWeedSeeds = left;
    entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(strategy, left > 0 ? kStatePause : kStateGoHome);
    return;
  }
  if (state == static_cast<int32_t>(kStatePause) && GoalListEmpty(mind)) {
    entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(strategy, kStateThrowOne);
  }
}
DETIP_NATIVE(sub_824937E0, entityStrategyPinataAnimalIdSeedosThrowIntoGardenTick);

// entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(strategy, state): going home tries to; the walk to
// the perimeter turns him to the garden's centre (no walk: he goes home); a throw plays the throw transition until he
// stands; a pause waits 2 to 4 seconds.
void entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateGoHome:
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    case kStateThrow:
      if (entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(strategy) == 0) {
        strategy->subState = static_cast<int32_t>(kStateGoHome);
        support::supportPinataHelperTryToGoHome(strategy);
        return;
      }
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &kGardenCentre, 0);
      return;
    case kStateThrowOne:
      AddTransitionThenStand(mind, kTransitionThrow);
      return;
    case kStatePause:
      AddWaitGoal(mind, kPauseMin, kPauseMax);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82493950, entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState);

}  // namespace detip::native::entity
