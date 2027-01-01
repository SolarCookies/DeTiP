// entity_strategy_pinata_animal_id_animalhit, native: the AnimalHit strategy: an animal hit by another turns to face
// it, then stands and taunts before it does something else.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/pinataactor/pinataactor.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kModeTurn = 119;   // turning to face the hitter
constexpr uint32_t kModeTaunt = 138;  // standing and taunting

// The taunt: wait until standing, then the taunt transition.
void AddTauntGoals(actor::actorMindInst_s* mind) {
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  AddTransitionGoal(mind, kTransitionTaunt);
}

}  // namespace

// entityStrategyPinataAnimalIdAnimalHitIntendToDo(strategy): 1 when a random draw falls within the chance the
// animal's aggression level gives (the pinata workspace's taunt table, by level from 1; a NaN chance passes too),
// else 0.
float entityStrategyPinataAnimalIdAnimalHitIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(actor);
  const float chance = scene::scenePinataGetTauntTable(scene)[level - 1];
  if (!(RandomUnit() > chance)) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8243DD10, entityStrategyPinataAnimalIdAnimalHitIntendToDo);

// entityStrategyPinataAnimalIdAnimalHitInit(strategy): the strategy starts turning to face the hitter.
void entityStrategyPinataAnimalIdAnimalHitInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdAnimalHit_meSetMode(strategy, kModeTurn);
}
DETIP_NATIVE(sub_8243DDC0, entityStrategyPinataAnimalIdAnimalHitInit);

// entityStrategyPinataAnimalIdAnimalHitTick(strategy): once the turn's goals are done the animal taunts (frowning while
// it still turns); once the taunt is done it does something else.
void entityStrategyPinataAnimalIdAnimalHitTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t mode = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (mode == static_cast<int32_t>(kModeTurn)) {
    if (!GoalListEmpty(mind)) {
      support::supportPinataAnimalSetBlendShapesForFrown(actor);
      return;
    }
    strategy->subState = kModeTaunt;
    AddTauntGoals(ActorMind(actor));
  } else if (mode == static_cast<int32_t>(kModeTaunt)) {
    if (GoalListEmpty(mind)) {
      DoSomething(strategy);
    }
  }
}
DETIP_NATIVE(sub_8243DDC8, entityStrategyPinataAnimalIdAnimalHitTick);

// entityStrategyPinataAnimalIdAnimalHit_meSetMode(strategy, mode): the turn faces the camera avatar of the scene's shown
// cursor (its partner's when that one is driven remotely) for 3 seconds; the taunt waits until standing and taunts.
// Without a scene the original reads the cursor at guest address 0.
void entityStrategyPinataAnimalIdAnimalHit_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(mode);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (mode == kModeTurn) {
    app::appScene_s* scene = actor->scene;
    cursor::cursorInst_s* hit = nullptr;
    if (scene != nullptr) {
      hit = scene::scenePinataGetCursorShown(scene);
    }
    if (cursor::cursorInstGetRemote(hit) != 0) {
      hit = cursor::cursorInstGetPartnerCursor(hit);
    }
    avatar::avatarInst_s* hitter = cursor::cursorInstGetCameraAvatar(hit);
    constexpr float kTurnTime = 3.0f;
    support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, hitter, kTurnTime);
  } else if (mode == kModeTaunt) {
    AddTauntGoals(mind);
  }
}
DETIP_NATIVE(sub_8243DEA8, entityStrategyPinataAnimalIdAnimalHit_meSetMode);

}  // namespace detip::native::entity
