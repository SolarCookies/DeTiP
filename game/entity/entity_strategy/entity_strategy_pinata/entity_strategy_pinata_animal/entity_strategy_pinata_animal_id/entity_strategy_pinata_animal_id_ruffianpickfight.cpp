// entity_strategy_pinata_animal_id_ruffianpickfight, native: the strategy where a ruffian picks a fight in the garden
// (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_ruffianpickfight.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kRuffianFighter = 1;
constexpr int32_t kGardenRegionGarden = 3;
constexpr int32_t kStateHeadToTarget = 3;
constexpr int32_t kStateFighting = 8;
constexpr int32_t kStateNoTarget = 43;
constexpr int32_t kStateStart = 100;
constexpr int32_t kStrategyIdFight = 1141;
constexpr uint32_t kStrategyIdPickFight = 1195;

constexpr float kMoveUrgency = 1.5f;        // 0x820F5AA8
constexpr float kNoRadiusThreshold = -1.0f; // 0x820F5ABC
constexpr float kTurnSeconds = 5.0f;        // 0x820E6E90

constexpr uint32_t kMsgYoinkA = 160;  // an avatar taken
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;

// The search for a target: the avatars of a class (0 or 2) in the fight classes (0x140800, 4, 0), in the pinata state
// the custom match takes ({0, 0, 1}).
constexpr scene::scenePinataSearchFlags_s kFightSearch = {0x140800, 4, 0};
constexpr uint32_t kFightSearchState[3] = {0, 0, 1};

}  // namespace

// entityStrategyPinataAnimalIdRuffianPickFightCanDo(strategy): 1 for a ruffian (tags 390 to 393) of the fighting type,
// else 0.
float entityStrategyPinataAnimalIdRuffianPickFightCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  if (tag >= 390 && tag <= 393 && scenecontrol::entitySceneControlPinataRuffiansGetRuffianType(actor) == kRuffianFighter) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8248DA58, entityStrategyPinataAnimalIdRuffianPickFightCanDo);

// entityStrategyPinataAnimalIdRuffianPickFightIntendToDo(strategy): 1 when the ruffian is in the garden, able to fight
// and picked a target, else 0.
float entityStrategyPinataAnimalIdRuffianPickFightIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataAvatarGetGardenRegionAtPosition(actor) != kGardenRegionGarden) {
    return 0.0f;
  }
  if (support::supportPinataActorIsAvailableToFight(actor) == 0) {
    return 0.0f;
  }
  entityStrategyPinataAnimalIdRuffianPickFight_mePickTarget(strategy);
  if (strategy->_pickFight.target != nullptr && cheats::cheatsNoFights()) {  // native only: the cheat No Fights (game/cheats)
    return 0.0f;
  }
  return strategy->_pickFight.target != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8248DAB8, entityStrategyPinataAnimalIdRuffianPickFightIntendToDo);

// entityStrategyPinataAnimalIdRuffianPickFightInit(strategy): head for the target, or without one, the no target state.
void entityStrategyPinataAnimalIdRuffianPickFightInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_pickFight.target;
  strategy->subState = kStateStart;
  entityStrategyPinataAnimalIdRuffianPickFight_meSetSubState(strategy, target == nullptr ? kStateNoTarget : kStateHeadToTarget);
}
DETIP_NATIVE(sub_8248DB40, entityStrategyPinataAnimalIdRuffianPickFightInit);

// entityStrategyPinataAnimalIdRuffianPickFight_meSetSubState(strategy, subState) (8248DC98; stage 1 has no version, IDA
// folds it into the Init): the sub state kept; heading to the target starts the run there.
void entityStrategyPinataAnimalIdRuffianPickFight_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  strategy->subState = static_cast<int32_t>(state);
  if (static_cast<int32_t>(state) == kStateHeadToTarget) {
    entityStrategyPinataAnimalIdRuffianPickFight_meHeadToTarget(strategy);
  }
}
DETIP_NATIVE(sub_8248DC98, entityStrategyPinataAnimalIdRuffianPickFight_meSetSubState);

// entityStrategyPinataAnimalIdRuffianPickFightMessage(strategy, msg): a yoink of the target forgets it.
void entityStrategyPinataAnimalIdRuffianPickFightMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgYoinkA && msg->id != kMsgYoinkB && msg->id != kMsgYoinkC) {
    return;
  }
  if (reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar == strategy->_pickFight.target) {
    strategy->_pickFight.target = nullptr;
  }
}
DETIP_NATIVE(sub_8248DC60, entityStrategyPinataAnimalIdRuffianPickFightMessage);

// entityStrategyPinataAnimalIdRuffianPickFight_mePickTarget(strategy): the target forgotten, then a roll between
// bounds the parameters' share skews decides which kind the ruffian looks for first: class 0 above 50, else class 2;
// the other kind when none is close. The target is the best fighter of the kind found.
void entityStrategyPinataAnimalIdRuffianPickFight_mePickTarget(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  strategy->_pickFight.target = nullptr;
  const auto* params = reinterpret_cast<const RuffianPickFightParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdPickFight));
  const float share = params->animalShare;
  const float rest = 100.0f - share;
  float low = 0.0f;
  float high = 100.0f;
  if (share < 50.0f) {
    high = 50.0f / (rest / share) + 50.0f;
  } else {
    low = 50.0f - 50.0f / (share / rest);
  }
  const float roll = actor::RandomUnit();
  const float pick = low + (high - low) * roll;
  const bool classZeroFirst = !(pick <= 50.0f);
  const int32_t order[2] = {classZeroFirst ? 0 : 2, classZeroFirst ? 2 : 0};
  for (const int32_t kind : order) {
    uint32_t state[3] = {kFightSearchState[0], kFightSearchState[1], kFightSearchState[2]};
    if (scene::meFindClose(scene, actor, &pos, 1, scene::meMatchPinataClass, &kind, &kFightSearch, 0, 0.0f, nullptr, 0, scene::meMatchPinataState, state, nullptr) != nullptr) {
      strategy->_pickFight.target = scene::sceneSearchPinataActorFindBestValueWhoCanFight(scene, actor, &pos, kind, 0, 0, &kFightSearch);
      return;
    }
  }
}
DETIP_NATIVE(sub_8248DD08, entityStrategyPinataAnimalIdRuffianPickFight_mePickTarget);

// entityStrategyPinataAnimalIdRuffianPickFightTick(strategy): on the way to the target (3) the ruffian looks at it;
// arrived with its goals done it starts the fight (8): a fight with an animal of tag class 0, an attack on anything
// else. Without a target, or once the move failed or the fight's goals are done, it has nothing to do (43), where the
// ruffians' scene control picks its next deed.
void entityStrategyPinataAnimalIdRuffianPickFightTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  switch (strategy->subState) {
    case kStateHeadToTarget: {
      avatar::avatarInst_s* target = strategy->_pickFight.target;
      if (target == nullptr) {
        strategy->subState = kStateNoTarget;
        return;
      }
      entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, target);
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0 || !GoalListEmpty(mind)) {
        return;
      }
      if (reached == 0) {
        strategy->subState = kStateNoTarget;
        return;
      }
      avatar::avatarInst_s* other = strategy->_pickFight.target;
      strategy->subState = kStateFighting;
      if (other->_pinata.tagClass == 0) {
        support::supportPinataAnimalTryToFight(Actor(strategy), other, kStrategyIdFight);
      } else {
        support::supportPinataActorTryToAttack(Actor(strategy), other, kStrategyIdFight, 0);
      }
      return;
    }
    case kStateFighting:
      if (GoalListEmpty(mind)) {
        strategy->subState = kStateNoTarget;
      }
      return;
    case kStateNoTarget:
      if (GoalListEmpty(mind)) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8248DB68, entityStrategyPinataAnimalIdRuffianPickFightTick);

// entityStrategyPinataAnimalIdRuffianPickFight_meHeadToTarget(strategy): the goals replaced by a run to the target
// (only to one of tag class 0 or 2) and then, facing where the target was within 5, the pop state.
void entityStrategyPinataAnimalIdRuffianPickFight_meHeadToTarget(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(strategy->_pickFight.target, &pos);
  actor::actorMindGoalListClear(mind);
  avatar::avatarInst_s* target = strategy->_pickFight.target;
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.moveMask = 3;
  move.urgency = kMoveUrgency;
  move.decel = 0;
  move.radiusThreshold = kNoRadiusThreshold;
  move.moveCloseWhenFail = 1;
  const uint32_t tagClass = target->_pinata.tagClass;
  if (tagClass == 2 || tagClass == 0) {
    entityStrategyPinataAnimalMoveToActorX(&move, target);
  }
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransitionGoal(mind, kTransitionPopState);
  turn->extra.tolerance = kTurnSeconds;
  turn->extra.targetPosition = pos;
}
DETIP_NATIVE(sub_8248DFC8, entityStrategyPinataAnimalIdRuffianPickFight_meHeadToTarget);

}  // namespace detip::native::entity
