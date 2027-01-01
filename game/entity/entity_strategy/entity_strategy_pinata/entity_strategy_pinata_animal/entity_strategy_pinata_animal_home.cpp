// entity_strategy_pinata_animal_home, native: a pinata animal and its home: finding one that meets its requirements,
// the entrance targets and paths in and out, waiting at home, and letting the home go when the strategy changes.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_pending_eat.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using HandlePtr = Ptr<ds::dsHandleUnit_s>;

namespace {

// The home sub states (subState) (names proposed from what each does).
constexpr uint32_t kSubStateDone = 56;       // out of the home's queue and entrance; the home strategy is over
constexpr uint32_t kSubStateApproach = 74;
constexpr uint32_t kSubStateInside = 76;     // in the home: off the queue, scaled back
constexpr uint32_t kSubStateEnter = 77;      // on the path in
constexpr uint32_t kSubStateQueue = 78;      // queued at the entrance
constexpr uint32_t kSubStateExitPath = 79;   // on the path out
constexpr uint32_t kSubStateWalkAway = 80;   // walking off near where it came out
constexpr uint32_t kSubStateWalkIn = 81;     // walking to the home's target
constexpr uint32_t kSubStateExitReady = 82;  // waiting for the home to let it out
constexpr uint32_t kSubStateFindExit = 83;   // looking for a target to come out at
constexpr uint32_t kSubStateLoiter = 84;
constexpr uint32_t kSubStateAtHome = 85;

// The pinata body flag bytes the home visit reads (their guest offset less 0x410).
constexpr uint32_t kFlagComesOut = 11;      // +1051 the animal comes out of the home again (name proposed)
constexpr uint32_t kFlagFlying = 22;        // +1062
constexpr uint32_t kFlagInside = 52;        // +1092 the animal is inside something
constexpr uint32_t kFlagSearchedHome = 84;  // +1124 the home meeting the requirements was searched for
constexpr uint32_t kFlagHomeFailed = 88;    // +1128
constexpr uint32_t kFlagInGarden = 99;      // +1139
constexpr uint32_t kFlagEnteredHome = 150;  // +1190
constexpr uint32_t kFlagKeepsOutside = 151; // +1191

// The messages the home answers (names proposed): 360 gives its entrance with the targets in use (+4), 622 its fly
// path (+4); 287 asks it to take the animal in (+8 the animal, +4 1, the answer at +12), 288 tells it about the animal
// using its path (+4 the animal, +8 0, +12 1 on the way out of the queue), 266 asks whether the animal may come out
// (the answer at +4), and 575 tells an animal to leave the queue.
constexpr uint32_t kMsgGetQueue = 360;
constexpr uint32_t kMsgGetFlyPath = 622;
constexpr uint32_t kMsgTakeIn = 287;
constexpr uint32_t kMsgUsesPath = 288;
constexpr uint32_t kMsgMayLeave = 266;
constexpr uint32_t kMsgLeaveQueue = 575;

constexpr int32_t kTargetTypeFlyPath = 64;
constexpr uint32_t kLandAtFlyPath = 5;
constexpr int32_t kClassAnimal = 2;          // supportPinataTagClassify: an animal
constexpr uint32_t kRequirementHome = 4;     // the home requirement of the actor's requirement set
constexpr int32_t kStateHouse = 18;          // the search's class test: houses
constexpr uint32_t kSearchClassesHouses = 2048;
constexpr uint32_t kJuiceFlags = 2;          // the juice's runtime flag: the kind flies
constexpr uint32_t kTargetMaskWalk = 16;
constexpr uint32_t kTargetMaskFly = 64;
constexpr uint32_t kTargetMaskExit = 0x8000;
constexpr uint32_t kExclusionZoneData = 35;  // the home's exclusion circle's A* data

constexpr float kLandMin = 120.0f;          // 0x821613FC
constexpr float kLandMax = 180.0f;          // 0x82161498
constexpr float kNoRadius = -1.0f;          // 0x820F5ABC
constexpr float kPathWait = 60.0f;
constexpr float kTurnTolerance = 5.0f;      // 0x820E6E90
constexpr float kQueueWaitMin = 0.5f;       // 0x820CC70C
constexpr float kOutsideWaitMin = 10.0f;    // 0x8210A9F4
constexpr float kOutsideWaitMax = 60.0f;    // 0x821611C0
constexpr float kWalkPathSpeed = 1.5f;      // 0x820F5AA8
constexpr float kNoTime = -1.0f;            // 0x820F5ABC
constexpr float kWalkAwayMin = 2.0f;        // 0x820E6F80, times the animal's scale
constexpr float kWalkAwayMax = 8.0f;        // 0x82152408, times the animal's scale
constexpr float kHoldingFactor = 2.0f;      // 0x820E6F80

// A home message whose one answer is an address at +4 (the queue, the fly path).
struct HomeMsg_s {
  obj::objMsg_s header;
  Ptr<void> words[3];
};

pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body);
}

// The stats an animal's home reference holds (its own stats unit, +0xAD0), null without one.
const stats::statsCommon_s* HomeStats(avatar::avatarInst_s* actor) {
  return pinataactor::OwnJuiceStats(actor);
}

// The target types of a home kind in the home stats: 1 walking, 3 kind 3, 4 flying; 3 for any other kind.
uint32_t KindTargets(const stats::statsCommon_s* stats, int32_t kind) {
  switch (kind) {
    case 1:
      return stats::statsCommonGetHomeTargetsWalk(stats);
    case 3:
      return stats::statsCommonGetHomeTargetsKind3(stats);
    case 4:
      return stats::statsCommonGetHomeTargetsFly(stats);
    default:
      return 3;
  }
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalHome_meSetSubState(strategy, subState);
}

// The pinata workspace's targets and their handles.
scene::scenePinataTargetWorkspace_s* Targets(avatar::avatarInst_s* actor) {
  return app::appSceneGetPinataTargets(actor->scene);
}

ds::dsHandleWorkspace_s* Handles(avatar::avatarInst_s* actor) {
  return Targets(actor)->handleWorkspace;
}

// A handle field released through its workspace (dsHandleCompare), and cleared.
void ReleaseHandle(ds::dsHandleWorkspace_s* workspace, HandlePtr* field) {
  ds::dsHandleUnit_s* handle = *field;
  ds::dsHandleCompare(workspace, &handle);
  *field = handle;
}

// The target a handle holds (its unit's object), null for none.
scene::scenePinataTargetUnion_s* HandleTarget(ds::dsHandleUnit_s* handle) {
  return handle != nullptr ? static_cast<scene::scenePinataTargetUnion_s*>(handle->object.get()) : nullptr;
}

// A home message with one word of answer at +4: the answer.
void* AskHome(avatar::avatarInst_s* home, uint32_t id) {
  HomeMsg_s msg;
  obj::objMsgInit(&msg.header, id);
  actor::SendMsg(home, &msg.header);
  return msg.words[0];
}

// The home's waiting queue (message GetQueue): a dsList2_s of supportPinataQueueEntry_s blocks, which support, whose
// queue module is not native yet, hands out as its opaque supportPinataQueue_s.
ds::dsList2_s* QueueList(avatar::avatarInst_s* home) {
  return reinterpret_cast<ds::dsList2_s*>(support::supportPinataMsg_Send_GetQueue(home));
}

support::supportPinataEntrance_s* HomeQueue(avatar::avatarInst_s* home) {
  return static_cast<support::supportPinataEntrance_s*>(AskHome(home, kMsgGetQueue));
}

// The entries of an entrance's targets in use.
support::supportPinataEntranceEntry_s* EntriesBegin(const support::supportPinataEntrance_s* entrance) {
  return reinterpret_cast<support::supportPinataEntranceEntry_s*>(static_cast<uint8_t*>(entrance->inUse.base));
}

support::supportPinataEntranceEntry_s* EntriesEnd(const support::supportPinataEntrance_s* entrance) {
  return reinterpret_cast<support::supportPinataEntranceEntry_s*>(static_cast<uint8_t*>(entrance->inUse.top));
}

// The queue entry for the avatar, or null.
support::supportPinataEntranceEntry_s* FindQueueEntryByAvatar(const support::supportPinataEntrance_s* queue, avatar::avatarInst_s* avatar) {
  for (support::supportPinataEntranceEntry_s* entry = EntriesBegin(queue); entry < EntriesEnd(queue); ++entry) {
    if (entry->user == avatar) {
      return entry;
    }
  }
  return nullptr;
}

// The queue entry on the target, or null.
support::supportPinataEntranceEntry_s* FindQueueEntryByTarget(const support::supportPinataEntrance_s* queue, ds::dsHandleUnit_s* target) {
  for (support::supportPinataEntranceEntry_s* entry = EntriesBegin(queue); entry < EntriesEnd(queue); ++entry) {
    if (entry->target == target) {
      return entry;
    }
  }
  return nullptr;
}

// The size of an avatar for its home: its model's scale (+0x250) times its first volume record's cylinder axis (+36)
// times its own scale (+0xB8), made positive; 0 without a model.
float ModelSize(avatar::avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* volume = model->runtime->unit5;
    if (volume != nullptr) {
      return std::fabs(avatar->_model.scale.z * volume->boundingCylinderRadius * avatar->scale.z);
    }
  }
  return 0.0f;
}

// The animal's body scale: its actor's scale (+0xB8 of the body's actor) times the body's radius.
float BodyScale(actor::actorBodyInst_s* body) {
  return body->actor->scale.z * body->radius;
}

// A wait goal (85) of min to max seconds.
void AddWait(actor::actorMindInst_s* mind, float min, float max) {
  AddWaitGoal(mind, min, max);
}

// Whether the home has room for the animal and the ones going in with it; always when it goes in alone (count 0).
bool HomeHasRoom(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home) {
  return strategy->_home.requiredBeds <= 0 || support::supportPinataMsg_Send_CheckVacancies(home, Actor(strategy), 1) != 0;
}

// No room in the home: an animal standing where it is safe fails the visit and is done, else it takes the path out.
void NoRoom(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  if (support::supportPinataAStarIsWpSafeForActorX(actor, &pos, 0) != 0) {
    entityStrategyPinataAnimalHomeFailX(strategy);
    SetSubState(strategy, kSubStateDone);
    return;
  }
  SetSubState(strategy, kSubStateExitPath);
}

// The home asked to take the animal in with the beds it wants (message 287); whether it was taken.
bool HomeTakesIn(avatar::avatarInst_s* home, int32_t beds, avatar::avatarInst_s* animal) {
  support::supportPinataMsgHomeTakeIn_s msg{};
  obj::objMsgInit(&msg.head, kMsgTakeIn);
  msg.beds = beds;
  msg.animal = animal;
  actor::SendMsg(home, &msg.head);
  return msg.answer != 0;
}

// The home told the animal leaves by its path (message 288), for good when `leave`.
void HomeChecksOut(avatar::avatarInst_s* home, avatar::avatarInst_s* animal, uint32_t leave) {
  support::supportPinataMsgHomeCheckOut_s msg{};
  obj::objMsgInit(&msg.head, kMsgUsesPath);
  msg.animal = animal;
  msg.leave = leave;
  actor::SendMsg(home, &msg.head);
}

// The animal's place in the home queue (supportPinataQueueEntry_s blocks) given up.
void LeaveQueue(ds::dsList2_s* queue, avatar::avatarInst_s* actor) {
  auto* end = reinterpret_cast<support::supportPinataQueueEntry_s*>(static_cast<uint8_t*>(queue->top));
  for (auto* entry = reinterpret_cast<support::supportPinataQueueEntry_s*>(static_cast<uint8_t*>(queue->base)); entry < end; ++entry) {
    if (actor == entry->avatar) {
      ds::dsList2RemoveBlock(queue, entry);
      return;
    }
  }
}

// Whether the animal is first in the home's queue.
bool FirstInQueue(ds::dsList2_s* queue, avatar::avatarInst_s* actor) {
  auto* first = reinterpret_cast<support::supportPinataQueueEntry_s*>(static_cast<uint8_t*>(queue->base));
  return first != nullptr && first->avatar == actor;
}

// The food source the animal placed for others back in the scene's partition (it leaves the partition while the
// animal is in its home).
void PutBackPlacedSource(scene::scenePinataFoodSource_s* placed) {
  app::appScene_s* scene = placed->manager->scene;
  placed->flags |= scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeUpdateOccupancy(app::appSceneGetPartitionCubeWorkspace(scene), &placed->partition);
}

}  // namespace

// entityStrategyPinataAnimalHomeAtHomeTickX(strategy): 1 while the animal has a home; else the food source it is for
// others is put back in the scene's partition (once), the animal goes to its at home sub state, and 0.
int32_t entityStrategyPinataAnimalHomeAtHomeTickX(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_home.target != nullptr) {
    return 1;
  }
  scene::scenePinataFoodSource_s* placed = strategy->_selfFoodSource;
  if (placed != nullptr && (placed->flags & scene::kFoodSourceEnabled) == 0) {
    PutBackPlacedSource(placed);
  }
  SetSubState(strategy, kSubStateAtHome);
  return 0;
}
DETIP_NATIVE(sub_8243C6C0, entityStrategyPinataAnimalHomeAtHomeTickX);

// entityStrategyPinataAnimalHomeFailX(strategy): a home visit that counted as failed is taken back: the mind's trapped
// test enabled again, the strategy's visit count lowered, the body's failed flag cleared and the owner's retry time
// taken again.
void entityStrategyPinataAnimalHomeFailX(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_home.hasEntered == 0) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  ++mind->_trapped.enabledRefCount;
  const int32_t count = strategy->_proximity.disabledCount;
  if (count != 0) {
    strategy->_proximity.disabledCount = count - 1;
  }
  PinataBody(body)->flags[kFlagHomeFailed] = 0;
  strategy->_home.hasEntered = 0;
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(Actor(strategy));
  const stats::statsCommon_s* owner = nullptr;
  if (juice != nullptr && juice->statsUnit != nullptr) {
    owner = juice->statsUnit->common;
  }
  const uint32_t timer = stats::statsCommonGetHomeRetryWord(owner);
  strategy->_home.hasEntered = 0;
  strategy->_trample.enabledMask = static_cast<int32_t>(timer);
}
DETIP_NATIVE(sub_8243C758, entityStrategyPinataAnimalHomeFailX);

// meGetHomeTarget(out, actor, handle, home, b, notFlying, c): the closest unused entrance target of the animal's home
// (the flying ones, kind 4, for an animal that flies unless notFlying), else (when allowed) the nearest target of the
// group, else for a flyer the walking one. out holds it, null for none; returns out.
Ptr<ds::dsHandleUnit_s>* meGetHomeTarget(Ptr<ds::dsHandleUnit_s>* out, avatar::avatarInst_s* actor, const Ptr<ds::dsHandleUnit_s>* handle, avatar::avatarInst_s* home, uint32_t b, uint32_t notFlying, uint32_t c) {
  const stats::statsCommon_s* stats = HomeStats(actor);
  int32_t kind = 1;
  uint32_t mask = kTargetMaskWalk;
  if (notFlying == 0 && (pinatajuice::JuiceOf(actor)->runtime.hasFlagsTo & kJuiceFlags) != 0) {
    kind = 4;
    mask = kTargetMaskFly;
  }
  HandlePtr group = *handle;
  HandlePtr result;
  ds::dsHandleUnit_s* found = *meGetClosestUnusedEnterTargetHandle(&result, actor, &group, home, KindTargets(stats, kind), mask);
  if (found == nullptr && (b == 0 || c != 0)) {
    const uint32_t targets = KindTargets(stats, kind);
    group = *handle;
    found = *support::supportPinataTargetFindNearestInGroup(&result, &group, actor, nullptr, targets, mask, 1, 2);
  }
  if (kind == 4 && found == nullptr) {
    group = *handle;
    HandlePtr* walking = meGetHomeTarget(&result, actor, &group, home, b, 1, c);
    *out = *walking;
    return out;
  }
  *out = found;
  return out;
}
DETIP_NATIVE(sub_8243C7E0, meGetHomeTarget);

// meSetExitTargetHandle(actor, home): the path target out of the home: the nearest of the home's group's exit targets
// (mask 0x8000), else (unless the body already has a path entry) its nearest walking one (16). 1 when the animal has
// one, 0 for none.
int32_t meSetExitTargetHandle(avatar::avatarInst_s* actor, avatar::avatarInst_s* home) {
  const stats::statsCommon_s* stats = HomeStats(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const HandlePtr group = pinataavatar::pinataavatarGetTargetGroup(home);
  if (group == nullptr) {
    return 0;
  }
  HandlePtr result;
  ds::dsHandleUnit_s* found = *support::supportPinataTargetFindNearestInGroup(&result, &group, actor, nullptr, stats::statsCommonGetHomeTargetsWalk(stats), kTargetMaskExit, 1, 4);
  if (found == nullptr) {
    const ds::dsList2_s& paths = AnimalBody(actor)->pinataBody.pathList;
    if (paths.top != paths.base) {
      auto* last = reinterpret_cast<entityBodyPinataPath_s*>(static_cast<uint8_t*>(paths.top) - paths.blockSize);
      if (last != nullptr && last->pathAvatar != nullptr) {
        return 1;
      }
    }
    found = *support::supportPinataTargetFindNearestInGroup(&result, &group, actor, nullptr, stats::statsCommonGetHomeTargetsWalk(stats), kTargetMaskWalk, 1, 4);
    if (found == nullptr) {
      return 0;
    }
  }
  const HandlePtr target = found;
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &target);
  return 1;
}
DETIP_NATIVE(sub_8243C980, meSetExitTargetHandle);

// entityStrategyPinataAnimalHome_meStartOnEnterPath(strategy): the animal's goals replaced by a stand (or a take off,
// 34) to its entrance target, the wait for the path (60 seconds), the path's state transitions and a turn to the
// target's position (5 seconds); an animal already inside only gets its goals cleared. The home is opened when it is
// shut.
void entityStrategyPinataAnimalHome_meStartOnEnterPath(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
  actor::actorMindGoalListClear(mind);
  if (body->flags[kFlagInside] == 0) {
    if (body->flags[kFlagFlying] == 0) {
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
    } else {
      GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
    }
    // Retail quirk: without a handle the target's owner is read from guest address 0.
    scene::scenePinataTargetUnion_s* target = HandleTarget(strategy->_home.handle);
    ml::mlVec pos;
    avatar::avatarPosGet(target->target.owner, &pos);
    const HandlePtr handle = strategy->_home.handle;
    support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &handle);
    support::supportPinataActorMindGoalAdd_WaitForPathX(mind, 0, kPathWait);
    support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
    auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
    AddTransitionGoal(mind, kTransitionPopState);
    turn->extra.tolerance = kTurnTolerance;
    turn->extra.targetPosition = pos;
    AddTransitionGoal(mind, kTransitionPath);
  }
  uint32_t open = 0;
  support::supportPinataMsg_Send_GetIsOpen(strategy->_home.target, &open);
  if (open == 0) {
    support::supportPinataMsg_Send_Open(strategy->_home.target, 1);
  }
}
DETIP_NATIVE(sub_8243CA80, entityStrategyPinataAnimalHome_meStartOnEnterPath);

// entityStrategyPinataAnimalHomeFindAnyHomeMeetingRequirements(actor): 1 when the animal has a home that meets its
// requirements: searched for once (houses, state 18, near it), then checked again on later calls.
int32_t entityStrategyPinataAnimalHomeFindAnyHomeMeetingRequirements(avatar::avatarInst_s* actor) {
  pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
  entityStrategyPinataAnimalInst_s* strategy = ActorStrategy(actor);
  if (body->flags[kFlagSearchedHome] == 0) {
    // The search's settings on the original's stack: the class test's state, then the search flags.
    const int32_t houseState = kStateHouse;
    const scene::scenePinataSearchFlags_s classes = {kSearchClassesHouses, 0, 0};
    strategy->_goHome.anyHome = scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, &houseState, &classes, 0, 0.0f, nullptr, 0, support::meDoesHomeMeetAnimalRequirementsCallback, actor, nullptr);
    body->flags[kFlagSearchedHome] = 1;
  } else {
    avatar::avatarInst_s* home = strategy->_goHome.anyHome;
    pinatajuice::pinatajuiceInst_s& juice = pinataactor::PinataActorOf(actor)->juice;
    const requirements::requirementsManagerUnit_s* set = juice.requirementsUnit;
    bool met = false;
    if (home != nullptr && set != nullptr && set->requirements[kRequirementHome] != nullptr) {
      met = requirements::requirementsMet(juice.garden, set->requirements[kRequirementHome], home, 0, actor, nullptr) != 0;
    }
    if (!met) {
      strategy->_goHome.anyHome = nullptr;
    }
  }
  return strategy->_goHome.anyHome != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_8243D3E0, entityStrategyPinataAnimalHomeFindAnyHomeMeetingRequirements);

// entityStrategyPinataAnimalHomeStrategyChanged(strategy): an animal in a scene lets its home go: off the home's
// entrance and out of its queue, the exclusion zone destroyed, the entrance handle dropped. (The original reads the
// scene's pinata workspace before it tests the scene.)
void entityStrategyPinataAnimalHomeStrategyChanged(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* home = strategy->_home.target;
  app::appScene_s* scene = actor->scene;
  if (scene == nullptr) {
    return;
  }
  scene::scenePinataTargetWorkspace_s* targets = app::appSceneGetPinataTargets(scene);
  if (home != nullptr) {
    ds::dsList2_s* queue = QueueList(home);
    support::supportPinataEntrance_s* entrance = support::supportPinataMsg_Send_GetEntrance(home);
    if (entrance != nullptr && strategy->_home.handle != nullptr) {
      const HandlePtr handle = strategy->_home.handle;
      support::supportPinataEntranceInUseEntryHandleRemove(entrance, &handle, actor);
    }
    if (queue != nullptr) {
      LeaveQueue(queue, actor);
    }
  }
  entityStrategyPinataAnimalHome_meAStarExclusionZoneDestroy(strategy);
  strategy->_home.target = nullptr;
  ReleaseHandle(targets->handleWorkspace, &strategy->_home.handle);
}
DETIP_NATIVE(sub_8243D4D8, entityStrategyPinataAnimalHomeStrategyChanged);

// meApproachOrLoiter(strategy): an animal with an entrance target approaches it (sub state 74); one whose handle has
// lost its target lets it go, and it loiters (84).
void meApproachOrLoiter(entityStrategyPinataAnimalInst_s* strategy) {
  ds::dsHandleUnit_s* handle = strategy->_home.handle;
  if (handle != nullptr) {
    if (handle->object != nullptr) {
      SetSubState(strategy, kSubStateApproach);
      return;
    }
    ReleaseHandle(Handles(Actor(strategy)), &strategy->_home.handle);
  }
  SetSubState(strategy, kSubStateLoiter);
}
DETIP_NATIVE(sub_8243D5A0, meApproachOrLoiter);

// entityStrategyPinataAnimalHome_meAStarExclusionZoneDestroy(strategy): the home's A* exclusion circle taken away.
void entityStrategyPinataAnimalHome_meAStarExclusionZoneDestroy(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_home._aStarZone.isRegistered == 0) {
    return;
  }
  const float radius = strategy->_home._aStarZone.radius;
  // The original leaves r5 (a) unset and passes 35 in r8 (data); stage 1 passed it in r7 (near) instead.
  support::supportPinataAStarDoExclusionZoneCircle(Actor(strategy)->scene, &strategy->_home._aStarZone.wp, 0, 0, 0, kExclusionZoneData, radius);
  strategy->_home._aStarZone.isRegistered = 0;
}
DETIP_NATIVE(sub_8243D788, entityStrategyPinataAnimalHome_meAStarExclusionZoneDestroy);

// entityStrategyPinataAnimalHome_meWalkToWalkPath(strategy, home, handle, speed): the animal walks at speed to the
// start of the path its handle's target holds, remembered in lastDestinationBODGE. An animal outside the garden, or an
// animal class one, is willing to cross boundaries; an animal class one also moves close when it fails and ignores the
// close enough check. The move's result.
uint32_t entityStrategyPinataAnimalHome_meWalkToWalkPath(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* home, const Ptr<ds::dsHandleUnit_s>* handle, float speed) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::scenePinataTargetUnion_s* target = HandleTarget(*handle);
  // Retail quirk: without a target the position is read from guest address 8.
  const ml::mlVec* pos = &target->target.pos;
  uint32_t avoid = PinataBody(ActorBody(actor))->flags[kFlagInGarden] == 0 ? 1u : 0u;
  if (support::supportPinataTagClassify(actor->_pinata.tag) == kClassAnimal) {
    avoid = 1;
  }
  strategy->_goHome.lastDestinationBODGE = *pos;
  entityStrategyPinataAnimalMoveContext_s move;
  move.decel = 1;
  move.animalStrategy = strategy;
  move.radiusThreshold = kNoRadius;
  move.isPlayerDirected = 0;
  move.allowClipping = 1;
  move.urgency = speed;
  move.startMovingQuickly = 1;
  move.finishWhenStationary = 1;
  move.ignoreObstructions = 0;
  move.useFrontPosition = 0;
  move.selectPointGrabFlags = 1;
  move.moveCloseWhenFail = 0;
  move.failIfCantMatchTargetMoveMode = 0;
  move.obeyNoFlyPeriod = 1;
  move.startFromRun = 1;
  move.forceGardenRegion = 0;
  move.moveMask = 1;
  move.ignoreActorOccupancy = 0;
  move.isWillingToCrossBoundaries = avoid;
  move.makeDestinationSafe = 0;
  move.ignoreCloseEnoughCheck = 1;
  if (support::supportPinataTagClassify(actor->_pinata.tag) == kClassAnimal) {
    move.moveCloseWhenFail = 1;
    move.ignoreCloseEnoughCheck = 1;
  }
  return static_cast<uint32_t>(meMoveToPosition(&move, pos));
}
DETIP_NATIVE(sub_8243DA78, entityStrategyPinataAnimalHome_meWalkToWalkPath);

// meGetClosestUnusedEnterTargetHandle(out, avatar, handle, home, targets, mask): of the home's entrance targets of the
// group (handle) that match targets and mask, the one the fewest queued animals use (the first unused one when none
// is used). Every candidate handle is released; out holds the pick (null for none) and is returned.
Ptr<ds::dsHandleUnit_s>* meGetClosestUnusedEnterTargetHandle(Ptr<ds::dsHandleUnit_s>* out, avatar::avatarInst_s* avatar, const Ptr<ds::dsHandleUnit_s>* handle, avatar::avatarInst_s* home, uint32_t targets, uint32_t mask) {
  const HandlePtr group = *handle;
  scene::scenePinataTargetWorkspace_s* workspace = Targets(avatar);
  ds::dsList2_s* list = support::supportPinataTargetGetAllTargetsInGroup(workspace, &group, targets, mask);
  if (list == nullptr) {
    *out = nullptr;
    return out;
  }
  support::supportPinataEntrance_s* entrance = support::supportPinataMsg_Send_GetEntrance(home);
  ds::dsHandleUnit_s* best = nullptr;
  int32_t bestUses = -1;
  while (list->top != list->base) {
    auto* slot = reinterpret_cast<HandlePtr*>(static_cast<uint8_t*>(list->base));
    ds::dsHandleUnit_s* target = *slot;
    int32_t uses = 0;
    for (support::supportPinataEntranceEntry_s* entry = EntriesBegin(entrance); entry < EntriesEnd(entrance); ++entry) {
      if (entry->target == target) {
        ++uses;
      }
    }
    if (uses < bestUses || (bestUses == -1 && uses == 0)) {
      best = target;
      bestUses = uses;
    }
    // dsHandleCompare, inlined by the original.
    ReleaseHandle(workspace->handleWorkspace, slot);
    ds::dsList2RemoveBlockQuick(list, static_cast<uint8_t*>(list->base));
  }
  ds::dsList2Destruct(list);
  gl::glMemFree(list);
  *out = best;
  return out;
}
DETIP_NATIVE(sub_8243D608, meGetClosestUnusedEnterTargetHandle);

// entityStrategyPinataAnimalHome_meFlyToFlyPath(strategy, home, handle): the home's fly path: without one the handle
// is cleared. With one the animal takes off, sets its path target and lands on the path (type 5, 120 to 180 seconds),
// its start in the garden or not as the target type wants.
void entityStrategyPinataAnimalHome_meFlyToFlyPath(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, Ptr<ds::dsHandleUnit_s>* handle) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  const HandlePtr path = static_cast<ds::dsHandleUnit_s*>(AskHome(home, kMsgGetFlyPath));
  if (path == nullptr) {
    *handle = nullptr;
    return;
  }
  scene::scenePinataTargetUnion_s* target = HandleTarget(*handle);
  const uint32_t inGarden = support::supportPinataTargetTypeStartOfPathMustBeInGarden(target->target.type) != 0 ? 3u : 0u;
  actor::actorMindGoalListClear(mind);
  GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
  const HandlePtr pathTarget = *handle;
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &pathTarget);
  support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, kLandAtFlyPath, &path, 0, static_cast<int32_t>(inGarden), kLandMin, kLandMax, kNoRadius);
}
DETIP_NATIVE(sub_8243D980, entityStrategyPinataAnimalHome_meFlyToFlyPath);

// entityStrategyPinataAnimalHome_meMoveToHoldingArea(strategy, home, a, b, outFlying, speed): the animal waits near the
// home: a point near the home's front (within twice the home's size) is picked, or its own place when it is nearer
// the home than that point; it goes there (walking or flying) at speed, and is not flying in. 0 when no point was
// found.
int32_t entityStrategyPinataAnimalHome_meMoveToHoldingArea(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, uint32_t a, [[maybe_unused]] uint32_t b, uint32_t* outFlying, float speed) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec front;
  support::supportPinataAvatarFrontGetPosition(actor, home, &front, 0, 0);
  const float size = ModelSize(home);
  ml::mlVec point;
  const int32_t found = support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &point, &front, a, 0, 0, 0, 0.0f, size * kHoldingFactor);
  if (found == 0) {
    return 0;
  }
  const float toHome = avatar::avatarPosGetDistanceToAvatarSqr(actor, home);
  const float pointToHome = avatar::avatarPosGetDistanceToPointSqr(home, &point);
  if (!(toHome > pointToHome)) {
    avatar::avatarPosGet(actor, &point);
  }
  strategy->_goHome.lastDestinationBODGE = point;
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = 3;
  context.urgency = speed;
  context.decel = 0;
  context.allowClipping = 1;
  context.makeDestinationSafe = 0;
  meMoveToPosition(&context, &point);
  *outFlying = 0;
  return found;
}
DETIP_NATIVE(sub_8243D7E8, entityStrategyPinataAnimalHome_meMoveToHoldingArea);

// meGetAndReserveHomeTarget(strategy, home, releaseLost): the animal's entrance handle checked (a lost target's
// handle released; with releaseLost a held one is failed and let go), then the home target for it found and, unless
// it is queued already, reserved in the home's queue (the entry's old handle released, the target's count raised).
// The target, or null.
ds::dsHandleUnit_s* meGetAndReserveHomeTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, uint32_t releaseLost) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataEntrance_s* queue = HomeQueue(home);
  ds::dsHandleUnit_s* held = strategy->_home.handle;
  if (held != nullptr) {
    if (held->object == nullptr) {
      ReleaseHandle(Handles(actor), &strategy->_home.handle);
    } else if (releaseLost != 0) {
      entityStrategyPinataAnimalHomeFailX(strategy);
      entityStrategyPinataAnimalHomeStrategyChanged(strategy);
    }
  }
  ds::dsHandleUnit_s* target = nullptr;
  const HandlePtr group = pinataavatar::pinataavatarGetTargetGroup(home);
  if (group != nullptr) {
    HandlePtr result;
    target = *meGetHomeTarget(&result, actor, &group, home, 1, 0, strategy->_home.highPriority);
  }
  if (FindQueueEntryByAvatar(queue, actor) != nullptr || target == nullptr) {
    return target;
  }
  support::supportPinataEntrance_s* queueNow = HomeQueue(home);
  ds::dsHandleWorkspace_s* handles = Handles(queueNow->avatar);
  auto* entry = static_cast<support::supportPinataEntranceEntry_s*>(ds::dsList2InsertAndClear(&queueNow->inUse));
  ds::dsHandleUnit_s* old = entry->target;
  if (target != old) {
    if (old != nullptr) {
      ReleaseHandle(handles, &entry->target);
    }
    ++target->refCount;
    entry->target = target;
  }
  entry->user = actor;
  return target;
}
DETIP_NATIVE(sub_8243DBA0, meGetAndReserveHomeTarget);

// entityStrategyPinataAnimalHomeMoveToEntrance(strategy, home, a, takeOver, speed): the animal heads for its home: the
// target reserved for it, else (allowed to take over) the target of the animal queued on the home's target, which is
// told to leave the queue (575), and reserved again. It flies along a fly path or walks the walk path to the target,
// whose handle it keeps; without a target it waits at the holding area. 1 when it moves.
int32_t entityStrategyPinataAnimalHomeMoveToEntrance(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home, [[maybe_unused]] uint32_t a, uint32_t takeOver, float speed) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::scenePinataTargetWorkspace_s* targets = Targets(actor);
  const int32_t kind = support::supportPinataTagClassify(actor->_pinata.tag);
  strategy->_home.target = home;
  strategy->_home.highPriority = takeOver;
  const uint32_t notAnimal = kind != kClassAnimal ? 1u : 0u;
  HandlePtr target = meGetAndReserveHomeTarget(strategy, home, 1);
  if (target == nullptr && takeOver != 0) {
    const HandlePtr homeGroup = pinataavatar::pinataavatarGetTargetGroup(home);
    if (homeGroup != nullptr) {
      HandlePtr result;
      target = *meGetHomeTarget(&result, actor, &homeGroup, home, 1, 0, takeOver);
    }
    if (target != nullptr) {
      support::supportPinataEntrance_s* queue = HomeQueue(home);
      support::supportPinataEntranceEntry_s* entry = FindQueueEntryByTarget(queue, target);
      avatar::avatarInst_s* queued = entry != nullptr ? entry->user.get() : nullptr;
      // Retail quirk: with no animal queued on the target the message goes to guest address 0's class.
      obj::objMsg_s leave;
      obj::objMsgInit(&leave, kMsgLeaveQueue);
      actor::SendMsg(queued, &leave);
      target = meGetAndReserveHomeTarget(strategy, home, 1);
    }
  }
  int32_t moved = 0;
  bool reached = false;
  if (target != nullptr) {
    moved = 1;
    scene::scenePinataTargetUnion_s* pathTarget = HandleTarget(target);
    if (pathTarget->target.type == kTargetTypeFlyPath) {
      entityStrategyPinataAnimalHome_meFlyToFlyPath(strategy, home, &target);
      strategy->_home.isFlyApproachingEntryTarget = 1;
    } else {
      entityStrategyPinataAnimalHome_meWalkToWalkPath(strategy, home, &target, speed);
      strategy->_home.isFlyApproachingEntryTarget = 0;
    }
    reached = target != nullptr;
  }
  if (!reached) {
    moved = entityStrategyPinataAnimalHome_meMoveToHoldingArea(strategy, home, notAnimal, 0, &strategy->_home.isFlyApproachingEntryTarget, speed);
  } else {
    scene::scenePinataTargetGroupHandleCopy(targets, &target, &strategy->_home.handle);
  }
  strategy->_home.target = home;
  return moved;
}
DETIP_NATIVE(sub_8243BCA0, entityStrategyPinataAnimalHomeMoveToEntrance);

// entityStrategyPinataAnimalHomeEnterInit(strategy, mode, notFlyingOnly): entering the offered home: the home state
// reset. Mode 0 counts the babies going in with the animal (and an adult's home scale is 1); 1 and 5 set the home
// scale and leave the home open (1) or shut (5); 4 counts one. A garden family helper always leaves it open. A lost
// entrance handle is let go and a home target reserved; then the animal approaches or loiters.
void entityStrategyPinataAnimalHomeEnterInit(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode, uint32_t notFlyingOnly) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  scene::scenePinataTargetWorkspace_s* targets = Targets(actor);
  strategy->_home.walkToFreeSpaceOnExit = 1;
  strategy->_home.requiredBeds = 0;
  strategy->_home.hasEntered = 0;
  strategy->_home.canKickEntryTargetUsers = 0;
  strategy->_home.highPriority = notFlyingOnly;
  strategy->_home.target = strategy->_now.target;
  switch (mode) {
    case 0: {
      strategy->_home.requiredBeds = 1;
      pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
      pinataactor::pinataactorCountFollowingBabies_s count{1, 0, juice};
      ds::dsListIterateAll(juice->juiceRelations.units, pinatajuice::meCountFollowingBabies, &count);
      strategy->_home.requiredBeds += count.count;
      if (actor->_pinata.tagClass == 0) {
        body->pinataBody.urgency = 1.0f;
      }
      break;
    }
    case 1:
      body->pinataBody.urgency = 1.0f;
      strategy->_home.walkToFreeSpaceOnExit = 1;
      break;
    case 4:
      strategy->_home.requiredBeds = 1;
      break;
    case 5:
      body->pinataBody.urgency = 1.0f;
      strategy->_home.walkToFreeSpaceOnExit = 0;
      break;
    default:
      break;
  }
  if (support::supportPinataTagIsGardenFamilyHelper(actor->_pinata.tag) != 0) {
    strategy->_home.walkToFreeSpaceOnExit = 0;
  }
  ds::dsHandleUnit_s* held = strategy->_home.handle;
  if (held == nullptr || held->object == nullptr) {
    if (held != nullptr) {
      ReleaseHandle(targets->handleWorkspace, &strategy->_home.handle);
    }
    const HandlePtr target = meGetAndReserveHomeTarget(strategy, strategy->_home.target, 1);
    if (target != nullptr) {
      scene::scenePinataTargetGroupHandleCopy(targets, &target, &strategy->_home.handle);
    }
  }
  meApproachOrLoiter(strategy);
}
DETIP_NATIVE(sub_8243BE90, entityStrategyPinataAnimalHomeEnterInit);

// entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy): the home visit goes on, by the sub state. An entrance
// handle whose target is gone is let go first; without a home, or (outside sub states 79 to 85) without an entrance
// target, the animal is at home (85). Approach and the queue wait for room in the home; the animal joins the queue,
// goes in when first, stays inside or comes out (79 to 83 take it out and away). 1 when the visit is over (sub state
// 56 or 85), else 0.
int32_t entityStrategyPinataAnimalHomeEnterOrLeaveTickX(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
  scene::scenePinataTargetWorkspace_s* targets = Targets(actor);
  bool hasTarget = false;
  if (strategy->_home.handle != nullptr) {
    if (strategy->_home.handle->object == nullptr) {
      ReleaseHandle(targets->handleWorkspace, &strategy->_home.handle);
    } else {
      hasTarget = true;
    }
  }
  const uint32_t subState = static_cast<uint32_t>(strategy->subState);
  avatar::avatarInst_s* home = strategy->_home.target;
  if (subState != kSubStateDone && subState != kSubStateAtHome) {
    const bool outward = subState >= kSubStateExitPath && subState <= kSubStateLoiter;
    if (outward ? home == nullptr : (home == nullptr || !hasTarget)) {
      SetSubState(strategy, kSubStateAtHome);
      return 1;
    }
  }
  uint32_t result = 0;
  switch (subState) {
    case kSubStateApproach:
      if (!HomeHasRoom(strategy, home)) {
        entityStrategyPinataAnimalMoveAbort(strategy);
        SetSubState(strategy, kSubStateDone);
        break;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        SetSubState(strategy, result == 0 ? kSubStateDone : kSubStateQueue);
      }
      break;
    case kSubStateLoiter: {
      if (!GoalListEmpty(mind)) {
        break;
      }
      if (!HomeHasRoom(strategy, home)) {
        SetSubState(strategy, kSubStateDone);
        break;
      }
      const HandlePtr target = meGetAndReserveHomeTarget(strategy, home, 1);
      if (target != nullptr) {
        scene::scenePinataTargetGroupHandleCopy(targets, &target, &strategy->_home.handle);
      }
      meApproachOrLoiter(strategy);
      break;
    }
    case kSubStateEnter: {
      if (!HomeHasRoom(strategy, home)) {
        NoRoom(strategy);
        break;
      }
      if (!GoalListEmpty(mind)) {
        break;
      }
      const uint8_t flying = body->flags[kFlagFlying];
      if (body->flags[kFlagInside] == 0) {
        SetSubState(strategy, kSubStateExitPath);
        break;
      }
      uint32_t open = 0;
      if (support::supportPinataMsg_Send_GetIsOpen(home, &open) != 0 || open != 0 || flying != 0) {
        SetSubState(strategy, kSubStateInside);
        break;
      }
      support::supportPinataMsg_Send_Open(home, 1);
      break;
    }
    case kSubStateQueue:
      if (!HomeHasRoom(strategy, home)) {
        NoRoom(strategy);
        break;
      }
      if (!GoalListEmpty(mind)) {
        break;
      }
      if (FirstInQueue(QueueList(home), actor)) {
        SetSubState(strategy, kSubStateEnter);
        break;
      }
      AddWait(mind, kQueueWaitMin, 1.0f);
      break;
    case kSubStateInside: {
      if (!HomeHasRoom(strategy, home)) {
        NoRoom(strategy);
        break;
      }
      if (!GoalListEmpty(mind)) {
        break;
      }
      if (body->flags[kFlagComesOut] == 0) {
        SetSubState(strategy, kSubStateAtHome);
        break;
      }
      if (strategy->_home.requiredBeds != 0) {
        if (!HomeTakesIn(strategy->_home.target, 1, Actor(strategy))) {
          SetSubState(strategy, kSubStateExitPath);
          break;
        }
      }
      // The food source the animal is for others leaves the partition while it is in.
      scene::scenePinataFoodSource_s* placed = strategy->_selfFoodSource;
      if (placed != nullptr && (placed->flags & scene::kFoodSourceEnabled) != 0) {
        app::appScene_s* scene = placed->manager->scene;
        placed->flags &= ~scene::kFoodSourceEnabled;
        scene::_scenePartitionCubeRemoveOccupancy(app::appSceneGetPartitionCubeWorkspace(scene), &placed->partition, &placed->partition.occupiedMin, &placed->partition.occupiedMax);
      }
      SetSubState(strategy, kSubStateDone);
      break;
    }
    case kSubStateFindExit:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kSubStateFindExit);
      }
      break;
    case kSubStateExitReady: {
      // Whether the home's door is open (message 266, answered at +4). Retail quirk: the original does not clear the
      // answer before sending; natively it starts at 0.
      support::supportPinataMsgGetIsOpen_s msg{};
      obj::objMsgInit(&msg.head, kMsgMayLeave);
      actor::SendMsg(home, &msg.head);
      if (msg.open == 0) {
        support::supportPinataMsg_Send_Open(home, 0);
        break;
      }
      if (meSetExitTargetHandle(actor, home) != 0) {
        SetSubState(strategy, kSubStateExitPath);
      }
      break;
    }
    case kSubStateExitPath: {
      if (!GoalListEmpty(mind)) {
        break;
      }
      support::supportPinataEntrance_s* entrance = support::supportPinataMsg_Send_GetEntrance(home);
      if (entrance != nullptr && strategy->_home.handle != nullptr) {
        const HandlePtr handle = strategy->_home.handle;
        support::supportPinataEntranceInUseEntryHandleRemove(entrance, &handle, actor);
      }
      if (body->flags[kFlagComesOut] != 0) {
        AddWait(mind, kOutsideWaitMin, kOutsideWaitMax);
        SetSubState(strategy, kSubStateFindExit);
        break;
      }
      HomeChecksOut(strategy->_home.target, Actor(strategy), 1);
      if (strategy->_home.walkToFreeSpaceOnExit == 0) {
        entityStrategyPinataAnimalHomeFailX(strategy);
        SetSubState(strategy, kSubStateDone);
      } else {
        SetSubState(strategy, kSubStateWalkAway);
      }
      break;
    }
    case kSubStateWalkIn:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        break;
      }
      if (result == 0) {
        SetSubState(strategy, kSubStateInside);
      } else if (strategy->_home.walkToFreeSpaceOnExit != 0) {
        SetSubState(strategy, kSubStateWalkAway);
      } else {
        entityStrategyPinataAnimalHomeFailX(strategy);
        SetSubState(strategy, kSubStateDone);
      }
      break;
    case kSubStateWalkAway:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        SetSubState(strategy, kSubStateDone);
      }
      break;
    default:
      break;
  }
  const uint32_t now = static_cast<uint32_t>(strategy->subState);
  return now == kSubStateDone || now == kSubStateAtHome ? 1 : 0;
}
DETIP_NATIVE(sub_8243C008, entityStrategyPinataAnimalHomeEnterOrLeaveTickX);

// entityStrategyPinataAnimalHome_meSetSubState(strategy, subState): the home visit's sub state set and started, for
// the home the strategy was offered (_now's target). 56 leaves the queue and the entrance; 74 walks to the entrance
// target's path (77 when already inside or flying, 78 when already there); 76 is in (off the queue, the exclusion zone
// and the path cost zone gone, the home scale back); 77 counts the visit and starts on the path in; 78 joins the queue
// (77 when first, else a short wait); 79 jumps to the path out and tells the home; 80 walks off near where it is; 81
// walks to the home's target; 82 puts the placed food source back and shuts the home; 83 lets the entrance go and
// reserves a target to come out at (82, else a 5 second wait); 84 turns to the home and waits; 85 fails the visit.
void entityStrategyPinataAnimalHome_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* home = strategy->_now.target;
  actor::actorBodyInst_s* body = ActorBody(actor);
  pinataactor::pinataactorBodyInst_s* pinataBody = PinataBody(body);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateLoiter:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, home, 1.0f);
      AddWait(mind, 1.0f, 5.0f);
      return;
    case kSubStateApproach: {
      scene::scenePinataTargetUnion_s* target = HandleTarget(strategy->_home.handle);
      if (pinataBody->flags[kFlagInside] != 0 || pinataBody->flags[kFlagFlying] != 0) {
        SetSubState(strategy, kSubStateEnter);
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      // Retail quirk: without a target its position is read from guest address 8.
      const ml::mlVec delta = target->target.pos - pos;
      const float scale = BodyScale(body);
      const float near = scale * scale;
      const float distance = LengthSq(delta);
      if (distance < near) {
        SetSubState(strategy, kSubStateQueue);
        return;
      }
      const HandlePtr handle = strategy->_home.handle;
      entityStrategyPinataAnimalHome_meWalkToWalkPath(strategy, home, &handle, kWalkPathSpeed);
      return;
    }
    case kSubStateQueue: {
      ds::dsList2_s* queue = QueueList(home);
      support::supportPinataQueueJoin(queue, actor, strategy->_home.canKickEntryTargetUsers != 0 ? 1u : 0u);
      if (FirstInQueue(queue, actor)) {
        SetSubState(strategy, kSubStateEnter);
        return;
      }
      AddWait(mind, kQueueWaitMin, 1.0f);
      return;
    }
    case kSubStateEnter:
      if (strategy->_home.hasEntered == 0) {
        // The visit counts as failed until the animal is in (entityStrategyPinataAnimalHomeFailX takes it back): the
        // mind's trapped test is held off meanwhile.
        entityMindPinataAnimalInst_s* ownMind = AnimalMind(actor);
        pinataactor::pinataactorBodyInst_s* ownBody = PinataBody(ActorBody(actor));
        --ownMind->_trapped.enabledRefCount;
        ++strategy->_proximity.disabledCount;
        ownBody->flags[kFlagHomeFailed] = 1;
        strategy->_home.hasEntered = 1;
      }
      entityStrategyPinataAnimalHome_meStartOnEnterPath(strategy);
      return;
    case kSubStateInside: {
      ds::dsList2_s* queue = QueueList(home);
      if (pinataBody->flags[kFlagKeepsOutside] == 0 && actor->_pinata.tagClass == 0) {
        pinataBody->flags[kFlagEnteredHome] = 1;
      }
      entityStrategyPinataAnimalHome_meAStarExclusionZoneDestroy(strategy);
      avatar::avatarInst_s* self = Actor(strategy);
      scene::scenePathObjectClearExtraCostZone(self->_pathObject.pathObject);
      if (self->_pinata.tagClass == 0) {
        AnimalBody(actor)->pinataBody.urgency = 1.0f;
      }
      LeaveQueue(queue, actor);
      auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
      goal->extra.direction = 0;
      goal->extra.postEscapeDirection = 0;
      goal->extra.stopMinTime = 0.0f;
      goal->extra.stopMaxTime = 0.0f;
      return;
    }
    case kSubStateExitPath: {
      if (actor->_pinata.tagClass == 0) {
        AnimalBody(actor)->pinataBody.urgency = 1.0f;
      }
      AddGoal(mind, actor::actorMindGoalId_JumpToPath);
      support::supportPinataActorMindGoalAdd_WaitForPathX(mind, 1, kNoTime);
      AddTransitionGoal(mind, kTransitionPath);
      auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
      goal->extra.stopMinTime = 0.0f;
      goal->extra.direction = 1;
      goal->extra.stopMaxTime = 0.0f;
      goal->extra.postEscapeDirection = 0;
      HomeChecksOut(strategy->_home.target, Actor(strategy), 0);
      return;
    }
    case kSubStateWalkAway: {
      if (pinataBody->flags[kFlagFlying] != 0) {
        entityStrategyPinataAnimalHomeFailX(strategy);
        SetSubState(strategy, kSubStateDone);
        return;
      }
      const float scale = BodyScale(body);
      entityStrategyPinataAnimalHomeFailX(strategy);
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      ml::mlVec point;
      if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &point, &pos, 1, 0, 0, 0, scale * kWalkAwayMin, scale * kWalkAwayMax) == 0) {
        SetSubState(strategy, kSubStateDone);
        return;
      }
      strategy->_goHome.lastDestinationBODGE = point;
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      context.urgency = 1.0f;
      context.allowClipping = 1;
      context.makeDestinationSafe = 0;
      meMoveToPosition(&context, &point);
      return;
    }
    case kSubStateWalkIn: {
      if (pinataBody->flags[kFlagFlying] != 0) {
        entityStrategyPinataAnimalHomeFailX(strategy);
        SetSubState(strategy, kSubStateDone);
        return;
      }
      // Retail quirk: without a home target the walk goes to whatever the frame held (zero here).
      ml::mlVec pos{};
      const HandlePtr homeGroup = pinataavatar::pinataavatarGetTargetGroup(home);
      if (homeGroup != nullptr) {
        HandlePtr result;
        ds::dsHandleUnit_s* found = *meGetHomeTarget(&result, actor, &homeGroup, home, 0, 0, 0);
        if (found != nullptr) {
          pos = HandleTarget(found)->target.pos;
        }
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      context.urgency = 1.0f;
      context.allowClipping = 1;
      context.ignoreObstructions = 1;
      context.makeDestinationSafe = 0;
      meMoveToPosition(&context, &pos);
      return;
    }
    case kSubStateExitReady: {
      scene::scenePinataFoodSource_s* placed = strategy->_selfFoodSource;
      if (placed != nullptr && (placed->flags & scene::kFoodSourceEnabled) == 0) {
        PutBackPlacedSource(placed);
      }
      support::supportPinataMsg_Send_Open(home, 0);
      return;
    }
    case kSubStateFindExit: {
      support::supportPinataEntrance_s* entrance = support::supportPinataMsg_Send_GetEntrance(home);
      if (entrance != nullptr && strategy->_home.handle != nullptr) {
        const HandlePtr handle = strategy->_home.handle;
        support::supportPinataEntranceInUseEntryHandleRemove(entrance, &handle, actor);
      }
      const HandlePtr target = meGetAndReserveHomeTarget(strategy, home, 0);
      if (target == nullptr) {
        AddWait(mind, 5.0f, 5.0f);
        return;
      }
      scene::scenePinataTargetGroupHandleCopy(Targets(actor), &target, &strategy->_home.handle);
      SetSubState(strategy, kSubStateExitReady);
      return;
    }
    case kSubStateAtHome:
      entityStrategyPinataAnimalHome_meAStarExclusionZoneDestroy(strategy);
      entityStrategyPinataAnimalHomeFailX(strategy);
      return;
    case kSubStateDone: {
      if (home == nullptr) {
        return;
      }
      // Retail quirk: the entrance is not tested before the handle is removed from it.
      support::supportPinataEntrance_s* entrance = support::supportPinataMsg_Send_GetEntrance(home);
      LeaveQueue(QueueList(home), actor);
      const HandlePtr handle = strategy->_home.handle;
      support::supportPinataEntranceInUseEntryHandleRemove(entrance, &handle, actor);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8243CBD8, entityStrategyPinataAnimalHome_meSetSubState);

}  // namespace detip::native::entity
