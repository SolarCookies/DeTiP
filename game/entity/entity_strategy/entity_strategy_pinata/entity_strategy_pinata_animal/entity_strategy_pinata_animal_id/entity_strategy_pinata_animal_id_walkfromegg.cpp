// entity_strategy_pinata_animal_id_walkfromegg, native: a newly hatched animal walks out of its egg.

#include "core/native.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"
#include "game/pinataavatar/pinataavatar.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr uint32_t kSubStateWaitForPath = 134;
constexpr uint32_t kSubStateWalkOut = 151;
constexpr uint32_t kSubStateClimb = 164;
constexpr uint32_t kSubStateInterrupted = 48;
constexpr uint32_t kHomeTargetMask = 512;

// The abilities a hatchling has off while it walks out (3 to 6).
constexpr uint32_t kAbilityFirst = 3;
constexpr uint32_t kAbilityLast = 6;

constexpr float kWalkOutWaitMin = 3.0f;  // 0x8212B3DC
constexpr float kWalkOutWaitMax = 4.0f;  // 0x8216118C

// The pinata workspace of the actor's scene.
scene::scenePinata_s* PinataOf(avatar::avatarInst_s* actor) {
  return app::appSceneGetPinata(actor->scene);
}

// The egg's handle released through the scene's target handles (dsHandleCompare) and cleared.
void ReleaseEggHandle(avatar::avatarInst_s* actor, Ptr<ds::dsHandleUnit_s>* field) {
  ds::dsHandleUnit_s* handle = *field;
  ds::dsHandleCompare(scene::scenePinataGetTargetGroups(PinataOf(actor))->handleWorkspace, &handle);
  *field = handle;
}

// The ClimbAround goal (20) a hatchling ends its walk with: both its directions 1, its stop times 0.
void AddClimbAroundGoal(actor::actorMindInst_s* mind) {
  auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  goal->extra.direction = 1;
  goal->extra.postEscapeDirection = 1;
  goal->extra.stopMinTime = 0.0f;  // 0x8215C724
  goal->extra.stopMaxTime = 0.0f;
}

// Abilities 3 to 6 enabled or disabled.
void SetAbilities(avatar::avatarInst_s* actor, uint32_t state) {
  for (uint32_t ability = kAbilityFirst; ability <= kAbilityLast; ++ability) {
    support::supportPinataMsg_Send_AbilityModify(actor, ability, state);
  }
}

}  // namespace

// entityStrategyPinataAnimalIdWalkFromEggInit(strategy): the old path target released, the mind's count lowered and the
// path target set to the nearest target of the closest home the animal would live in; the animal unavailable for
// interaction with abilities 3 to 6 off while it waits for the path.
void entityStrategyPinataAnimalIdWalkFromEggInit(entityStrategyPinataAnimalInst_s* strategy) {
  Ptr<ds::dsHandleUnit_s>* handle = &strategy->_walkFromEgg.handle;
  avatar::avatarInst_s* actor = Actor(strategy);
  auto* mind = AnimalMind(actor);
  ReleaseEggHandle(actor, handle);
  mind->_trapped.enabledRefCount -= 1;
  avatar::avatarInst_s* home = support::supportPinataAnimalFindClosestHomeMeetingRequirements(actor);
  if (home != nullptr && *pinataavatar::pinataavatarInstGetTargetGroup(home) != nullptr) {
    Ptr<ds::dsHandleUnit_s> group = *pinataavatar::pinataavatarInstGetTargetGroup(home);
    scene::scenePinataTargetWorkspace_s* groups = scene::scenePinataGetTargetGroups(PinataOf(actor));
    Ptr<ds::dsHandleUnit_s> nearest;
    const Ptr<ds::dsHandleUnit_s>* found = support::supportPinataTargetFindNearestInGroup(&nearest, &group, actor, 0, 0, kHomeTargetMask, 0, 1);
    group = *found;
    scene::scenePinataTargetGroupHandleCopy(groups, &group, handle);
  }
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
  strategy->subState = kSubStateWaitForPath;
  SetAbilities(actor, 0);
}
DETIP_NATIVE(sub_824A1D88, entityStrategyPinataAnimalIdWalkFromEggInit);

// entityStrategyPinataAnimalIdWalkFromEggTick(strategy): a path target whose target is gone is released; with a target
// the animal walks out of the egg, then climbs around, and once done (or without a target) it raises the mind's
// count again and does something else.
void entityStrategyPinataAnimalIdWalkFromEggTick(entityStrategyPinataAnimalInst_s* strategy) {
  Ptr<ds::dsHandleUnit_s>* handle = &strategy->_walkFromEgg.handle;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  ds::dsHandleUnit_s* target = *handle;
  if (target != nullptr && target->object == nullptr) {
    ReleaseEggHandle(actor, handle);
  }
  const int32_t subState = strategy->subState;
  bool done = false;
  if (subState == static_cast<int32_t>(kSubStateWaitForPath)) {
    if (*handle != nullptr) {
      entityStrategyPinataAnimalIdWalkFromEgg_meSetSubState(strategy, kSubStateWalkOut);
      return;
    }
    done = true;
  } else if (subState == static_cast<int32_t>(kSubStateWalkOut)) {
    if (GoalListEmpty(mind)) {
      strategy->subState = kSubStateClimb;
      AddClimbAroundGoal(Mind(strategy));
    }
    return;
  } else if (subState == static_cast<int32_t>(kSubStateClimb)) {
    done = GoalListEmpty(mind);
  }
  if (done) {
    AnimalMind(strategy)->_trapped.enabledRefCount += 1;
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_824A1F30, entityStrategyPinataAnimalIdWalkFromEggTick);

// entityStrategyPinataAnimalIdWalkFromEgg_meSetSubState(strategy, subState): 151 follows the path target with the path
// transition and a wait of 3 to 4 seconds; 164 climbs around.
void entityStrategyPinataAnimalIdWalkFromEgg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateWalkOut) {
    const Ptr<ds::dsHandleUnit_s> target = strategy->_walkFromEgg.handle;
    support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &target);
    AddTransitionGoal(mind, kTransitionPath);
    AddWaitGoal(mind, kWalkOutWaitMin, kWalkOutWaitMax);
  } else if (subState == kSubStateClimb) {
    AddClimbAroundGoal(mind);
  }
}
DETIP_NATIVE(sub_824A2068, entityStrategyPinataAnimalIdWalkFromEgg_meSetSubState);

// entityStrategyPinataAnimalIdWalkFromEggRelease(strategy): the egg handle released, the animal available for
// interaction again, the mind's count raised (up to 1) and abilities 3 to 6 enabled.
void entityStrategyPinataAnimalIdWalkFromEggRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  auto* mind = AnimalMind(actor);
  ReleaseEggHandle(actor, &strategy->_walkFromEgg.handle);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
  int32_t* count = &mind->_trapped.enabledRefCount;
  if (*count <= 0) {
    *count += 1;
  }
  SetAbilities(actor, 1);
}
DETIP_NATIVE(sub_824A1E88, entityStrategyPinataAnimalIdWalkFromEggRelease);

// entityStrategyPinataAnimalIdWalkFromEggExitInterrupted(strategy): sub state 48 and the mind's count raised.
void entityStrategyPinataAnimalIdWalkFromEggExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = kSubStateInterrupted;
  AnimalMind(actor)->_trapped.enabledRefCount += 1;
}
DETIP_NATIVE(sub_824A2048, entityStrategyPinataAnimalIdWalkFromEggExitInterrupted);

}  // namespace detip::native::entity
