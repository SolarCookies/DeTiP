// entity_strategy_pinata_animal_id_plantseed, native: the strategy that has an animal plant a seed it carries.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr uint32_t kJuiceCannotPlant = 0x80;  // in the juice's flags (+540, its runtime hasFlagsTo)
constexpr int32_t kSearchClass = 28;

constexpr int32_t kStateStart = 3;
constexpr int32_t kStateGiveUp = 40;
constexpr int32_t kStateDone = 105;
constexpr int32_t kStatePlant = 128;

// The body's flag bit 50 (IsStanding): byte 6 of its flag bits, bit 0x4.
bool BodyIsStanding(actor::actorBodyInst_s* body) {
  return (static_cast<uint8_t*>(body->_flag.bitArray.base)[6] & 0x4u) != 0;
}

// entityStrategyPinataAnimalIdPlantSeed_meSetSubState(strategy, actor, body, state): walking (3) to the front of the
// seed, standing (105) when it cannot; giving up (40) looks disappointed; planting (128) tells the seed to plant itself,
// forgets it and waits 1 to 2 seconds.
void entityStrategyPinataAnimalIdPlantSeed_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, int32_t state) {
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = state;
  switch (state) {
    case kStateStart:
      if (support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, strategy->_now.target, 1, 1, 1, nullptr) != 0) {
        return;
      }
      mind = ActorMind(actor);
      strategy->subState = kStateDone;
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateGiveUp:
      AddTransitionGoal(mind, kTransitionDisappoint);
      return;
    case kStateDone:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStatePlant: {
      actor::actorMindInst_s* waitMind = ActorMind(actor);
      entityAvatarPinataSeedSetActionPlant(strategy->_now.target);
      strategy->_now.target = nullptr;
      AddWaitGoal(waitMind, 1.0f, 2.0f);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82481CD0, entityStrategyPinataAnimalIdPlantSeed_meSetSubState);

}  // namespace

// entityStrategyPinataAnimalIdPlantSeedCanDo(strategy): 1 unless the actor's juice forbids planting, else 0.
float entityStrategyPinataAnimalIdPlantSeedCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return (JuiceOf(Actor(strategy))->runtime.hasFlagsTo & kJuiceCannotPlant) != 0 ? 0.0f : 1.0f;
}
DETIP_NATIVE(sub_82481FF0, entityStrategyPinataAnimalIdPlantSeedCanDo);

// entityStrategyPinataAnimalIdPlantSeedIntendToDo(strategy): 1 when a free seed (class 28) is close (it becomes the
// target, the strategy's _next target), else 0.
float entityStrategyPinataAnimalIdPlantSeedIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  // The search's parameter blocks: {class 28, ?} and the flags {1, 0, 0}. The original also hands meFindClose the
  // address of the first block's second word as its r10 argument, which meFindClose never reads; 0 goes.
  const int32_t match[2] = {kSearchClass, 0};
  const scene::scenePinataSearchFlags_s classes = {1, 0, 0};
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* found = scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, match, &classes, 0, 0.0f, nullptr, 1, scene::scenePinataSearchIsFree, nullptr, nullptr);
  if (found == nullptr) {
    return 0.0f;
  }
  strategy->_next.target = found;
  return 1.0f;
}
DETIP_NATIVE(sub_82482020, entityStrategyPinataAnimalIdPlantSeedIntendToDo);

// entityStrategyPinataAnimalIdPlantSeedInit(strategy): the start state.
void entityStrategyPinataAnimalIdPlantSeedInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalIdPlantSeed_meSetSubState(strategy, actor, ActorBody(actor), kStateStart);
}
DETIP_NATIVE(sub_824820E0, entityStrategyPinataAnimalIdPlantSeedInit);

// entityStrategyPinataAnimalIdPlantSeedTick(strategy): walking to the spot (3) the animal plants (128) when it has a
// spot (its _now target) or gives up (40), and picks something else when the move failed; planting ends (105) once
// its goals ran out; given up or done, it picks something else once its body stands (flag bit 50).
void entityStrategyPinataAnimalIdPlantSeedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  // Retail quirk: the move's result word is read even when the move tick did not write it; natively it starts at 0.
  uint32_t result = 0;
  switch (strategy->subState) {
    case kStateStart:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        entityStrategyPinataAnimalIdPlantSeed_meSetSubState(strategy, actor, body, strategy->_now.target != nullptr ? kStatePlant : kStateGiveUp);
        return;
      }
      if (result == 0) {
        DoSomething(strategy);
      }
      return;
    case kStateGiveUp:
    case kStateDone:
      if (BodyIsStanding(body)) {
        DoSomething(strategy);
      }
      return;
    case kStatePlant:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPlantSeed_meSetSubState(strategy, actor, body, kStateDone);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824820F0, entityStrategyPinataAnimalIdPlantSeedTick);

}  // namespace detip::native::entity
