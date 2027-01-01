// entity_strategy_pinata_animal_id_climb, native: the Climb strategy: an animal climbs a tree and perches in it. The
// retail only CollectCoins strategy's Init, Release and Tick sit here, after it in link order.

#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/db/db_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kMsgGetTreeGroup = 622;  // asked of a tree: +4 its target group
constexpr int32_t kTargetMaskTree = 8;

// The sub states.
constexpr uint32_t kSubStateGoToTree = 3;
constexpr uint32_t kSubStateClimbUp = 26;
constexpr uint32_t kSubStateClimbAround = 27;
constexpr uint32_t kSubStateClimbDown = 28;
constexpr uint32_t kSubStateGiveUp = 40;
constexpr uint32_t kSubStateGotOut = 48;
constexpr uint32_t kSubStateStartClimb = 66;
constexpr uint32_t kSubStateGetOut = 105;
constexpr uint32_t kSubStatePerch = 107;
constexpr uint32_t kSubStateFinished = 134;
constexpr int32_t kStrategyClimb = 1188;
constexpr int32_t kStrategyAfterClimb = 1062;

constexpr uint32_t kBodyWantsToClimb = 1054;  // body flag
constexpr uint32_t kBodyCanClimb = 1096;      // body flag
constexpr uint32_t kBodyClimbing = 1097;      // body flag
constexpr uint32_t kBodyClimbingToo = 1099;   // body flag
constexpr uint32_t kBodyCollecting = 1160;    // body flag

constexpr float kPerchChance = 0.25f;
constexpr float kWaitChance = 0.8f;

// objMsg_e 622: a tree's target group, asked of it (+4 answered).
struct entityMsgGetTreeGroup_s {
  obj::objMsg_s header;
  Ptr<ds::dsHandleUnit_s> group;
};

// A random draw with the given chance, from this thread's seed.
bool Chance(float chance) {
  return ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance) != 0;
}

// The climb given up: Climb and strategy 1062 blocked for 5 seconds and something else picked.
void GiveUp(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyClimb, 5.0f);
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyAfterClimb, 5.0f);
  DoSomething(strategy);
}

// The animal's scale for climbing: its model's first volume's climbing size by its model scale and its scale, made
// positive; 0 without a volume.
float ClimbScale(avatar::avatarInst_s* actor) {
  const db::dbModel_s* model = actor->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* volume = model->runtime->unit5;
    if (volume != nullptr) {
      return std::fabs(volume->boundingCylinderRadius * actor->_model.scale.z * actor->scale.z);
    }
  }
  return 0.0f;
}

// The climb steps share their start: unless meCommonClimb says the climb goes on (1) and the goals are done, false.
bool ClimbStepDone(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body, actor::actorMindInst_s* mind) {
  return meCommonClimb(strategy, body, mind) != 0 && GoalListEmpty(mind);
}

// The tree target a handle holds (the handle's object), null without a handle.
scene::scenePinataTarget_s* HandleTarget(ds::dsHandleUnit_s* handle) {
  return handle != nullptr ? static_cast<scene::scenePinataTarget_s*>(static_cast<void*>(handle->object)) : nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdClimbCanDo(strategy): 0 for an animal whose climbing kind (its stats' +908) is 3; 10 for
// one whose body wants to climb (+1054), else 1.
float entityStrategyPinataAnimalIdClimbCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (*stats::statsActorCommonGetClimbKind(ActorStats(actor)) == 3) {
    return 0.0f;
  }
  if (BodyFlag(actor, kBodyWantsToClimb) != 0) {
    return 10.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82444380, entityStrategyPinataAnimalIdClimbCanDo);

// entityStrategyPinataAnimalIdClimbInit(strategy): the climb starts (sub state 3).
void entityStrategyPinataAnimalIdClimbInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, ActorBody(Actor(strategy)), kSubStateGoToTree, 0.0f, 0.0f);
}
DETIP_NATIVE(sub_82444558, entityStrategyPinataAnimalIdClimbInit);

// entityStrategyPinataAnimalIdClimbRelease(strategy): the tree's handle let go.
void entityStrategyPinataAnimalIdClimbRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ds::dsHandleUnit_s* handle = strategy->targetGroup;
  ds::dsHandleCompare(scene::scenePinataGetTargetGroups(app::appSceneGetPinata(Actor(strategy)->scene))->handleWorkspace, &handle);
  strategy->targetGroup = handle;
}
DETIP_NATIVE(sub_82444578, entityStrategyPinataAnimalIdClimbRelease);

// entityStrategyPinataAnimalIdClimbExitInterrupted(strategy): the animal gets out of the tree (sub state 48).
void entityStrategyPinataAnimalIdClimbExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  meGetOutOfTree(strategy);
  strategy->subState = kSubStateGotOut;
}
DETIP_NATIVE(sub_82444C08, entityStrategyPinataAnimalIdClimbExitInterrupted);

// meCheckForClimbPerch(strategy, actor): 1 when the animal may perch: its kind does not care (stats +916 clear), or its
// pitch and roll are both within 0.7 (a NaN roll passes).
static int32_t meCheckForClimbPerch(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  stats::statsActorCommon_s* stats = ActorStats(actor);
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(actor, &rotation);
  if (*stats::statsActorCommonGetPerchLevel(stats) == 0) {
    return 1;
  }
  constexpr float kLow = std::bit_cast<float>(0xBF333333u);   // -0.7
  constexpr float kHigh = std::bit_cast<float>(0x3F333333u);  // 0.7
  const float pitch = rotation.p;
  if (pitch < kLow || pitch > kHigh) {
    return 0;
  }
  const float roll = rotation.r;
  if (roll < kLow) {
    return 0;
  }
  return !(roll > kHigh) ? 1 : 0;
}
DETIP_NATIVE(sub_82444C40, meCheckForClimbPerch);

// entityStrategyPinataAnimalIdCollectCoinsInit(strategy): a ruffian (tags 390 to 393, and 403) clears its ruffian
// node's whacked flag; the collecting starts (sub state 91).
void entityStrategyPinataAnimalIdCollectCoinsInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  if ((tag >= 390 && tag <= 393) || tag == 403) {
    entitySceneControlPinataRuffianLists_s* ruffians = garden::gardenMainGetRuffianLists(garden::gardenMainGetGarden());
    if (ruffians != nullptr) {
      scenecontrol::entitySceneControlPinataRuffiansGetRuffianNode(ruffians, actor)->hasBeenWhacked = 0;
    }
  }
  entityStrategyPinataAnimalIdCollectCoins_meSetSubState(strategy, 91);
}
DETIP_NATIVE(sub_82445330, entityStrategyPinataAnimalIdCollectCoinsInit);

// entityStrategyPinataAnimalIdCollectCoinsRelease(strategy): the body's +1160 flag cleared, the coin list destroyed.
void entityStrategyPinataAnimalIdCollectCoinsRelease(entityStrategyPinataAnimalInst_s* strategy) {
  BodyFlag(Actor(strategy), kBodyCollecting) = 0;
  ds::dsList2Destruct(&strategy->_collectCoins.coinList);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_82445398, entityStrategyPinataAnimalIdCollectCoinsRelease);

// entityStrategyPinataAnimalIdClimbIntendToDo(strategy): the tree offered, or the nearest tree of the animal's
// climbing kind (its handle kept as the target handle, the tree as the last tree); 1 when that tree names a target
// group with a climb target in it, whose handle is copied to the target handle, else 0.
float entityStrategyPinataAnimalIdClimbIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::scenePinataTargetWorkspace_s* targets = scene::scenePinataGetTargetGroups(app::appSceneGetPinata(actor->scene));
  const int32_t kind = *stats::statsActorCommonGetClimbKind(ActorStats(actor));
  avatar::avatarInst_s* tree = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (tree == nullptr) {
    Ptr<ds::dsHandleUnit_s> nearest = nullptr;
    // The nearest climb target (type 8, which the search fixes; the original also passes 8 in r7, unread).
    ds::dsHandleUnit_s* found = *support::supportPinataTargetFindNearest(&nearest, &targets->groupList, actor, kind, 0.0f, strategy->_climb.lastTree);
    if (found != static_cast<ds::dsHandleUnit_s*>(strategy->targetHandle)) {
      if (strategy->targetHandle != nullptr) {
        ds::dsHandleUnit_s* held = strategy->targetHandle;
        ds::dsHandleCompare(targets->handleWorkspace, &held);
        strategy->targetHandle = held;
      }
      if (found != nullptr) {
        ++found->refCount;
        strategy->targetHandle = found;
      }
    }
    if (found == nullptr) {
      strategy->_climb.lastTree = nullptr;
      return 0.0f;
    }
    tree = HandleTarget(found)->owner;
    strategy->_climb.lastTree = tree;
  }
  entityMsgGetTreeGroup_s msg;
  obj::objMsgInit(&msg.header, kMsgGetTreeGroup);
  SendToAvatar(tree, &msg.header);
  const Ptr<ds::dsHandleUnit_s> group = msg.group;
  if (group == nullptr) {
    return 0.0f;
  }
  Ptr<ds::dsHandleUnit_s> inGroup = nullptr;
  const Ptr<ds::dsHandleUnit_s> target = *support::supportPinataTargetFindNearestInGroup(&inGroup, &group, actor, nullptr, kind, kTargetMaskTree, 0, 1);
  if (target == nullptr) {
    return 0.0f;
  }
  scene::scenePinataTargetGroupHandleCopy(targets, &target, &strategy->targetHandle);
  return 1.0f;
}
DETIP_NATIVE(sub_824443E0, entityStrategyPinataAnimalIdClimbIntendToDo);

// entityStrategyPinataAnimalIdClimbTick(strategy): without a tree (or with a dead handle, let go) the climb is given
// up; path interruptions come first. The walk ends at the tree's foot when close enough (the climb starts) or in
// disappointment; the climb starts up the tree (a body that cannot climb waits a second or so and walks again, four
// times in five, else gives up); each climb step ends in a perch (when the pitch and roll allow) or another climb up;
// the perch climbs on; done, it gives up for 5 seconds.
void entityStrategyPinataAnimalIdClimbTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->targetGroup == nullptr) {
    GiveUp(strategy);
    return;
  }
  if (strategy->targetGroup->object == nullptr) {
    ds::dsHandleUnit_s* handle = strategy->targetGroup;
    ds::dsHandleCompare(scene::scenePinataGetTargetGroups(app::appSceneGetPinata(actor->scene))->handleWorkspace, &handle);
    strategy->targetGroup = handle;
    GiveUp(strategy);
    return;
  }
  if (support::supportPinataStrategyHandlePathInterrupts(strategy) == 0) {
    return;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateGoToTree: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      const scene::scenePinataTarget_s* tree = HandleTarget(strategy->targetGroup);
      const float scale = ClimbScale(actor);
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      const float reach = scale * 2.0f + 5.0f;
      const float distance = DistanceSq(pos, tree->pos);
      entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, distance < reach * reach ? kSubStateStartClimb : kSubStateGiveUp, 0.0f, 0.0f);
      return;
    }
    case kSubStateClimbUp:
      if (ClimbStepDone(strategy, body, mind)) {
        if (meCheckForClimbPerch(strategy, actor) != 0) {
          entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStatePerch, 0.0f, 0.0f);
        } else {
          entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbUp, 3.0f, 5.0f);
        }
      }
      return;
    case kSubStateClimbAround:
      if (ClimbStepDone(strategy, body, mind)) {
        entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbUp, 5.0f, 5.0f);
      }
      return;
    case kSubStateClimbDown:
      if (ClimbStepDone(strategy, body, mind)) {
        if (meCheckForClimbPerch(strategy, actor) != 0) {
          entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStatePerch, 0.0f, 0.0f);
        } else {
          entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbUp, 10.0f, 20.0f);
        }
      }
      return;
    case kSubStateGiveUp:
    case kSubStateFinished:
      if (GoalListEmpty(mind)) {
        GiveUp(strategy);
      }
      return;
    case kSubStateStartClimb: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlag(body, kBodyCanClimb) != 0) {
        entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbUp, 20.0f, 30.0f);
        return;
      }
      if (!Chance(kWaitChance)) {
        GiveUp(strategy);
        return;
      }
      AddWaitGoal(mind, 1.0f, 4.0f);
      entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateGoToTree, 0.0f, 0.0f);
      return;
    }
    case kSubStateGetOut: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        GiveUp(strategy);
      }
      return;
    }
    case kSubStatePerch:
      if (ClimbStepDone(strategy, body, mind)) {
        entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbUp, 5.0f, 20.0f);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82444590, entityStrategyPinataAnimalIdClimbTick);

// meCommonClimb(strategy, body, mind): 1 while the body still climbs on its own (+1097 or +1099 set clears the goals
// first, else the climb goes on); a body that cannot climb gets out (105). Otherwise a climb that ended picks the next
// step: a perch one time in four (unless it just perched), else 5 to 10 seconds more up the tree. 0 then.
int32_t meCommonClimb(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body, actor::actorMindInst_s* mind) {
  if (BodyFlag(body, kBodyCanClimb) == 0) {
    entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateGetOut, 0.0f, 0.0f);
    return 0;
  }
  if (BodyFlag(body, kBodyClimbing) == 0 && BodyFlag(body, kBodyClimbingToo) == 0) {
    return 1;
  }
  actor::actorMindGoalListClear(mind);
  if (strategy->subState != static_cast<int32_t>(kSubStatePerch) && Chance(kPerchChance)) {
    entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStatePerch, 0.0f, 0.0f);
    return 0;
  }
  entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbUp, 5.0f, 10.0f);
  return 0;
}
DETIP_NATIVE(sub_82444CE8, meCommonClimb);

// meGetOutOfTree(strategy): the animal stands and walks to a free spot in front of it (within pi, up to 100 away).
void meGetOutOfTree(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  avatar::avatarInst_s* self = mind->actor;
  actor::actorMindGoalListClear(mind);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(self, &rotation);
  ml::mlVec pos;
  // The original also passes pi and 100 in f2 and f3; the search reads only the angle.
  support::supportActorSearchGetUnoccupiedPosInFront(self, &pos, rotation.y);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = 3;
  context.urgency = 1.5f;
  context.allowClipping = 1;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &pos);
}
DETIP_NATIVE(sub_82444DE0, meGetOutOfTree);

// entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, subState, a, b): the walk to the tree (a body that
// can climb starts climbing down instead), the climb goals (direction 2 up, 1 around, 0 down, stopping after a to b
// seconds), the disappointment, the path into the tree, getting out, and the perch (a short climb up while low in the
// tree, else a 5 to 20 second wait).
void entityStrategyPinataAnimalIdClimb_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body, uint32_t subState, float a, float b) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  auto climb = [&](int32_t direction) {
    auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
    goal->extra.stopMinTime = a;
    goal->extra.stopMaxTime = b;
    goal->extra.direction = direction;
    goal->extra.postEscapeDirection = direction;
  };
  switch (subState) {
    case kSubStateGoToTree: {
      if (BodyFlag(body, kBodyCanClimb) != 0) {
        entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbDown, 10.0f, 20.0f);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      context.urgency = 1.0f;
      context.decel = 0;
      context.allowClipping = 1;
      context.makeDestinationSafe = 0;
      context.moveCloseWhenFail = 1;
      // Without a handle the original reads the position at guest address 8; natively the target must be there.
      meMoveToPosition(&context, &HandleTarget(strategy->targetGroup)->pos);
      return;
    }
    case kSubStateClimbUp:
      climb(2);
      return;
    case kSubStateClimbAround:
      climb(1);
      return;
    case kSubStateClimbDown:
      climb(0);
      return;
    case kSubStateGiveUp:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionGoal(mind, kTransitionDisappoint);
      return;
    case kSubStateStartClimb: {
      const Ptr<ds::dsHandleUnit_s> handle = strategy->targetGroup;
      support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &handle);
      support::supportPinataActorMindGoalAdd_WaitForPathX(mind, 0, -1.0f);
      AddTransitionGoal(mind, kTransitionPath);
      return;
    }
    case kSubStateGetOut:
      meGetOutOfTree(strategy);
      return;
    case kSubStatePerch: {
      ml::mlVec pos;
      avatar::avatarPosGet(body->actor, &pos);
      if (pos.y < 10.0f) {
        entityStrategyPinataAnimalIdClimb_meSetSubState(strategy, body, kSubStateClimbUp, 10.0f, 20.0f);
        return;
      }
      AddWaitGoal(mind, 5.0f, 20.0f);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82444EE0, entityStrategyPinataAnimalIdClimb_meSetSubState);

// entityStrategyPinataAnimalIdCollectCoinsTick(strategy) (retail only): after the cheer the animal idles; after a
// collect it moves on; idle, a ruffian goes back to its gang's orders, any other animal picks something else. The walk
// to a coin collects it when it got there, else goes on to the next coin or cheers once none are left.
void entityStrategyPinataAnimalIdCollectCoinsTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case 24:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdCollectCoins_meSetSubState(strategy, 43);
      }
      return;
    case 29:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdCollectCoins_meSetSubState(strategy, 125);
      }
      return;
    case 43: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      const int32_t tag = actor->_pinata.tag;
      if ((tag >= 390 && tag <= 393) || tag == 403) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
        return;
      }
      DoSomething(strategy);
      return;
    }
    case 125: {
      BodyFlag(actor, kBodyCollecting) = 1;
      uint32_t result = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      if (result != 0 && strategy->_collectCoins.selectedCoin != nullptr) {
        entityStrategyPinataAnimalIdCollectCoins_meSetSubState(strategy, 29);
        return;
      }
      if (strategy->_collectCoins.coinList.listSize != 0) {
        entityStrategyPinataAnimalIdCollectCoins_meMoveToNextCoin(strategy);
        return;
      }
      entityStrategyPinataAnimalIdCollectCoins_meSetSubState(strategy, 24);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824453E8, entityStrategyPinataAnimalIdCollectCoinsTick);

}  // namespace detip::native::entity
