// entity_strategy_pinata_animal_id_pestburrow, native: the pest that burrows into the ground, with the produce filter
// of the produce breaking pest.

#include "core/native.h"
#include "game/budget/budget.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStateCelebrate = 24;
constexpr int32_t kStateDig = 33;

// Produce tags.
constexpr int32_t kTagProduceOnPlant = 694;   // breakable unless the searcher (search +0) is tag 146
constexpr int32_t kTagProduceA = 699;         // never breakable
constexpr int32_t kTagProduceB = 719;
constexpr int32_t kTagSearcherSpared = 146;

// What the pest digs: a hole, tag 699, of budget kind 25.
constexpr int32_t kTagHole = 699;
constexpr int32_t kBudgetKindHole = 25;

// The search for a hole already near the pest: within 10 (the third float of 0x8210A9EC), no search flags (the three
// zero words at 0x820DA08C).
constexpr float kHoleSearchRadius = 10.0f;
constexpr scene::scenePinataSearchFlags_s kHoleSearchFlags = {0, 0, 0};

// Whether the garden budget has room for one more hole. The burrowing pest inlines gardenBudgetGetIsTagAvailable for
// the hole here (budget::CheckTag runs its rules); the refusal is recorded when it does not fit.
bool BudgetHasRoomForHole() {
  return budget::CheckTag(kTagHole, kBudgetKindHole, budget::CheckFrom::kTagAvailable) != 0;
}

// entityStrategyPinataAnimalIdPestBurrow_meSetSubState(strategy, state) (stage 1 meSetSubState): digging plays the dig
// transition, the celebration cheers.
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = state;
  if (state == kStateCelebrate) {
    AddCheerGoals(mind);
  } else if (state == kStateDig) {
    AddTransitionThenStand(mind, kTransitionDig);
  }
}
DETIP_NATIVE(sub_82477568, meSetSubState);

}  // namespace

// entityStrategyPinataAnimalIdPestBreakProduce_meIsValidCallback(search, avatar) (stage 1 meIsValidProduceCallback;
// the produce breaking pest's item filter): anything but tags 699 and 719, and tag 694 unless the searching actor is
// tag 146.
int32_t entityStrategyPinataAnimalIdPestBreakProduce_meIsValidCallback(void* search, avatar::avatarInst_s* avatar) {
  const int32_t tag = avatar->_pinata.tag;
  if (tag == kTagProduceOnPlant) {
    if (search == nullptr) {
      return 1;
    }
    avatar::avatarInst_s* searcher = *static_cast<avatar::avatarInst_s**>(search);
    if (searcher == nullptr) {
      return 1;
    }
    return searcher->_pinata.tag == kTagSearcherSpared ? 0 : 1;
  }
  if (tag == kTagProduceA || tag == kTagProduceB) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82476DC0, entityStrategyPinataAnimalIdPestBreakProduce_meIsValidCallback);

// entityStrategyPinataAnimalIdPestBurrowInit(strategy): dig in, then stand.
void entityStrategyPinataAnimalIdPestBurrowInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = kStateDig;
  AddTransitionThenStand(mind, kTransitionDig);
}
DETIP_NATIVE(sub_824770C8, entityStrategyPinataAnimalIdPestBurrowInit);

// entityStrategyPinataAnimalIdPestBurrowIntendToDo(strategy): 1 when there is no hole within 10 of the pest and the
// garden budget has room for one more, else 0.
float entityStrategyPinataAnimalIdPestBurrowIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (scene::scenePinataSearchFindClosestPinataTag(actor->scene, actor, nullptr, kTagHole, 0, nullptr, &kHoleSearchFlags, 0, kHoleSearchRadius) != nullptr || !BudgetHasRoomForHole()) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82476E10, entityStrategyPinataAnimalIdPestBurrowIntendToDo);

// entityStrategyPinataAnimalIdPestBurrowTick(strategy): once dug in, a hole is made where the pest stands when the
// budget has room, and the pest celebrates; after the celebration its harm is done (the item list dropped first).
void entityStrategyPinataAnimalIdPestBurrowTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t state = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (state == kStateCelebrate) {
    if (GoalListEmpty(mind)) {
      DropItemList(strategy);
      PestHarmDone(strategy, &strategy->_pestSelectBehaviour.numTimesBadBehaviourDone);
    }
    return;
  }
  if (state != kStateDig || !GoalListEmpty(mind)) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  if (BudgetHasRoomForHole()) {
    // The original leaves two of the spawn's word arguments as whatever its registers held; the spawn overwrites them
    // before it reads them.
    spawn::spawn_supportPinataCreateGeneralEx(actor->scene, &pos, nullptr, kTagHole, 0u, 0, 1.0f, 1.0f);
  }
  meSetSubState(strategy, kStateCelebrate);
}
DETIP_NATIVE(sub_82477158, entityStrategyPinataAnimalIdPestBurrowTick);

}  // namespace detip::native::entity
