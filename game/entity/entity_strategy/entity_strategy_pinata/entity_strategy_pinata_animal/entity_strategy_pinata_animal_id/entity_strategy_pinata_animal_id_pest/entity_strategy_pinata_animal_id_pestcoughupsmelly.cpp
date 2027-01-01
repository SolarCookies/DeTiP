// entity_strategy_pinata_animal_id_pestcoughupsmelly, native: the PestCoughUpSmelly strategy: a pest coughs up a
// smelly sweet in the garden. The CoughUpSweet strategy's Tick sits here too.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/tags/ruffian_tags.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStateCoughUp = 34;
constexpr int32_t kTagSmellySweet = 1374;      // what the pest coughs up
constexpr int32_t kTagClassSweet = 35;
constexpr int32_t kGardenRegionGarden = 3;     // the region the pest must stand in
constexpr int32_t kCoughUpNone = 1;            // the body's cough up tag when it coughs nothing up

}  // namespace

// entityStrategyPinataAnimalIdCoughUpSweetTick(strategy): once the cough up goals are done, a ruffian lets its scene
// control choose; a pest counts a cough done (and may leave); then the animal picks something else to do.
void entityStrategyPinataAnimalIdCoughUpSweetTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != kStateCoughUp) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  if (!GoalListEmpty(ActorMind(actor))) {
    return;
  }
  const int32_t tag = actor->_pinata.tag;
  if (tags::IsRuffianTag(tag)) {
    scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
    return;
  }
  if (support::supportPinataTagIsPest(tag) != 0) {
    PestHarmDone(strategy, &strategy->_pestSelectBehaviour.numTimesCoughDone);
    return;
  }
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_82445FA8, entityStrategyPinataAnimalIdCoughUpSweetTick);

// entityStrategyPinataAnimalIdPestCoughUpSmellyCanDo(strategy): 1 in the garden while the garden's budget still has
// room for a smelly sweet, else 0.
float entityStrategyPinataAnimalIdPestCoughUpSmellyCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (support::supportPinataAvatarGetGardenRegionAtPosition(Actor(strategy)) == kGardenRegionGarden) {
    if (gardenBudgetGetIsTagAvailable(kTagSmellySweet, kTagClassSweet) != 0) {
      return 1.0f;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824776B0, entityStrategyPinataAnimalIdPestCoughUpSmellyCanDo);

// entityStrategyPinataAnimalIdPestCoughUpSmellyInit(strategy): the body set to cough up a smelly sweet, then stand,
// cough it up and stand again.
void entityStrategyPinataAnimalIdPestCoughUpSmellyInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = kStateCoughUp;
  body->overrideCoughUpSweetTag = kTagSmellySweet;
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionThenStand(mind, kTransitionCoughUp);
}
DETIP_NATIVE(sub_82477710, entityStrategyPinataAnimalIdPestCoughUpSmellyInit);

// entityStrategyPinataAnimalIdPestCoughUpSmellyRelease(strategy): the body no longer coughs anything up.
void entityStrategyPinataAnimalIdPestCoughUpSmellyRelease(entityStrategyPinataAnimalInst_s* strategy) {
  AnimalBody(strategy)->overrideCoughUpSweetTag = kCoughUpNone;
}
DETIP_NATIVE(sub_824777B8, entityStrategyPinataAnimalIdPestCoughUpSmellyRelease);

}  // namespace detip::native::entity
