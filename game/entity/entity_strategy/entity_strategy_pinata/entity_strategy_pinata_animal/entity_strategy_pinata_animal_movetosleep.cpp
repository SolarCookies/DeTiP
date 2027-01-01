// entity_strategy_pinata_animal_movetosleep, native: an animal on its way to sleep: it flies to a perch, walks to its
// home or a sleeping area of its influence map, then lies down (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_movetosleep.cpp).

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_imap.h"
#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/imap/imap.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::move;

namespace {

// The sub states.
constexpr uint32_t kStateMove = 3;
constexpr uint32_t kStateHome = 25;
constexpr uint32_t kStateLieDown = 28;
constexpr uint32_t kStateArrived = 43;
constexpr uint32_t kStateFly = 57;

// The garden region a perch has to be in.
constexpr uint32_t kRegionGarden = 3;

// The MoveToSleep strategy's id and its parameters (the record a native loader fills from the installed json): how long
// the landing on a perch may take.
constexpr uint32_t kStrategyMoveToSleep = 1108;

constexpr uint32_t kPerchTypeHome = 8;
constexpr uint32_t kPerchTypeLand = 2;

// The least urgency of the walk to sleep (a word of the guest's .data at 0x82BF7BF8: 0.85).
float gSleepWalkUrgencyLeast = 0.85f;

constexpr float kSpeedSpread = 0.29999995f;  // 0x82161A50 (0x3E999998)
constexpr float kLandRadius = 0.8f;          // 0x8204CCD0
constexpr float kNoRadius = -1.0f;           // 0x820F5ABC
constexpr float kLandTime = 60.0f;           // 0x821611C0

// The target a handle holds.
scene::scenePinataTarget_s* HandleTarget(ds::dsHandleUnit_s* handle) {
  return static_cast<scene::scenePinataTarget_s*>(static_cast<void*>(handle->object));
}

// Sub state 3: a sleeping area of the animal's influence map; walked to (avoiding as by default) at a random urgency,
// or done (43) without one.
void WalkToSleepingArea(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind) {
  Ptr<imap::imapInst_s> map = nullptr;
  ds::dsList2_s cells{};
  int32_t found = 0;
  const int32_t built = support::supportPinataAnimalIMapBuildSleepingGround(ActorMind(actor), actor, &map, &cells);
  if (built != 0) {
    found = meFindSleepingArea(strategy, actor, map, &cells);
    ds::dsList2Destruct(&cells);
  }
  if (map != nullptr) {
    imap::imapInstDestroy(map);
  }
  if (found == 0) {
    entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateArrived);
    return;
  }
  support::supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(mind);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = 1.0f;
  context.allowClipping = 1;
  context.urgency = gSleepWalkUrgencyLeast + actor::RandomUnit() * kSpeedSpread;
  meMoveToPosition(&context, &strategy->_sleepingGround.destinationWp);
}

// Sub state 25: an interacting animal lies down (28); else it walks along a path to its home (its sleeping target of
// type 8), or the nearest free perch of its kind (not the last one taken), playing its path transition; without one it
// finds a sleeping area (3).
void GoHome(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, app::appScene_s* scene) {
  const stats::statsActorAnimal_s* owner = ActorStats(actor);
  const uint32_t kind = static_cast<uint32_t>(owner->actorCommon.movement.db.climb.climbSize);
  if (BodyFlags(body)[kFlagClimbing] != 0) {
    entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateLieDown);
    return;
  }
  ds::dsHandleUnit_s* perch = nullptr;
  meFindSleepingPerch(&perch, actor, kPerchTypeHome, strategy->_sleepingGround.ignoreAvatar);
  scene::scenePinataTargetWorkspace_s* targets = scene::scenePinataGetTargetGroups(app::appSceneGetPinata(scene));
  if (perch == nullptr) {
    avatar::avatarInst_s* exclude = app::appSceneGetFirstBackground(scene);
    Ptr<ds::dsHandleUnit_s> nearest = nullptr;
    // The nearest climb target (type 8, which the search fixes; the original also passes 8 in r7, unread).
    perch = *support::supportPinataTargetFindNearest(&nearest, &targets->groupList, actor, static_cast<int32_t>(kind), 0.0f, exclude);
    if (perch == nullptr) {
      entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateMove);
      return;
    }
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = 1.0f;
  context.decel = 0;
  context.allowClipping = 1;
  context.makeDestinationSafe = 0;
  meMoveToPosition(&context, &HandleTarget(perch)->pos);
  const Ptr<ds::dsHandleUnit_s> handle = perch;
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &handle);
  AddTransitionGoal(mind, kTransitionPath);
}

// Sub state 57: an animal that wants to perch is done first (43); then it takes off and lands on its perch's group
// (none without a perch) within the parameters' time, then lands anywhere in the garden.
void FlyToPerch(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, const GoHomeParams_s* params) {
  if (BodyFlags(body)[kFlagWantsToPerch] != 0) {
    entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateArrived);
  }
  ds::dsHandleUnit_s* group = nullptr;
  avatar::avatarInst_s* exclude = strategy->_sleepingGround.ignoreAvatar;
  if (exclude != nullptr) {
    ds::dsHandleUnit_s* perch = nullptr;
    meFindSleepingPerch(&perch, actor, kPerchTypeLand, exclude);
    if (perch != nullptr) {
      group = support::supportPinataMsg_Send_GetTargetGroup(HandleTarget(perch)->owner);
    }
  }
  const scene::scenePinataTargetHandle_s landTarget = group;
  support::supportPinataActorMindGoalAdd_GenerateLandTarget(mind, 4, &landTarget, 1u, kNoRadius);
  const Ptr<ds::dsHandleUnit_s> target = group;
  support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  GoalAs<actor::actorMindGoal_TakeOff_s>(AddGoal(mind, actor::actorMindGoalId_TakeOff))->extra.getFlyingQuick = 0;
  const float time = params->landTime;
  support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, 4, &target, 0u, 3, time, time, kLandRadius);
  auto* anywhere = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
  anywhere->extra.runOnlyIfLastGoalFailed = 1;
  anywhere->extra.canLandOnReluctantSurface = 1;
  anywhere->extra._common.flyRegion = static_cast<int32_t>(kRegionGarden);
  anywhere->extra.timeOutTimer = kLandTime;
}

}  // namespace

// entityStrategyPinataAnimalMoveToSleepInit(strategy): a flyer whose stats let it perch flies to a perch (unless the
// no fly period holds while it is on the ground); else an animal that sleeps at home and has one walks home, any other
// moves to its spot.
void entityStrategyPinataAnimalMoveToSleepInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const stats::statsActorAnimal_s* owner = ActorStats(actor);
  if (CanFly(actor) && owner->actorCommon.movement.db.fly.canPerch != 0) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    bool fly = BodyFlags(body)[kFlagHovers] != 0;
    if (!fly) {
      fly = !(reinterpret_cast<entityBodyPinataInst_s*>(body)->noFlyTimer > 0.0f);
    }
    if (fly) {
      entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateFly);
      return;
    }
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const stats::statsActorAnimal_s* paramsOwner = JuiceStats(juice);
  const bool sleepsAtHome = ((juice->runtime.hasFlagsTo >> kJuiceSleepsAtHomeShift) & 1) != 0;
  if (paramsOwner->actorCommon.movement.db.climb.climbSize != 3 && sleepsAtHome) {
    entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateHome);
    return;
  }
  entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateMove);
}
DETIP_NATIVE(sub_824AEA70, entityStrategyPinataAnimalMoveToSleepInit);

// entityStrategyPinataAnimalMoveToSleepTick(strategy): by sub state: moving, arrived once the move is over; flying,
// once the goals ran out, arrived when the body wants to perch, else move; home, once the goals ran out, lie down when
// interacting, else move; lying down, at the spot play the sleep transition and arrive, then move once the goals ran
// out.
void entityStrategyPinataAnimalMoveToSleepTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  uint8_t* flags = ActorBodyFlags(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateMove: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
        entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateArrived);
      }
      return;
    }
    case kStateFly:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalMove_meSetSubState(strategy, flags[kFlagWantsToPerch] != 0 ? kStateArrived : kStateMove);
      }
      return;
    case kStateHome:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalMove_meSetSubState(strategy, flags[kFlagClimbing] != 0 ? kStateLieDown : kStateMove);
      }
      return;
    case kStateLieDown:
      if (flags[kFlagAtSleepSpot] != 0) {
        actor::actorMindGoalListClear(mind);
        AddTransitionGoal(mind, kTransitionSleep);
        entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateArrived);
      }
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalMove_meSetSubState(strategy, kStateMove);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824AEB20, entityStrategyPinataAnimalMoveToSleepTick);

// meFindSleepingArea(strategy, actor, imap, cells): the first cell of the sleeping area with a free astar waypoint
// within the animal's reach whose spot is clear for its scaled radius; the spot becomes the sleeping destination. 1
// when one was found, else 0.
int32_t meFindSleepingArea(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, imap::imapInst_s* map, ds::dsList2_s* cells) {
  return ground::FindSpot(actor, map, cells, &strategy->_sleepingGround.destinationWp, [actor] { return ground::ClearRadius(ActorBody(actor)); });
}
DETIP_NATIVE(sub_824AF298, meFindSleepingArea);

// meFindSleepingPerch(out, actor, type, exclude): the first perch target of the scene (of the type, at the level of
// the animal's flying path size, not owned by exclude, of a class that takes targets in a multiplayer game) inside one
// of the cells of the animal's sleeping ground and inside the garden. The target handle is stored at out (null for
// none), which is returned as the original returns its structure. Stage 1 lets the search write its result into the
// word that held the map; here the two have their own locals.
ds::dsHandleUnit_s** meFindSleepingPerch(ds::dsHandleUnit_s** out, avatar::avatarInst_s* actor, uint32_t type, avatar::avatarInst_s* exclude) {
  Ptr<imap::imapInst_s> map = nullptr;
  ds::dsList2_s cells{};
  scene::scenePinata_s* workspace = app::appSceneGetPinata(actor->scene);
  scene::scenePinataTargetWorkspace_s* perches = scene::scenePinataGetTargetGroups(workspace);
  const int32_t built = support::supportPinataAnimalIMapBuildSleepingGround(ActorMind(actor), actor, &map, &cells);
  ds::dsHandleUnit_s* found = nullptr;
  if (built != 0) {
    const stats::statsActorAnimal_s* owner = ActorStats(actor);
    const int32_t count = cells.listSize;
    const uint32_t level = static_cast<uint32_t>(owner->actorCommon.movement.db.fly.pathSize);
    const uint32_t blockSize = cells.blockSize;
    uint8_t* blocks = cells.base;
    garden::gardenMain_s* garden = scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene));
    for (int32_t i = 0; i < count && found == nullptr; ++i) {
      mlVec min;
      mlVec max;
      imap::imapDataCellGetMinMaxWp(map->data, &min, &max, reinterpret_cast<const imap::imapCoord_s*>(blocks + blockSize * static_cast<uint32_t>(i)));
      const uint32_t multiplayer = static_cast<uint32_t>(live::liveSessionInstIsMultiplayerGame(0u));
      Ptr<ds::dsHandleUnit_s> result = nullptr;
      // The original passes the actor in the unread seventh argument.
      found = *support::supportPinataTargetFindTargetInArea(&result, &perches->groupList, type, level, &min, &max, 0, exclude, multiplayer);
      if (found != nullptr && garden::gardenRegionContainsPosition(app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden)), &HandleTarget(found)->pos, kRegionGarden) == 0) {
        found = nullptr;
      }
    }
    ds::dsList2Destruct(&cells);
  }
  if (map != nullptr) {
    imap::imapInstDestroy(map);
  }
  *out = found;
  return out;
}
DETIP_NATIVE(sub_824AF3D8, meFindSleepingPerch);

// entityStrategyPinataAnimalMove_meSetSubState(strategy, subState): 3 walks to a sleeping area, 25 goes to a sleeping
// home, 28 climbs about in place (lying down), 57 flies to a perch.
void entityStrategyPinataAnimalMove_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  const auto* params = static_cast<const GoHomeParams_s*>(static_cast<const void*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyMoveToSleep)));
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateMove:
      WalkToSleepingArea(strategy, actor, mind);
      return;
    case kStateHome:
      GoHome(strategy, actor, mind, body, scene);
      return;
    case kStateLieDown: {
      auto* climb = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
      climb->extra.direction = 2;
      climb->extra.postEscapeDirection = 2;
      climb->extra.stopMaxTime = 0.0f;
      climb->extra.stopMinTime = 0.0f;
      return;
    }
    case kStateFly:
      FlyToPerch(strategy, actor, mind, body, params);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824AED30, entityStrategyPinataAnimalMove_meSetSubState);

}  // namespace detip::native::entity
