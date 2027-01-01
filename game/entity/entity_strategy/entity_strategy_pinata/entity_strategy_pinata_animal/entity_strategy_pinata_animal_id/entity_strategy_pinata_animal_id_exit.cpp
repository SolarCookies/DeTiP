// entity_strategy_pinata_animal_id_exit, native: the Exit strategy: an animal (or a helper) leaves the garden. The
// wander or do something step after a failed exit (82459E80) the link order put in the FindPlayMate file; it lives here
// (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_exit.cpp).

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id03.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id03.h"
#include "game/garden/garden_entrypoint_types.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_target.h"
#include "game/tags/ruffian_tags.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id03;

namespace {

constexpr int32_t kStrategyIdWander = 1235;
constexpr int32_t kStrategyIdExit = 1096;
constexpr int32_t kStrategyMoveOutOfWay = 1139;
constexpr int32_t kStrategyRuffianExit = 1223;
constexpr int32_t kStrategyHelperWork = 1212;

// The exit's sub states.
constexpr uint32_t kStateStart = 3;              // the exit starts: the way out is chosen
constexpr uint32_t kStateToHubKind2 = 25;        // the walk to the exit's hub, by the hub's kind
constexpr uint32_t kStateFollowPath = 27;        // along the vertex path or the exit's path target (goal 20 told 1)
constexpr uint32_t kStateFollowPathReverse = 28; // the same the other way (goal 20 told 0)
constexpr uint32_t kStateSelfDestruct = 35;
constexpr uint32_t kStateDone = 52;
constexpr uint32_t kStateToHubKind1 = 58;
constexpr uint32_t kStateGiveUp = 62;            // the way out failed: the animal does something else
constexpr uint32_t kStateToHubKind3 = 74;
constexpr uint32_t kStateScout = 127;            // the animal scouts towards the exit's path target
constexpr uint32_t kStateWalkOut = 134;
constexpr uint32_t kStateBlocked = 139;          // the way is blocked: the animal shrugs and tries again
constexpr uint32_t kStateWait = 151;
constexpr uint32_t kStateToHubOther = 162;
constexpr uint32_t kStateAway = 164;

constexpr uint32_t kRelationshipParent = 3;
constexpr uint32_t kAbilityBeingPaid = 19;
constexpr uint32_t kTagClassStays = 2;    // supportPinataTagClassify: a tag of this class waits rather than gives up

constexpr int32_t kTagStoryAnimal = 140;
constexpr int32_t kTagHelper388 = 388;
constexpr uint32_t kStatNoVisitors = 9032;

constexpr uint32_t kHappyEventBlocked = 2;
constexpr uint32_t kHappyEventPriority = 32000;
constexpr uint32_t kHealthEventGaveUp = 9;
constexpr uint32_t kLookIconSlot = 16;

constexpr float kExitRadius = 80.0f;         // 0x821616C8
constexpr float kFlyHeight = 60.0f;          // 0x821611C0
constexpr float kFlyAboveSize = 10.0f;       // 0x8210A9F4
constexpr float kExitWalkUrgency = 1.5f;     // 0x820F5AA8, for a hungry animal (state 2)
constexpr float kExitArriveRadius = 16.0f;   // 0x8200843C
constexpr float kExitSelectRange = 48.0f;    // 0x82161844
constexpr float kVisitWaitFloor = 43200.0f;  // 0x821618F0
constexpr float kShrugTime = 7.0f;           // 0x82161188
constexpr float kSelectNear = 40.0f;         // 0x820E6E9C
constexpr float kWanderBlockTime = 60.0f;

// The entry points of an entry point asset (db type 2): the index of each (+4) and the tag it wants (+16, 1 any). A
// record of the original's asset data that a native loader fills.
constexpr uint32_t kEntryPointCount = 256;
constexpr uint32_t kStatEntryPoint = 29;  // the player stat that opens an entry point to a tag

// The interrupts the exit handles one at a time, and the masks it handles together (0x820E6EA0, and 0x820E6EA8 for a
// hungry animal).
constexpr uint32_t kInterruptHit = 0x10000004;
constexpr uint32_t kInterruptStop = 0x10000002;  // with a hit, it ends a first visit's exit
constexpr uint32_t kInterruptMoveOutOfWay = 0x12000000;
constexpr uint32_t kInterruptMoving = 0x10000080;
constexpr interruptMask_s kInterruptMasks = {{0x140005AEu, 0x20000000u}};
constexpr interruptMask_s kInterruptMasksHungry = {{0x100005A6u, 0x20000000u}};

// The two strategies an exiting visitor may be distracted by (0x820E6EB0).
constexpr int32_t kDistractions[] = {1105, 1125};

// The garden region the exit leads to, and the hub kinds.
constexpr uint32_t kRegionExit = 3;

// What meCountById counts: the relationships of an id.
struct countById_s {
  uint32_t id;
  uint32_t count;
};

bool IsHubWalk(uint32_t subState) {
  return subState == kStateToHubKind2 || subState == kStateToHubKind1 || subState == kStateToHubKind3 || subState == kStateToHubOther;
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalIdExit_meSetSubState(strategy, subState);
}

// The garden way points of the actor (its juice's garden).
garden::gardenMain_s* WayPoints(avatar::avatarInst_s* actor) {
  return pinataactor::PinataActorOf(actor)->juice.garden;
}

// The player the story reads stats of (the guest's while a guest plays and has one, else the local one).
player::playerInst_s* StoryPlayer() {
  return player::playerWorkspaceGetStoryPlayer();
}

// meFinishedExiting(strategy): the body's leaving flag cleared (and the working flag for the helpers 384, 388, 389, 394
// and 401); the helper is home.
void meFinishedExiting(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  uint8_t* flags = ActorBodyFlags(actor);
  flags[kFlagLeaving] = 0;
  switch (tag) {
    case 384:
    case 388:
    case 389:
    case 394:
    case 401:
      flags[kFlagHelperWorking] = 0;
      break;
    default:
      break;
  }
  support::supportPinataHelperArriveAtHome(actor);
}
DETIP_NATIVE(sub_82459890, meFinishedExiting);

// meStartSmashing(strategy): a smash already going counts one more (sub state 151); otherwise the body's smashing flag
// set and the smashing starts (3).
void meStartSmashing(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_exit.doingSmashing != 0) {
    ++strategy->_exit.smashCount;
    SetSubState(strategy, kStateWait);
    return;
  }
  ActorBodyFlags(Actor(strategy))[kFlagSmashing] = 1;
  SetSubState(strategy, kStateStart);
  strategy->_exit.doingSmashing = 1;
}
DETIP_NATIVE(sub_82459A60, meStartSmashing);

// meGetPathHandleFromHub(strategy): the path target the animal leaves by: the target of the hub's kind (1 other paths
// by mask 1024 at the fly path size, 2 flying at the climb size by mask 8, 3 other paths by mask 16, else climbing at
// the walk path size by mask 32) nearest the hub, then the target at that path's other end nearest the animal. It
// becomes the exit's handle: the old one released, the new one counted.
void meGetPathHandleFromHub(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  avatar::avatarInst_s* gardenAvatar = app::appSceneGetFirstBackground(scene);
  const Ptr<ds::dsHandleUnit_s> group = pinatabg::PinataBgOf(gardenAvatar)->targetGroup;
  stats::statsActorAnimal_s* stats = Stats(actor);
  garden::gardenWayPointsHub_s* hub = garden::gardenMainGetHub(WayPoints(actor), strategy->_exit.exitHub);
  int32_t size;
  uint32_t mask;
  switch (garden::gardenWayPointsHubGetKind(hub)) {
    case 1:
      mask = 1024;
      size = stats->actorCommon.movement.db.fly.pathSize;
      break;
    case 2:
      size = stats->actorCommon.movement.db.climb.climbSize;
      mask = 8;
      break;
    case 3:
      mask = 16;
      size = stats->actorCommon.movement.db.fly.pathSize;
      break;
    default:
      size = stats->actorCommon.movement.db.walk.pathSize;
      mask = 32;
      break;
  }
  const ml::mlVec pos = *garden::gardenWayPointsHubGetPosition(hub);
  Ptr<ds::dsHandleUnit_s> nearestSlot = nullptr;
  const Ptr<ds::dsHandleUnit_s> nearest = *support::supportPinataTargetFindNearestInGroup(&nearestSlot, &group, 0, &pos, size, mask, 1, 1);
  Ptr<ds::dsHandleUnit_s> handleSlot = nullptr;
  ds::dsHandleUnit_s* handle = *support::supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(&handleSlot, gardenAvatar, &group, &nearest, actor, 1);
  ds::dsHandleUnit_s* current = strategy->_exit.handle;
  if (handle == current) {
    return;
  }
  if (current != nullptr) {
    ReleaseTargetHandle(actor, &strategy->_exit.handle);
  }
  if (handle != nullptr) {
    ++handle->refCount;
    strategy->_exit.handle = handle;
  }
}
DETIP_NATIVE(sub_82459918, meGetPathHandleFromHub);

// meHandleMoveOutOfWayInterrupt(strategy): an animal asked to move out of the way while it walks out or waits: one on
// its first visit stops and goes away (sub state 164); another moves out of the way once per exit (strategy 1139, 1
// when that started). The move request is cleared otherwise, in the original's store order. 0 when it did not move.
int32_t meHandleMoveOutOfWayInterrupt(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const auto state = static_cast<uint32_t>(strategy->subState);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (state == kStateWalkOut || state == kStateWait) {
    if (ActorBodyFlags(actor)[kFlagFirstVisit] != 0) {
      actor::actorMindGoalListClear(mind);
      SetSubState(strategy, kStateAway);
    } else if (strategy->_exit.hasTriedSick == 0 && TryToDo(strategy, kStrategyMoveOutOfWay) != 0) {
      return 1;
    }
  }
  entityStrategyPinataAnimalMoveRequestInst_s* request = &strategy->_moveRequest;
  request->isAccepted = 1;
  request->expireTimer = 0.0f;
  request->isAccepted = 0;
  request->expireTimer = 0.0f;
  request->sender = nullptr;
  request->radius = 0.0f;
  request->wp = {};
  return 0;
}
DETIP_NATIVE(sub_82459AD0, meHandleMoveOutOfWayInterrupt);

// meMoveToExitTarget(strategy) (name proposed): the surface costs set for the walk out (boundaries crossed on a first
// visit, reluctant surfaces unless rested), then the exit's path target found on the floor. A flier well below its
// target (more than its size plus 10) flies there; otherwise a flying animal lands first (waiting 60 seconds), a
// smashing one may break through what is in its way, and it walks towards the target (the body's walk speed, 1.5 when
// hungry, smashing hard after two smashes) with the path target set, when a destination near it is found. The flying
// flag tells which.
void meMoveToExitTarget(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  uint8_t* flags = ActorBodyFlags(actor);
  app::appScene_s* scene = actor->scene;
  actor::actorMindInst_s* mind = ActorMind(actor);
  const float size = ActorSize(actor);
  const uint32_t crossBoundary = flags[kFlagFirstVisit] != 0 ? 1u : 0u;
  const uint32_t willCross = entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind));
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), AnimalMind(actor)->willCrossReluctantSurfaces, willCross, 1);
  AdjustSurfaceCosts(mind, crossBoundary);

  // Retail quirk: without a handle the target is read from address 0.
  scene::scenePinataTargetUnion_s* target = HandleTarget(strategy->_exit.handle);
  ml::mlVec goal = target->target.pos;
  ml::mlVec floor = target->target.pos;
  scene::sceneExtentGetSafeFloorPositionFromXZ(app::appSceneGetExtent(scene), &floor);
  const float above = size + kFlyAboveSize;
  const float rise = goal.y - std::max(0.0f, floor.y);
  if (rise > above && (JuiceOf(actor)->runtime.hasFlagsTo & 2) != 0) {
    auto* fly = GoalAs<actor::actorMindGoal_SetDestinationToPoint_s>(AddGoal(mind, actor::actorMindGoalId_SetDestinationToPoint));
    fly->extra.targetPosition = goal;
    fly->extra.disableSafePosCheck = 1;
    support::supportPinataActorMindGoalAdd_FlyToDestinationX(mind, kFlyHeight);
    strategy->_exit.flyingToExit = 1;
    return;
  }
  if (flags[kFlagFlying] != 0) {
    const bool firstVisit = ActorBodyFlags(actor)[kFlagFirstVisit] != 0;
    auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
    land->extra.canLandOnReluctantSurface = firstVisit ? 1u : 0u;
    land->extra._common.flyRegion = firstVisit ? 3 : 2;
    land->extra.runOnlyIfLastGoalFailed = 0;
    land->extra.timeOutTimer = kFlyHeight;
  }
  if (flags[kFlagSmashing] != 0) {
    support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, 0.0f, 1);
    AnimalMind(actor)->_pathIgnore.treatIgnoredAsExtraCost = 1;
  }
  float speed = AnimalBody(actor)->pinataBody.urgency;
  if (actor->_pinata.tagClass == 2) {
    speed = kExitWalkUrgency;
  }
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = speed;
  move.decel = 0;
  move.allowClipping = 1;
  move.radiusThreshold = kExitArriveRadius;
  move.isWillingToCrossBoundaries = flags[kFlagFirstVisit];
  move.finishWhenStationary = 0;
  move.ignoreObstructions = strategy->_exit.smashCount > 2 ? 1u : 0u;
  move.makeDestinationSafe = 0;
  const Ptr<ds::dsHandleUnit_s> handle = strategy->_exit.handle;
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &handle);
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &floor, &goal, 0, 2, 1, 1, 0.0f, kExitSelectRange) != 0) {
    meMoveToPosition(&move, &goal);
  }
  strategy->_exit.flyingToExit = 0;
}
DETIP_NATIVE(sub_82459540, meMoveToExitTarget);

// What meSetSubState reads once as it starts.
struct SubStateContext {
  entityStrategyPinataAnimalInst_s* strategy;
  avatar::avatarInst_s* actor;
  garden::gardenMain_s* wayPoints;
  actor::actorBodyInst_s* body;
  actor::actorMindInst_s* mind;
  const exitParams_s* params;
};

// Leaving a walk to the hub for anything but scouting: the hub is free again and the exit's handle released.
void LeaveHubWalk(const SubStateContext& c) {
  garden::gardenWayPointsFinishedWithHub(c.wayPoints, c.actor->objectInstance._id.complete.id);
  ReleaseTargetHandle(c.actor, &c.strategy->_exit.handle);
}

// An animal not on a first visit turns around mid path when it can, or else follows its vertex path (28 when the
// branch's direction is 0, else 27), which it may turn around on later.
void FollowVertexPath(const SubStateContext& c) {
  if (entityStrategyPinataAnimalVertexPathCheckCanTurnAroundMidPath(c.strategy) != 0) {
    entityStrategyPinataAnimalVertexPathTurnAroundMidPath(c.strategy);
    return;
  }
  const avatar::avatarVertexPathBranch_s* branch = avatar::avatarVertexPathGetCurrentBranchForActor(c.actor);
  const int32_t direction = branch->currentDirection;
  c.strategy->_exit.wantToExitFromForest = 1;
  c.strategy->subState = static_cast<int32_t>(direction == 0 ? kStateFollowPathReverse : kStateFollowPath);
}

// Whether the player may use an entry point: one any tag uses, any in just for fun mode, else when the player (the
// guest while the tutorial runs and there is one) has the entry point stat for its tag.
bool EntryPointAllowed(const garden::gardenEntryPointEntry_s& entry) {
  const int32_t tag = entry.stat;
  if (tag == garden::kEntryPointOpen || player::playerWorkspaceGetJustForFun() != 0) {
    return true;
  }
  player::playerInst_s* player = nullptr;
  if (player::playerWorkspaceGetTutorial() != 0) {
    player = player::playerWorkspaceGetGuest();
  }
  if (player == nullptr) {
    player = player::playerWorkspaceGetLocalPlayer();
  }
  return support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatEntryPoint, tag, player) != 0;
}

// A first visit without a hub: a hired helper cheers (or looks disappointed, or scared) when it has not been blocked
// yet; the animal stands, its hub and the exit's handle let go. The entry points of its tag the player may use are
// marked, an unused spawn point picked among them, and the path target at that path's other end nearest the animal
// becomes the exit's handle, the spawn point's hub its hub. False when there is no entry point asset, spawn point or
// target.
bool PickSpawnPoint(const SubStateContext& c) {
  entityStrategyPinataAnimalInst_s* strategy = c.strategy;
  avatar::avatarInst_s* actor = c.actor;
  const int32_t tag = actor->_pinata.tag;
  uint8_t* flags = BodyFlags(c.body);
  if (support::supportPinataTagIsHiredHelp(tag) != 0 && strategy->_exit.warningsGiven == 0) {
    const char* transition = kTransitionCheer;
    if (flags[kFlagDoneWorking] != 0) {
      transition = kTransitionDisappoint;
    } else if (flags[kFlagLooking] != 0) {
      transition = kTransitionScared;
    }
    AddTransitionGoal(c.mind, transition);
  }
  AddGoal(c.mind, actor::actorMindGoalId_GetStanding);
  garden::gardenWayPointsFinishedWithHub(c.wayPoints, actor->objectInstance._id.complete.id);
  ReleaseTargetHandle(actor, &strategy->_exit.handle);

  // The entry point asset of the animal's position and tag (its id built where the position was).
  union {
    ml::mlVec pos;
    uint8_t aid[16];
  } where{};
  avatar::avatarPosGet(actor, &where.pos);
  const int32_t spawnTag = actor->_pinata.tag;
  garden::meFindEntryPointAsset(where.aid, spawnTag);
  const auto* unit = static_cast<const garden::gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(where.aid));
  if (unit == nullptr) {
    return false;
  }
  uint8_t allowed[kEntryPointCount];
  gl::glMemClear1(allowed, 0, kEntryPointCount);
  for (const garden::gardenEntryPointEntry_s& entry : unit->entries) {
    if (EntryPointAllowed(entry) && entry.markerId < kEntryPointCount) {
      allowed[entry.markerId] = 1;
    }
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(unit));

  int32_t hub = 0;
  Ptr<ds::dsHandleUnit_s> spawn = nullptr;
  ml::mlVec spawnPos;
  if (garden::gardenWayPointsGetUnusedSpawnPoint(c.wayPoints, allowed, &spawnPos, &hub, 2, spawnTag, &spawn) == 0) {
    return false;
  }
  avatar::avatarInst_s* gardenAvatar = app::appSceneGetFirstBackground(actor->scene);
  const Ptr<ds::dsHandleUnit_s> spawnTarget = spawn;
  const Ptr<ds::dsHandleUnit_s> targetGroup = pinatabg::PinataBgOf(gardenAvatar)->targetGroup;
  Ptr<ds::dsHandleUnit_s> foundSlot = nullptr;
  const Ptr<ds::dsHandleUnit_s> found = *support::supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(&foundSlot, gardenAvatar, &targetGroup, &spawnTarget, actor, 1);
  if (static_cast<ds::dsHandleUnit_s*>(found) == nullptr) {
    return false;
  }
  strategy->_exit.exitHub = hub;
  scene::scenePinataTargetGroupHandleCopy(app::appSceneGetPinataTargets(actor->scene), &found, &strategy->_exit.handle);
  return true;
}

// The walk to the exit's hub, by the hub's kind: 58 for 1, 25 for 2, 74 for 3, else 162.
void WalkToHub(const SubStateContext& c) {
  garden::gardenWayPointsHub_s* hub = garden::gardenMainGetHub(c.wayPoints, c.strategy->_exit.exitHub);
  switch (garden::gardenWayPointsHubGetKind(hub)) {
    case 1:
      SetSubState(c.strategy, kStateToHubKind1);
      return;
    case 2:
      SetSubState(c.strategy, kStateToHubKind2);
      return;
    case 3:
      SetSubState(c.strategy, kStateToHubKind3);
      return;
    default:
      SetSubState(c.strategy, kStateToHubOther);
      return;
  }
}

// Sub state 3: a smashing ruffian stops smashing. An animal on neither a first visit nor at the garden's edge self
// destructs when it panics (a normal one) or is done at once (one with nothing to do), or else follows its vertex path.
// Otherwise the exit's path handle comes from the hub IntendToDo took, or from a spawn point; then the walk to the hub
// starts. Without a way out it goes away (164).
//
// Native only: the land of a mod's trap area has no paths out, so an animal that leaves there has its time up at once: it
// is gone where it is when nobody sees it, and else walks out of the garden first. With the original's 80 seconds it
// would stand at the edge all that time, in the place of the next visitor.
void EnterStart(const SubStateContext& c) {
  entityStrategyPinataAnimalInst_s* strategy = c.strategy;
  avatar::avatarInst_s* actor = c.actor;
  if (tags::IsRuffianTag(actor->_pinata.tag) && strategy->_exit.doingSmashing != 0) {
    strategy->_exit.doingSmashing = 0;
  }
  uint8_t* flags = ActorBodyFlags(actor);
  if (flags[kFlagFirstVisit] == 0 && flags[kFlagAtGardenEdge] == 0) {
    if (actor->_pinata.tagClass == 0) {
      if (support::supportPinataActorPanicSelfDestruct(actor) != 0) {
        return;
      }
    } else if (flags[kFlagWalkingBack] == 0 && flags[kFlagFlying] == 0 && flags[kFlagFirstVisit] == 0 && flags[kFlagAtGardenEdge] == 0) {
      meFinishedExiting(strategy);
      return;
    }
    FollowVertexPath(c);
    return;
  }
  if (strategy->_exit.useSpecificHub != 0) {
    if (static_cast<ds::dsHandleUnit_s*>(strategy->_exit.handle) == nullptr) {
      meGetPathHandleFromHub(strategy);
    }
  } else if (!PickSpawnPoint(c)) {
    if (app::IsModTrapArea(app::appSceneGetThreadId(actor->scene))) {
      strategy->_exit.destructTimer = 0.0f;
      SetSubState(strategy, (actor->_draw.visibilityFlags & 1) != 0 ? kStateAway : kStateWalkOut);
      return;
    }
    SetSubState(strategy, kStateAway);
    return;
  }
  WalkToHub(c);
}

// Sub states 27 and 28: the climb around goal, told 1 or 0, waiting no time.
void EnterFollowPath(const SubStateContext& c, int32_t forward) {
  auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(c.mind, actor::actorMindGoalId_ClimbAround));
  goal->extra.direction = forward;
  goal->extra.postEscapeDirection = forward;
  goal->extra.stopMinTime = 0.0f;
  goal->extra.stopMaxTime = 0.0f;
}

// Sub state 134: a ruffian's node in the garden's ruffian list forgets the avatars it trampled (its list emptied); the
// goals cleared for standing up and waiting 5 to 10 seconds.
void EnterWalkOut(const SubStateContext& c) {
  avatar::avatarInst_s* actor = c.actor;
  if (tags::IsRuffianTag(actor->_pinata.tag)) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
    garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
    entitySceneControlPinataRuffianNode_s* node = scenecontrol::entitySceneControlPinataRuffiansGetRuffianNode(garden::gardenMainGetRuffians(garden), actor);
    ds::dsList2_s& trampled = node->trampleAvatarsList;
    trampled.listSize = 0;
    trampled.top = trampled.base;
  }
  actor::actorMindGoalListClear(c.mind);
  AddGoal(ActorMind(actor), actor::actorMindGoalId_GetStanding);
  AddWaitGoal(c.mind, 5.0f, 10.0f);
}

// Sub state 164: one on a first visit, or one following its vertex path, moves outside the perimeter; when that does
// not start, the walk out (134).
void EnterAway(const SubStateContext& c) {
  if ((ActorBodyFlags(c.actor)[kFlagFirstVisit] != 0 || c.strategy->_exit.wantToExitFromForest != 0) && entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(c.strategy) != 0) {
    return;
  }
  SetSubState(c.strategy, kStateWalkOut);
}

// Sub state 127: Scout is asked to go to the exit's path target (blockage criteria 0), then by the aggression level's
// word (2). When neither starts: a normal animal gives up (62), a hungry ruffian starts smashing, another hungry one
// waits (151). Without a valid handle it waits (a tag of class 2) or gives up.
void EnterScout(const SubStateContext& c) {
  entityStrategyPinataAnimalInst_s* strategy = c.strategy;
  avatar::avatarInst_s* actor = c.actor;
  strategy->_exit.doneScouting = 1;
  if (scenePinataTargetGroupHandleValidate(app::appSceneGetPinataTargets(actor->scene), &strategy->_exit.handle) == 0) {
    SetSubState(strategy, static_cast<uint32_t>(support::supportPinataTagClassify(actor->_pinata.tag)) == kTagClassStays ? kStateWait : kStateGiveUp);
    return;
  }
  // Retail quirk: without a handle the target is read from address 0.
  const ml::mlVec targetPos = HandleTarget(strategy->_exit.handle)->target.pos;
  entityPinataStrategyAnimalScout_s* request = &strategy->_scout;
  request->attemptsRemaining = 1;
  request->blockageCriteria = 0;
  request->mode = 0;
  request->urgency = 1.0f;
  request->destinationWp = targetPos;
  if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
    return;
  }
  const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(Actor(strategy));
  const auto word = static_cast<const uint32_t*>(strategy->_table.aggressionScouts)[level];
  request->urgency = 1.0f;
  request->blockageCriteria = 2;
  request->mode = 0;
  request->attemptsRemaining = static_cast<int32_t>(word);
  request->destinationWp = targetPos;
  if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
    return;
  }
  const uint32_t type = actor->_pinata.tagClass;
  if (type == 0) {
    SetSubState(strategy, kStateGiveUp);
    return;
  }
  if (type != 2) {
    return;
  }
  if (tags::IsRuffianTag(actor->_pinata.tag)) {
    meStartSmashing(strategy);
    return;
  }
  SetSubState(strategy, kStateWait);
}

// Sub state 62: a tag of class 2 waits (151); another remembers it gave up, and on a first visit loses a quarter of its
// health (kind 9), else walks out (134).
void EnterGiveUp(const SubStateContext& c) {
  if (static_cast<uint32_t>(support::supportPinataTagClassify(c.actor->_pinata.tag)) == kTagClassStays) {
    SetSubState(c.strategy, kStateWait);
    return;
  }
  c.strategy->_exit.hasTriedSick = 1;
  if (ActorBodyFlags(c.actor)[kFlagFirstVisit] == 0) {
    SetSubState(c.strategy, kStateWalkOut);
    return;
  }
  support::supportPinataMsg_Send_SetHealth(c.actor, 0.25f, kHealthEventGaveUp, 0);
}

// Sub state 139: the shrug timer set to 7 seconds. On a first visit the body's blocked flag is set; when the alert timer
// has run out the animal alerts (the params' count of times, each one an unhappy meter event, then the timer from the
// params) and after that tells once that the helper is trapped. On a later visit it waits 10 seconds once, then wanders
// (tags 383 and 387) or is done.
void EnterBlocked(const SubStateContext& c) {
  entityStrategyPinataAnimalInst_s* strategy = c.strategy;
  avatar::avatarInst_s* actor = c.actor;
  strategy->_exit.retryLeaveTrapTimer = kShrugTime;
  if (ActorBodyFlags(actor)[kFlagFirstVisit] != 0) {
    BodyFlags(c.body)[kFlagBlockedOnExit] = 1;
    if (strategy->_exit.warningTimer > 0.0f) {
      return;
    }
    if (strategy->_exit.warningsGiven < c.params->alertCount) {
      strategy->_exit.warningTimer = c.params->alertInterval;
      support::meSendAlert(actor, stats::statsActorMovementGetAnimAid4);
      entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(c.body), &AnimalBody(actor)->pinataBody._happyMeter, kHappyEventBlocked, kHappyEventPriority);
      ++strategy->_exit.warningsGiven;
      return;
    }
    if (strategy->_exit.hasCalledRuffian != 0) {
      return;
    }
    support::supportPinataMsg_Send_HelperTrapped(actor);
    strategy->_exit.hasCalledRuffian = 1;
    return;
  }
  if (strategy->_exit.retriedTrapped == 0) {
    AddWaitGoal(c.mind, 10.0f, 10.0f);
    strategy->_exit.retriedTrapped = 1;
    return;
  }
  const int32_t tag = actor->_pinata.tag;
  if (tag == 383 || tag == 387) {
    entityStrategyPinataAnimalIdExit_meWanderOrDoSomething(strategy);
    return;
  }
  meFinishedExiting(strategy);
}

// Sub state 151: the goals cleared for standing up and waiting 3 to 5 seconds.
void EnterWait(const SubStateContext& c) {
  actor::actorMindGoalListClear(c.mind);
  AddGoal(ActorMind(c.actor), actor::actorMindGoalId_GetStanding);
  AddWaitGoal(c.mind, 3.0f, 5.0f);
}

// What the tick reads once as it starts.
struct TickContext {
  entityStrategyPinataAnimalInst_s* strategy;
  avatar::avatarInst_s* actor;
  garden::gardenMain_s* wayPoints;
  actor::actorMindInst_s* mind;
  actor::actorBodyInst_s* body;
  bool firstVisit;   // the visit kind is 3 (the body's first visit flag)
  bool interrupted;  // one of the interrupt masks was handled
  bool moving;       // kInterruptMoving was handled
};

bool HandleSingle(entityStrategyPinataAnimalInst_s* strategy, uint32_t interrupt) {
  return entityStrategyPinataAnimalInterruptHandleSingle(strategy, interrupt) != 0;
}

// The body's exit flags (exiting, smashing, blocked) cleared, the body reached through the strategy's actor.
void ClearExitFlags(entityStrategyPinataAnimalInst_s* strategy) {
  uint8_t* flags = ActorBodyFlags(Actor(strategy));
  flags[kFlagExiting] = 0;
  flags[kFlagSmashing] = 0;
  flags[kFlagBlockedOnExit] = 0;
}

// A hired helper shows the tag it looks at (its juice's avatar's body's scarer) as the float icon in slot 16, the
// icons' highest priority kept at least 16 (15 without an icon).
void ShowLookIcon(avatar::avatarInst_s* actor) {
  uint8_t aid[obj::kAidSize] = {};
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  avatar::avatarInst_s* look = AnimalBody(static_cast<avatar::avatarInst_s*>(juice->avatar))->scarerAvatar;
  if (look != nullptr) {
    support::supportPinataTagGetIconAid(look->_pinata.tag, aid);
  }
  pinatajuice::pinatajuiceFloatIconsSetIcon(&JuiceOf(actor)->floaticons, kLookIconSlot, aid);
  uint64_t aidWord = 0;
  std::memcpy(&aidWord, aid, sizeof(aidWord));
  const bool shown = aidWord != 0;
  pinatajuice::pinatajuiceFloatIcons_s* icons = &JuiceOf(actor)->floaticons;
  const int32_t least = shown ? 16 : 15;
  icons->highestPriority = std::max(icons->highestPriority, least);
}

// The two distractions offered in turn, the block time ignored, with the body's leaving and two more flags (+1078,
// +1057) cleared and the exiting flag clear for the offer; the flags that were set come back set. One taken leaves the
// exiting flag clear, marks the exit to reconsider residency and ends the tick (true).
bool TryDistractions(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body) {
  uint8_t* flags = BodyFlags(body);
  for (const int32_t distraction : kDistractions) {
    const uint8_t leaving = flags[kFlagLeaving];
    flags[kFlagLeaving] = 0;
    entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
    const uint8_t flag1078 = flags[kFlag1078];
    flags[kFlag1078] = 0;
    const uint8_t flag1057 = flags[kFlag1057];
    flags[kFlag1057] = 0;
    flags[kFlagExiting] = 0;
    const int32_t taken = TryToDo(strategy, distraction);
    if (leaving != 0) {
      flags[kFlagLeaving] = 1;
    }
    if (flag1078 != 0) {
      flags[kFlag1078] = 1;
    }
    if (flag1057 != 0) {
      flags[kFlag1057] = 1;
    }
    if (taken != 0) {
      strategy->_exit.checkResidency = 1;
      return true;
    }
    flags[kFlagExiting] = 1;
  }
  return false;
}

// Whether the animal stands in the exit region of the garden, its position pushed out by its size along x and z, away
// from 0.
bool InExitRegion(avatar::avatarInst_s* actor, garden::gardenMain_s* wayPoints) {
  const float size = ActorSize(actor);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const float inward = -size;
  pos.x = pos.x < 0.0f ? pos.x + inward : pos.x - inward;
  pos.z = pos.z < 0.0f ? pos.z + inward : pos.z - inward;
  return garden::gardenRegionContainsPosition(app::appSceneGetGardenRegions(garden::gardenMainGetScene(wayPoints)), &pos, kRegionExit) != 0;
}

// A wait for the path (the given kind, no time limit) and the path transition.
void WaitForPath(actor::actorMindInst_s* mind, uint32_t kind, const char* transition) {
  support::supportPinataActorMindGoalAdd_WaitForPathX(mind, kind, -1.0f);
  AddTransitionGoal(mind, transition);
}

// The flier at its hub: in the exit region it scouts (127) unless its tag is of class 2; otherwise the exit's path
// target is pushed on the body's path and it takes the quick path (27).
void TickFlownToHub(const TickContext& t) {
  if (InExitRegion(t.actor, t.wayPoints) && static_cast<uint32_t>(support::supportPinataTagClassify(t.actor->_pinata.tag)) != kTagClassStays) {
    SetSubState(t.strategy, kStateScout);
    return;
  }
  const scene::scenePinataTargetHandle_s handle = t.strategy->_exit.handle;
  scene::scenePinataTargetPathPush(t.body, &handle);
  WaitForPath(t.mind, 1, kTransitionPathQuick);
  SetSubState(t.strategy, kStateFollowPath);
}

// The walk reached the hub: 58 first gets flying. A first visit walking at double speed walks at normal speed and
// starts again (3, remembering it had a hub); otherwise it walks at double speed along the path, 74 the other way.
void TickReachedHub(const TickContext& t, uint32_t subState) {
  if (subState == kStateToHubKind3) {
    WaitForPath(t.mind, 0, kTransitionPath);
    SetSubState(t.strategy, kStateFollowPathReverse);
    return;
  }
  if (subState == kStateToHubKind1) {
    GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(t.mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 1;
  }
  float& speed = AnimalBody(t.actor)->pinataBody.urgency;
  if (ActorBodyFlags(t.actor)[kFlagFirstVisit] != 0 && speed == 2.0f) {
    speed = 1.0f;
    t.strategy->_exit.useSpecificHub = t.strategy->_exit.exitHub + 1 != 0 ? 1u : 0u;
    SetSubState(t.strategy, kStateStart);
    return;
  }
  speed = 2.0f;
  WaitForPath(t.mind, 1, kTransitionPath);
  SetSubState(t.strategy, kStateFollowPath);
}

// The walk to the hub did not get there: the animal waits half a second to 3 seconds. A hungry animal that is not a
// ruffian takes the reluctant surfaces once and starts again, then is blocked (139), as is any other that is neither
// normal nor a ruffian. Otherwise it scouts first (127); after scouting a smashing one waits (a tag of class 2) or gives
// up, a ruffian walking back hands over to the ruffian exit (1223), and the rest start smashing.
void TickHubNotReached(const TickContext& t) {
  entityStrategyPinataAnimalInst_s* strategy = t.strategy;
  avatar::avatarInst_s* actor = t.actor;
  AddWaitGoal(t.mind, 0.5f, 3.0f);
  const uint32_t type = actor->_pinata.tagClass;
  if (type != 0 && !tags::IsRuffianTag(actor->_pinata.tag)) {
    if (type == 2 && strategy->_exit.hasTriedReluctantSurfaces == 0) {
      strategy->_exit.hasTriedReluctantSurfaces = 1;
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 1);
      SetSubState(strategy, kStateStart);
      return;
    }
    SetSubState(strategy, kStateBlocked);
    return;
  }
  if (strategy->_exit.doneScouting == 0) {
    SetSubState(strategy, kStateScout);
    return;
  }
  if (strategy->_exit.doingSmashing != 0) {
    SetSubState(strategy, static_cast<uint32_t>(support::supportPinataTagClassify(actor->_pinata.tag)) == kTagClassStays ? kStateWait : kStateGiveUp);
    return;
  }
  if (tags::IsRuffianTag(actor->_pinata.tag) && BodyFlags(t.body)[kFlagTrapped] != 0 && ActorStrategy(actor)->_strategy.previousStrategyId != static_cast<uint32_t>(kStrategyRuffianExit)) {
    ClearExitFlags(strategy);
    if (TryToDo(strategy, kStrategyRuffianExit) != 0) {
      return;
    }
    actor::actorStrategyInstSetStrategyId(&strategy->_strategy, kStrategyRuffianExit);
    return;
  }
  meStartSmashing(strategy);
}

// Sub states 25, 58, 74 and 162, the walk to the hub: a smashing animal may break through what is in its way; a first
// visit on the climb (162) takes boundary surfaces when it does not yet. A flier waits for its goals to finish; a
// walker goes away (164) when interrupted or the way points are busy, and otherwise moves on.
void TickWalkToHub(const TickContext& t) {
  entityStrategyPinataAnimalInst_s* strategy = t.strategy;
  if (strategy->_exit.doingSmashing != 0) {
    BodyFlags(t.body)[kFlagSmashing] = 1;
    support::supportPinataActorPathIgnoreAddAllCanBreakThrough(t.actor, 0.0f, 1);
    AnimalMind(t.actor)->_pathIgnore.treatIgnoredAsExtraCost = 1;
  }
  if (strategy->subState == static_cast<int32_t>(kStateToHubOther) && t.firstVisit && entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(t.mind)) == 0) {
    AdjustSurfaceCosts(t.mind, 1);
  }
  if (strategy->_exit.flyingToExit != 0) {
    if (GoalListEmpty(t.mind)) {
      TickFlownToHub(t);
    }
    return;
  }
  if (t.interrupted || *garden::gardenMainGetWayPointsBusy(t.wayPoints) != 0) {
    SetSubState(strategy, kStateAway);
    return;
  }
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return;
  }
  if (reached == 0) {
    TickHubNotReached(t);
    return;
  }
  BodyFlags(t.body)[kFlagBlockedOnExit] = 0;
  const auto subState = static_cast<uint32_t>(strategy->subState);
  if (IsHubWalk(subState)) {
    TickReachedHub(t, subState);
  }
}

// The animal is done unless the player's view sees it: a normal one destroys itself, any other has finished exiting.
void TickTimeUp(const TickContext& t) {
  if ((t.actor->_draw.visibilityFlags & 1) != 0) {
    return;
  }
  if (t.actor->_pinata.tagClass != 0) {
    meFinishedExiting(t.strategy);
    return;
  }
  support::supportPinataActorSelfDestruct(t.actor);
}

// Once the goals are done, the exit starts again (3).
void TickRestartWhenIdle(const TickContext& t) {
  if (!GoalListEmpty(t.mind)) {
    return;
  }
  SetSubState(t.strategy, kStateStart);
}

// Sub state 134, the walk out: when the timer runs out the animal is done; while the goals run it starts again only
// when interrupted and not moving (and, after it gave up, only on a first visit).
void TickWalkOut(const TickContext& t) {
  RunDown(t.strategy->_exit.destructTimer, t.actor->_timer.secs);
  if (!(t.strategy->_exit.destructTimer > 0.0f)) {
    TickTimeUp(t);
    return;
  }
  if (!GoalListEmpty(t.mind)) {
    if (t.strategy->_exit.hasTriedSick != 0 && ActorBodyFlags(t.actor)[kFlagFirstVisit] == 0) {
      return;
    }
    if (!t.interrupted || t.moving) {
      return;
    }
  }
  SetSubState(t.strategy, kStateStart);
}

// Sub state 164, going away: once the move ends the exit starts again (3) when it got there, else walks out (134).
void TickAway(const TickContext& t) {
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(t.strategy, &reached) == 0) {
    return;
  }
  SetSubState(t.strategy, reached != 0 ? kStateStart : kStateWalkOut);
}

// The path walk set up again once its goals are done: the path transition and the climb around goal, told 1 or 0.
void RestartPathGoals(actor::actorMindInst_s* mind, int32_t forward) {
  AddTransitionGoal(mind, kTransitionPath);
  auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  goal->extra.stopMinTime = 0.0f;
  goal->extra.stopMaxTime = 0.0f;
  goal->extra.direction = forward;
  goal->extra.postEscapeDirection = forward;
}

// Sub states 27 and 28, along the path: one walking back in the exit region is done. With its goals done an animal
// that cannot walk on (standing, its flags +1051 or flying, or able to climb without the climb having failed) is done
// when the path node is clear, goes away when it follows its vertex path, wanders (tags 383 and 387) or is done; one
// that can walks on when walking back, else is done. While the goals run only a first visit, one at the garden's
// edge, one walking back or tag 388 carries on. Whoever carries on turns around mid path when it follows its vertex
// path and can.
void TickFollowPath(const TickContext& t) {
  entityStrategyPinataAnimalInst_s* strategy = t.strategy;
  avatar::avatarInst_s* actor = t.actor;
  uint8_t* flags = BodyFlags(t.body);
  if (flags[kFlagWalkingBack] != 0 && InExitRegion(actor, t.wayPoints)) {
    meFinishedExiting(strategy);
    return;
  }
  if (GoalListEmpty(t.mind)) {
    // actorBodyFlagId_IsStanding (bit 50 of the body's flag bits: byte 6, bit 2).
    const bool standing = (static_cast<uint8_t*>(t.body->_flag.bitArray.base)[6] & 4) != 0;
    const bool stuck = standing || flags[kFlag1051] != 0 || flags[kFlagFlying] != 0 || (flags[kFlagCanClimb] != 0 && flags[kFlagClimbFailed] == 0);
    if (stuck) {
      if (support::meIsCurrentPathNodeClear(actor) != 0) {
        meFinishedExiting(strategy);
        return;
      }
      if (strategy->_exit.wantToExitFromForest == 0) {
        const int32_t tag = actor->_pinata.tag;
        if (tag == 383 || tag == 387) {
          entityStrategyPinataAnimalIdExit_meWanderOrDoSomething(strategy);
          return;
        }
        meFinishedExiting(strategy);
        return;
      }
      SetSubState(strategy, kStateAway);
      strategy->_exit.wantToExitFromForest = 0;
    } else {
      if (flags[kFlagWalkingBack] == 0) {
        meFinishedExiting(strategy);
        return;
      }
      const int32_t subState = strategy->subState;
      if (subState == static_cast<int32_t>(kStateFollowPath)) {
        RestartPathGoals(t.mind, 1);
      } else if (subState == static_cast<int32_t>(kStateFollowPathReverse)) {
        RestartPathGoals(t.mind, 0);
      }
    }
  } else {
    uint8_t* now = ActorBodyFlags(actor);
    if (now[kFlagFirstVisit] == 0 && now[kFlagAtGardenEdge] == 0 && flags[kFlagWalkingBack] == 0 && actor->_pinata.tag != kTagHelper388) {
      meFinishedExiting(strategy);
      return;
    }
  }
  if (strategy->_exit.wantToExitFromForest == 0 || entityStrategyPinataAnimalVertexPathCheckCanTurnAroundMidPath(strategy) == 0) {
    return;
  }
  entityStrategyPinataAnimalVertexPathTurnAroundMidPath(strategy);
  strategy->_exit.wantToExitFromForest = 0;
}

// Sub state 127, scouting: once Scout ends the exit starts again taking the reluctant surfaces (3) when it found the
// way, else walks out (134).
void TickScout(const TickContext& t) {
  uint32_t result = 0;
  if (entityStrategyPinataAnimalScoutTick(t.strategy, &result) == 0) {
    return;
  }
  if (result != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(t.mind), 1);
    SetSubState(t.strategy, kStateStart);
    return;
  }
  SetSubState(t.strategy, kStateWalkOut);
}

// Sub state 139, blocked: a first visit waits out its shrug timer with its goals done and starts again (3); before that
// it shrugs, stands and walks to a point 40 to 60 units from where it is (urgently after two smashes). A later visit
// starts again once its goals are done.
void TickBlocked(const TickContext& t) {
  entityStrategyPinataAnimalInst_s* strategy = t.strategy;
  if (ActorBodyFlags(t.actor)[kFlagFirstVisit] == 0) {
    TickRestartWhenIdle(t);
    return;
  }
  RunDown(strategy->_exit.retryLeaveTrapTimer, t.actor->_timer.secs);
  const bool shrugDone = !(strategy->_exit.retryLeaveTrapTimer > 0.0f);
  if (!GoalListEmpty(t.mind)) {
    return;
  }
  if (shrugDone) {
    SetSubState(strategy, kStateStart);
    return;
  }
  AddTransitionGoal(t.mind, kTransitionShrug);
  AddGoal(t.mind, actor::actorMindGoalId_GetStanding);
  ml::mlVec pos;
  ml::mlVec destination;
  avatar::avatarPosGet(t.actor, &pos);
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &destination, &pos, 1, 0, 0, 0, kSelectNear, kFlyHeight) == 0) {
    return;
  }
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = 1.0f;
  move.ignoreObstructions = strategy->_exit.smashCount > 2 ? 1u : 0u;
  move.makeDestinationSafe = 0;
  meMoveToPosition(&move, &destination);
}

// Sub state 151, waiting: while the timer runs the exit starts again once the goals are done; then the animal is done.
void TickWait(const TickContext& t) {
  RunDown(t.strategy->_exit.destructTimer, t.actor->_timer.secs);
  if (t.strategy->_exit.destructTimer > 0.0f) {
    TickRestartWhenIdle(t);
    return;
  }
  TickTimeUp(t);
}

}  // namespace

// entityStrategyPinataAnimalIdExitCanDo(strategy): whether the animal can leave the garden. Never a resident with a
// parent relationship, a pest the body holds back, or a trapped animal that is not a ruffian in strategy 1223. A normal
// animal (tag class 0) leaves only when it is unhappy enough (or tired), not on a sub garden's first visit while it
// climbs or is calm, not when the story keeps its tag, and not while it is not leaving and its trap timer runs. Hired
// help leaves only when done working or busy elsewhere (its busy flag clear, or strategy 1212). 1 when it can, else 0.
float entityStrategyPinataAnimalIdExitCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  uint8_t* flags = BodyFlags(body);
  app::appScene_s* scene = actor->scene;
  if (flags[kFlagHeldByRelationship] != 0) {
    countById_s count{kRelationshipParent, 0};
    ds::dsListIterateAll(JuiceOf(actor)->juiceRelations.units, pinatajuice::meCountById, &count);
    if (count.count != 0) {
      return 0.0f;
    }
  }
  if (flags[kFlagHeldBack] != 0 && support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
    return 0.0f;
  }
  if (flags[kFlagTrapped] != 0 && (!tags::IsRuffianTag(actor->_pinata.tag) || static_cast<int32_t>(strategy->_strategy.strategyId) != kStrategyRuffianExit)) {
    return 0.0f;
  }
  if (actor->_pinata.tagClass == 0) {
    actor::actorBodyInst_s* actorBody = ActorBody(actor);
    if ((actorBody == nullptr || BodyFlags(actorBody)[kFlagNotRested] != 0) && entityBodyPinataIsUnhappyEnoughToLeave(EntityPinataBodyOf(body)) == 0) {
      return 0.0f;
    }
    if (support::supportSceneIsThisASubGardenScene(scene) != 0 && ActorBodyFlags(actor)[kFlagFirstVisit] != 0 && (flags[kFlagClimbing] != 0 || flags[kFlagCalm] != 0)) {
      return 0.0f;
    }
    if (support::supportPinataScriptStoryPreventsTag(actor->_pinata.tag, scene) != 0) {
      return 0.0f;
    }
    if (flags[kFlagLeaving] == 0 && strategy->_exit.cameFromTrapTimer > 0.0f) {
      return 0.0f;
    }
  }
  if (support::supportPinataTagIsHiredHelp(actor->_pinata.tag) != 0) {
    if (flags[kFlagHelperBusy] != 0 && flags[kFlagDoneWorking] == 0) {
      return 0.0f;
    }
    if (static_cast<int32_t>(strategy->_strategy.strategyId) != kStrategyHelperWork && flags[kFlagDoneWorking] == 0) {
      return 0.0f;
    }
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82457BD8, entityStrategyPinataAnimalIdExitCanDo);

// entityStrategyPinataAnimalIdExitInit(strategy): the exit starts: a hungry avatar (tag class 2) stays resident, any
// other is no longer; the rampage hits cleared. A normal animal that panics destroys itself (sub state 35); another one
// with nothing to do (not walking back, flying, on a first visit or at the garden's edge) is done at once; the others
// lose their being paid ability. Then the exit state is set up (80 seconds on the exit timer, the body's walk speed 2
// when it is scared, else 1, the body flagged exiting) and the walk out starts (sub state 3); the body's leaving flag is
// remembered once and set, and its scarer kept as its target tag.
void entityStrategyPinataAnimalIdExitInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  uint8_t* flags = BodyFlags(body);
  strategy->_exit.hasTriedSick = 0;
  if (actor->_pinata.tagClass != 2) {
    support::supportPinataMsg_Send_SetResident(actor, 0, 1);
  }
  pinataactor::PinataActorOf(Actor(strategy))->rampageHits = 0;
  if (actor->_pinata.tagClass == 0) {
    if (support::supportPinataActorPanicSelfDestruct(actor) != 0) {
      SetSubState(strategy, kStateSelfDestruct);
      return;
    }
  } else {
    uint8_t* now = ActorBodyFlags(actor);
    if (now[kFlagWalkingBack] == 0 && now[kFlagFlying] == 0 && now[kFlagFirstVisit] == 0 && now[kFlagAtGardenEdge] == 0) {
      SetSubState(strategy, kStateSelfDestruct);
      meFinishedExiting(strategy);
    } else {
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityBeingPaid, 0);
      action::actionNetSyncSendAbility(actor, kAbilityBeingPaid, 0);
    }
  }
  strategy->_exit.doingSmashing = 0;
  strategy->_exit.doneScouting = 0;
  strategy->_exit.retriedTrapped = 0;
  strategy->_exit.hasTriedReluctantSurfaces = 0;
  strategy->_exit.destructTimer = kExitRadius;
  strategy->_exit.retryLeaveTrapTimer = 0.0f;
  strategy->_exit.warningTimer = 0.0f;
  AnimalBody(actor)->pinataBody.urgency = flags[kFlagScared] != 0 ? 2.0f : 1.0f;
  ActorBodyFlags(Actor(strategy))[kFlagExiting] = 1;
  strategy->_exit.doneScouting = 0;
  strategy->_exit.warningsGiven = 0;
  strategy->_exit.hasCalledRuffian = 0;
  SetSubState(strategy, kStateStart);
  if (strategy->_exit.hasEverInit == 0) {
    const uint32_t leaving = flags[kFlagLeaving];
    strategy->_exit.hasEverInit = 1;
    strategy->_exit.wasForceExitSetOnFirstEverInit = leaving;
  }
  flags[kFlagLeaving] = 1;
  avatar::avatarInst_s* look = AnimalBody(actor)->scarerAvatar;
  if (look != nullptr) {
    pinataactor::pinataactorNetSyncSendTargetTag(actor, look, 1);
  }
}
DETIP_NATIVE(sub_82458070, entityStrategyPinataAnimalIdExitInit);

// entityStrategyPinataAnimalIdExitRelease(strategy): the body's exit flags (exiting, smashing, blocked) cleared, the
// surface costs set back when the animal crosses boundaries (reluctant surfaces avoided when rested), the hub's handle
// released and the hub finished with, the body's scared flag cleared and its target tag ended.
void entityStrategyPinataAnimalIdExitRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  uint8_t* flags = ActorBodyFlags(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  flags[kFlagExiting] = 0;
  flags[kFlagSmashing] = 0;
  flags[kFlagBlockedOnExit] = 0;
  if (entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind)) != 0) {
    AdjustSurfaceCosts(mind, 0);
  }
  ReleaseTargetHandle(actor, &strategy->_exit.handle);
  garden::gardenWayPointsFinishedWithHub(WayPoints(actor), actor->objectInstance._id.complete.id);
  ActorBodyFlags(actor)[kFlagScared] = 0;
  pinataactor::pinataactorNetSyncSendTargetTag(actor, nullptr, 0);
}
DETIP_NATIVE(sub_82458208, entityStrategyPinataAnimalIdExitRelease);

// entityStrategyPinataAnimalIdExit_meWanderOrDoSomething(strategy) (name proposed): the animal tries to wander; when
// it cannot, Exit is blocked for 60 seconds and it does something else.
void entityStrategyPinataAnimalIdExit_meWanderOrDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  if (TryToDo(strategy, kStrategyIdWander) != 0) {
    return;
  }
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdExit, kWanderBlockTime);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_82459E80, entityStrategyPinataAnimalIdExit_meWanderOrDoSomething);

// entityStrategyPinataAnimalIdExitIntendToDo(strategy): takes the hub offered (its path handle worked out when there is
// one) and keeps the eat's remember flag to reconsider residency. A pest that is not sour, or a leaving normal animal
// that is rested, not unhappy enough to leave, not scared and can become a resident, does not intend to (and is no
// longer leaving). Otherwise a hungry animal (tag class 2) intends to only when it is family help, busy or working. A
// normal animal that is rested and not unhappy enough to leave and can become a resident does not; a busy one intends
// to, except the story animal (140) before its stat is set. A visitor intends to unless the garden's generator still
// wants it; another unless no visitors are allowed, the visit was tried, the generator wants it or the start timer runs;
// then its tag's visit wait is raised to 12 hours. 1 or 0.
float entityStrategyPinataAnimalIdExitIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t hub = strategy->_selectorTryToDoTargets.hubIdx;
  actor::actorBodyInst_s* body = ActorBody(actor);
  uint8_t* flags = BodyFlags(body);
  strategy->_selectorTryToDoTargets.hubIdx = -1;
  strategy->_exit.exitHub = hub;
  if (hub != -1) {
    strategy->_exit.useSpecificHub = 1;
    meGetPathHandleFromHub(strategy);
  } else {
    strategy->_exit.useSpecificHub = 0;
  }
  strategy->_exit.checkResidency = strategy->_eat.rememberEating;
  const auto stay = [flags]() {
    flags[kFlagLeaving] = 0;
    return 0.0f;
  };
  if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0 && support::supportPinataMsg_Send_IsPestSour(actor) == 0) {
    return stay();
  }
  const uint32_t type = actor->_pinata.tagClass;
  if (flags[kFlagLeaving] != 0) {
    if (type != 0) {
      return 1.0f;
    }
    actor::actorBodyInst_s* now = ActorBody(actor);
    if (now == nullptr || BodyFlags(now)[kFlagNotRested] != 0 || entityBodyPinataIsUnhappyEnoughToLeave(EntityPinataBodyOf(body)) != 0 || flags[kFlagScared] != 0 || entityStrategyPinataAnimalResidentCanBecomeResident(strategy, 1) == 0) {
      return 1.0f;
    }
    return stay();
  }
  const int32_t busy = pinataactor::PinataBodyOf(body)->timeCtrl.flags[0];
  if (type == 2) {
    if (support::supportPinataTagIsGardenFamilyHelper(actor->_pinata.tag) != 0 || busy != 0 || flags[kFlagHelperWorking] != 0 || flags[kFlagDoneWorking] != 0) {
      return 1.0f;
    }
    return 0.0f;
  }
  actor::actorBodyInst_s* now = ActorBody(actor);
  if (type != 0 || now == nullptr || BodyFlags(now)[kFlagNotRested] != 0) {
    return 1.0f;
  }
  if (entityBodyPinataIsUnhappyEnoughToLeave(EntityPinataBodyOf(now)) == 0 && entityStrategyPinataAnimalResidentCanBecomeResident(strategy, 1) != 0) {
    return 0.0f;
  }
  if (busy != 0 && (actor->_pinata.tag != kTagStoryAnimal || support::supportPinataScript_meIsStatSet() == 0)) {
    return 1.0f;
  }
  if (flags[kFlagVisitor] != 0) {
    generator2::generator2Generator_s* generator = app::appSceneGetGenerator(actor->scene);
    const bool wanted = generator2::generator2GeneratorAreVisitRequirementsMet(generator, actor->_pinata.tag) != 0;
    return wanted ? 0.0f : 1.0f;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatNoVisitors, StoryPlayer()) != 0) {
    return 0.0f;
  }
  generator2::generator2Generator_s* generator = app::appSceneGetGenerator(actor->scene);
  if (strategy->_visit.hasTriedToVisit != 0) {
    return 1.0f;
  }
  const int32_t tag = actor->_pinata.tag;
  if (generator2::generator2GeneratorAreVisitRequirementsMet(generator, tag) != 0) {
    return 0.0f;
  }
  if (strategy->_exit.nonResidentTimer > 0.0f) {
    return 0.0f;
  }
  if (support::supportPinataTagClassify(tag) == 0) {
    generator2::generator2ActivationData_s* record = &static_cast<generator2::generator2ActiveList_s*>(generator->activeList)->activeData[tags::SpeciesOf(tag)];
    if (record->isUsable != 0 && record != nullptr) {
      record->soldPenaltyTimer = std::max(record->soldPenaltyTimer, kVisitWaitFloor);
    }
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82457DA0, entityStrategyPinataAnimalIdExitIntendToDo);

// entityStrategyPinataAnimalIdExit_meCanBeDistracted(strategy): only a normal animal that did not start out leaving,
// on its first visit, a visitor not held by a relationship, in one of the walking or waiting sub states (25, 58, 74,
// 134, 151, 162, 164), and only one tick in 128 (the scene's tick count against the exit's load balance key). 1 or 0.
int32_t entityStrategyPinataAnimalIdExit_meCanBeDistracted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  uint8_t* flags = ActorBodyFlags(actor);
  if (strategy->_exit.wasForceExitSetOnFirstEverInit != 0 || actor->_pinata.tagClass != 0 || flags[kFlagHeldByRelationship] != 0 || flags[kFlagVisitor] == 0 || flags[kFlagFirstVisit] == 0) {
    return 0;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateToHubKind2:
    case kStateToHubKind1:
    case kStateToHubKind3:
    case kStateWalkOut:
    case kStateWait:
    case kStateToHubOther:
    case kStateAway:
      break;
    default:
      return 0;
  }
  const uint32_t frames = app::appSceneGetPinataSceneTick(actor->scene);
  return ((frames ^ strategy->_exit.loadBalanceKey) & 0x7F) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82459BB0, entityStrategyPinataAnimalIdExit_meCanBeDistracted);

// entityStrategyPinataAnimalIdExit_meSetSubState(strategy, subState): leaving a walk to the hub (except for scouting)
// frees the hub and the exit's handle; the new sub state is stored and entered: 3 chooses the way out, the hub walks
// walk to the exit's path target with the hub in use, 27 and 28 follow a path, 62 gives up, 127 scouts, 134 walks out,
// 139 is blocked, 151 waits and 164 goes away. Other sub states are only stored.
void entityStrategyPinataAnimalIdExit_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  SubStateContext c{};
  c.strategy = strategy;
  c.actor = Actor(strategy);
  c.wayPoints = WayPoints(c.actor);
  c.body = ActorBody(c.actor);
  c.mind = ActorMind(c.actor);
  c.params = reinterpret_cast<const exitParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, static_cast<uint32_t>(kStrategyIdExit)));
  if (IsHubWalk(static_cast<uint32_t>(strategy->subState)) && subState != kStateScout) {
    LeaveHubWalk(c);
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateStart:
      EnterStart(c);
      return;
    case kStateToHubKind2:
    case kStateToHubKind1:
    case kStateToHubKind3:
    case kStateToHubOther:
      meMoveToExitTarget(strategy);
      garden::gardenWayPointsSetHubInUse(c.wayPoints, strategy->_exit.exitHub, c.actor->objectInstance._id.complete.id, 2);
      return;
    case kStateFollowPath:
      EnterFollowPath(c, 1);
      return;
    case kStateFollowPathReverse:
      EnterFollowPath(c, 0);
      return;
    case kStateGiveUp:
      EnterGiveUp(c);
      return;
    case kStateScout:
      EnterScout(c);
      return;
    case kStateWalkOut:
      EnterWalkOut(c);
      return;
    case kStateBlocked:
      EnterBlocked(c);
      return;
    case kStateWait:
      EnterWait(c);
      return;
    case kStateAway:
      EnterAway(c);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82456D58, entityStrategyPinataAnimalIdExit_meSetSubState);

// entityStrategyPinataAnimalIdExitTick(strategy): the exit's interrupts handled (a hit or a stop ends the exit of a
// first visit or one at the garden's edge, a move out of the way request may take over); a looking helper shows the
// tag it looks at; an exit marked to reconsider lets an animal that can become a resident stay; a trapped animal that is
// not a ruffian hands over (hungry, to the ruffian exit 1223); an exiting visitor may be distracted. The alert timer
// runs down, then the sub state ticks: the walk to the hub, the path, the scouting, the walk out, being blocked, the
// wait and going away; 52 is done and 62 does something else.
void entityStrategyPinataAnimalIdExitTick(entityStrategyPinataAnimalInst_s* strategy) {
  TickContext t{};
  t.strategy = strategy;
  t.actor = Actor(strategy);
  t.wayPoints = WayPoints(t.actor);
  t.mind = ActorMind(t.actor);
  t.body = ActorBody(t.actor);
  avatar::avatarInst_s* actor = t.actor;
  const bool hit = HandleSingle(strategy, kInterruptHit);
  const bool stop = HandleSingle(strategy, kInterruptStop);
  const bool moveOutOfWay = HandleSingle(strategy, kInterruptMoveOutOfWay);
  t.moving = HandleSingle(strategy, kInterruptMoving);
  uint8_t* visit = ActorBodyFlags(actor);
  const uint32_t visitKind = visit[kFlagFirstVisit] != 0 ? 3u : (visit[kFlagAtGardenEdge] != 0 ? 2u : 1u);
  t.firstVisit = visitKind == 3;
  if (BodyFlags(t.body)[kFlagLooking] != 0) {
    ShowLookIcon(actor);
  }
  const interruptMask_s* masks = actor->_pinata.tagClass == 2 ? &kInterruptMasksHungry : &kInterruptMasks;
  t.interrupted = entityStrategyPinataAnimalInterruptHandleMask(strategy, masks) != 0;
  uint8_t* now = ActorBodyFlags(actor);
  if ((now[kFlagFirstVisit] != 0 || now[kFlagAtGardenEdge] != 0) && (hit || stop)) {
    DoSomething(strategy);
    return;
  }
  if (strategy->_exit.checkResidency != 0) {
    strategy->_exit.checkResidency = 0;
    if (entityStrategyPinataAnimalResidentCanBecomeResident(strategy, 1) != 0) {
      ActorBodyFlags(actor)[kFlagLeaving] = 0;
      DoSomething(strategy);
    }
  }
  if (moveOutOfWay && meHandleMoveOutOfWayInterrupt(strategy) != 0) {
    return;
  }
  if (BodyFlags(t.body)[kFlagTrapped] != 0 && !tags::IsRuffianTag(actor->_pinata.tag)) {
    ClearExitFlags(strategy);
    if (actor->_pinata.tagClass != 2) {
      DoSomething(strategy);
      return;
    }
    TryToDo(strategy, kStrategyRuffianExit);
    return;
  }
  if (entityStrategyPinataAnimalIdExit_meCanBeDistracted(strategy) != 0 && TryDistractions(strategy, t.body)) {
    return;
  }
  RunDown(strategy->_exit.warningTimer, actor->_timer.secs);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateToHubKind2:
    case kStateToHubKind1:
    case kStateToHubKind3:
    case kStateToHubOther:
      TickWalkToHub(t);
      return;
    case kStateFollowPath:
    case kStateFollowPathReverse:
      TickFollowPath(t);
      return;
    case kStateDone:
      meFinishedExiting(strategy);
      return;
    case kStateGiveUp:
      DoSomething(strategy);
      return;
    case kStateScout:
      TickScout(t);
      return;
    case kStateWalkOut:
      TickWalkOut(t);
      return;
    case kStateBlocked:
      TickBlocked(t);
      return;
    case kStateWait:
      TickWait(t);
      return;
    case kStateAway:
      TickAway(t);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824582D0, entityStrategyPinataAnimalIdExitTick);

}  // namespace detip::native::entity
