// entity_strategy_pinata_animal_id_scared, native: the strategy where a frightened animal runs away (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_scared.cpp).

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/generator2/generator2.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "ml/ml_vec_b1.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodyIsGrounded = 1053;  // body flag bytes
constexpr uint32_t kBodyFrightened = 1054;
constexpr uint32_t kBodyScaredHard = 1055;  // set by a big scare, cleared once it runs
constexpr uint32_t kBodyCalm = 1056;
constexpr uint32_t kBodyFlies = 1062;
constexpr uint32_t kBodyHurried = 1063;
constexpr uint32_t kBodyTrampling = 1114;
constexpr uint32_t kBodyRecovering = 1133;
constexpr uint32_t kBodyAwake = 1139;
constexpr uint32_t kBodyRecovered = 1158;
constexpr uint32_t kBodyRecoverTried = 1185;
constexpr uint32_t kBodyHardScare = 1188;

// The body flag the run tests: flag 120 (scared), whose byte the flags' offset table (0x82BD4B08) puts at +14.
constexpr uint32_t kBodyFlagScaredByte = kBodyFlagsOffset + 14;

constexpr int32_t kTagFlapjack = 21;  // the animal with a scared switch on its model
constexpr uint32_t kSwitchScared = 38;

constexpr uint32_t kRuntimeRunsFar = 0x2;        // pinatajuiceRuntime_s.hasFlagsTo: the animal flies off when scared
constexpr uint32_t kRuntimeSeeksTargetBit = 11;  // pinatajuiceRuntime_s.hasFlagsTo: the animal runs to a target
constexpr int32_t kNoTargetKind = 3;             // a kind that never seeks a target to run to

constexpr uint32_t kIconSlotScared = 16;
constexpr int32_t kIconPriorityScarer = 16;  // with the scarer's icon shown
constexpr int32_t kIconPriorityScared = 15;

constexpr int32_t kStrategyAfterScare = 1062;
constexpr int32_t kStrategyRecover = 1096;
constexpr int32_t kStrategyScared = 1199;

constexpr uint32_t kStateDone = 26;
constexpr uint32_t kStateRunFar = 57;
constexpr uint32_t kStateCalm = 120;
constexpr uint32_t kStateRun = 125;
constexpr uint32_t kStateHardScare = 126;

constexpr uint32_t kRegionPerimeter = 3;

constexpr float kFlyTime = 4.0f;                                     // 0x8216118C
constexpr float kLandTime = 60.0f;                                   // 0x821611C0
constexpr float kBlockAfterFail = 5.0f;                              // 0x820E6E90
constexpr float kBlockNoPath = 10.0f;                                // 0x8210A9F4
constexpr float kSearchSector = std::bit_cast<float>(0x3EC90FDBu);  // 0x82161504: pi / 8

// The actor's stats (its juice's stats unit's data).
stats::statsActorCommon_s* ActorStats(pinatajuice::pinatajuiceInst_s* juice) {
  return stats::StatsAs<stats::statsActorCommon_s>(static_cast<stats::statsCommon_s*>(static_cast<stats::statsManagerUnit_s*>(juice->statsUnit)->common));
}

// Whether the animal runs to a target rather than anywhere: its juice says so and its stats' kind (the word at +908,
// movement.climb.climbSize) allows it. Retail quirk: without stats the original reads the kind at guest address 908;
// natively the kind is taken as 0 then.
bool SeeksTarget(pinatajuice::pinatajuiceInst_s* juice) {
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  const int32_t kind = unit != nullptr ? ActorStats(juice)->movement.db.climb.climbSize : 0;
  return kind != kNoTargetKind && ((juice->runtime.hasFlagsTo >> kRuntimeSeeksTargetBit) & 1) != 0;
}

// mePathIgnoreAllCanBreakThrough(actor, outRadius, inOutNear, inOutFar): the scare radius of the actor's stats into
// outRadius; far clamped to at most 128, near pulled in by twice the body's size and kept within 16 to 128.
void mePathIgnoreAllCanBreakThrough(avatar::avatarInst_s* actor, float* outRadius, float* inOutNear, float* inOutFar) {
  const float radius = stats::statsActorMovementGetMeander(&ActorStats(&pinataactor::PinataActorOf(actor)->juice)->movement, inOutNear, inOutFar);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float nearIn = *inOutNear;
  const float farIn = *inOutFar;
  *outRadius = radius;
  const float size = body->actor->scale.z * body->radius;
  *inOutFar = std::min(128.0f, farIn);  // 82161134
  const float pulledIn = nearIn - size * 2.0f;  // 820E6F80
  *inOutNear = pulledIn;
  const float atLeast = std::max(pulledIn, 16.0f);  // 8200843C
  *inOutNear = std::min(128.0f, atLeast);
}
DETIP_NATIVE(sub_824917B8, mePathIgnoreAllCanBreakThrough);

}  // namespace

// entityStrategyPinataAnimalIdScaredCanDo(strategy): 1 for an awake animal that is frightened or calmed and can still
// find paths, else 0.
float entityStrategyPinataAnimalIdScaredCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlag(ActorBody(body->actor), kBodyAwake) != 0 && (BodyFlag(body, kBodyFrightened) != 0 || BodyFlag(body, kBodyCalm) != 0)) {
    if (support::supportPinataAStarHasPathingFailedLots(actor) == 0) {
      return 1.0f;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82490E70, entityStrategyPinataAnimalIdScaredCanDo);

// entityStrategyPinataAnimalIdScaredInit(strategy): Flapjack's model shows its scared switch; the animal crosses
// reluctant surfaces and runs: a hard scare, far or near by its juice; the body sends who scared it.
void entityStrategyPinataAnimalIdScaredInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t tag = actor->_pinata.tag;
  actor::actorMindInst_s* mind = ActorMind(actor);
  avatar::avatarInst_s* scarer = reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->scarerAvatar;
  if (tag == kTagFlapjack) {
    avatar::avatarModelSetSwitchState(actor, kSwitchScared, 1);
    support::meSendSwitchState(actor, kSwitchScared, 1);
  }
  pinataactor::PinataActorOf(Actor(strategy))->rampageHits = 0;
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), 1);
  uint32_t state;
  if (BodyFlag(body, kBodyScaredHard) != 0) {
    BodyFlag(body, kBodyHardScare) = 1;
    BodyFlag(body, kBodyScaredHard) = 0;
    state = kStateHardScare;
  } else {
    BodyFlag(body, kBodyHardScare) = 0;
    state = (pinatajuice::JuiceOf(actor)->runtime.hasFlagsTo & kRuntimeRunsFar) != 0 ? kStateRunFar : kStateRun;
  }
  entityStrategyPinataAnimalIdScared_meSetSubState(strategy, state);
  pinataactor::pinataactorNetSyncSendTargetTag(actor, scarer, 1);
}
DETIP_NATIVE(sub_82490EF0, entityStrategyPinataAnimalIdScaredInit);

// entityStrategyPinataAnimalIdScaredRelease(strategy) (name proposed, 82490FB8 has none in IDA): Flapjack's scared
// switch off, reluctant surfaces avoided again, no trampling, and the target sent cleared.
void entityStrategyPinataAnimalIdScaredRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (tag == kTagFlapjack) {
    avatar::avatarModelSetSwitchState(actor, kSwitchScared, 0);
    support::meSendSwitchState(actor, kSwitchScared, 0);
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), 0);
  BodyFlag(body, kBodyTrampling) = 0;
  pinataactor::pinataactorNetSyncSendTargetTag(actor, nullptr, 0);
}
DETIP_NATIVE(sub_82490FB8, entityStrategyPinataAnimalIdScaredRelease);

// entityStrategyPinataAnimalIdScared_meSelectAndGoToDestination(strategy, mind, actor): the animal runs, trampling what
// is in the way: to the nearest target of its kind when it seeks one, else to a free A* node in a sector away from what
// scared it (along its yaw from the body's scare position, or its own heading plus the scare radius when there is
// none). 1 once it runs, else 0.
uint32_t entityStrategyPinataAnimalIdScared_meSelectAndGoToDestination(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] actor::actorMindInst_s* mind, avatar::avatarInst_s* actor) {
  float far = 0.0f;
  float radius = 0.0f;
  float near = 0.0f;
  actor::actorBodyInst_s* body = ActorBody(actor);
  const astar::aStarSurfaceTable_s* source = avatarGetPathObjectSurfaces(actor);
  app::appScene_s* scene = actor->scene;
  const float reach = pinataactor::StandSpace(body);
  BodyFlag(body, kBodyTrampling) = 1;
  ml::mlVec pos = AvatarPos(actor);
  mePathIgnoreAllCanBreakThrough(actor, &radius, &near, &far);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
  const bool seeks = SeeksTarget(juice);
  const float farthest = far;
  bool found = false;
  if (seeks) {
    scene::scenePinataTargetWorkspace_s* targets = appSceneGetPinataTargets(scene);
    const int32_t kind = ActorStats(&pinataactor::PinataActorOf(actor)->juice)->movement.db.climb.climbSize;
    Ptr<ds::dsHandleUnit_s> target = nullptr;
    // The nearest climb target (type 8, which the search fixes; the original also passes 8 in r7, unread).
    if (*support::supportPinataTargetFindNearest(&target, &targets->groupList, actor, kind, farthest, nullptr) != nullptr) {
      found = support::supportPinataActorStrategyDestinationSelectNearestTarget(strategy, &pos, &target) != 0;
    }
  }
  if (!found) {
    const ml::mlVec look = reinterpret_cast<entityBodyPinataAnimalInst_s*>(ActorBody(actor))->scaredWp;
    float yaw;
    if (ml::mlVecGetYawTo(&look, &pos, &far)) {
      yaw = far;
    } else {
      // Retail quirk: the heading is offset by the scare radius the first path call wrote.
      ml::mlRot_s rot;
      avatar::avatarRotGetPYR(actor, &rot);
      yaw = rot.y + radius;
    }
    const scene::sceneRegion_s* perimeter = appSceneFindRegionById(garden::gardenMainGetScene(pinataactor::PinataActorOf(actor)->juice.garden), kRegionPerimeter);
    actor::actorBodyInst_s* ownBody = ActorBody(actor);
    const float size = ownBody->actor->scale.z * ownBody->radius;
    if (support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &pos, yaw, kSearchSector, 8, near, farthest, size, reach, perimeter, nullptr, &pos, 0, 0, 0, source, 0) == 0) {
      return 0;
    }
  }
  mePathIgnoreAllCanBreakThrough(actor, &far, &radius, &near);
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, near, 0);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.decel = 0;
  context.makeDestinationSafe = 0;
  context.obeyNoFlyPeriod = 0;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &pos);
  return 1;
}
DETIP_NATIVE(sub_824914A0, entityStrategyPinataAnimalIdScared_meSelectAndGoToDestination);

// entityStrategyPinataAnimalIdScared_meSetSubState(strategy, subState): 26 tries what comes after a scare (1062); 57
// takes off and flies around for 4 seconds before landing anywhere within 60; 120 calms down, and a grounded animal that
// seeks targets is done (26); 125 runs, or when it cannot the strategy is blocked for 10 seconds and it calms down; 126
// tramples, stands quickly unless it flies and plays the scared transition.
void entityStrategyPinataAnimalIdScared_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorBodyInst_s* body = Body(strategy);
  avatar::avatarInst_s* self = body->actor;
  actor::actorMindInst_s* mind = ActorMind(self);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState - kStateDone > 100) {
    return;
  }
  for (;;) {
    switch (subState) {
      case kStateDone:
        entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterScare, &strategy->_selector);
        return;
      case kStateRunFar: {
        actor::actorMindGoalListClear(mind);
        GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
        support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
        support::supportPinataActorMindGoalAdd_FlyAroundX(mind, kFlyTime);
        auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
        land->extra.runOnlyIfLastGoalFailed = 0;
        land->extra.canLandOnReluctantSurface = 1;
        land->extra._common.flyRegion = 3;
        land->extra.timeOutTimer = kLandTime;
        return;
      }
      case kStateCalm:
        BodyFlag(body, kBodyTrampling) = 0;
        if (BodyFlag(body, kBodyIsGrounded) == 0 || !SeeksTarget(pinatajuice::JuiceOf(self))) {
          return;
        }
        subState = kStateDone;
        break;
      case kStateRun:
        if (support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) == 0 && entityStrategyPinataAnimalIdScared_meSelectAndGoToDestination(strategy, mind, self) != 0) {
          return;
        }
        entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyScared, kBlockNoPath);
        subState = kStateCalm;
        break;
      case kStateHardScare:
        BodyFlag(body, kBodyTrampling) = 1;
        actor::actorMindGoalListClear(mind);
        if (BodyFlag(body, kBodyFlies) == 0) {
          AddTransitionGoal(mind, kTransitionStandQuick);
        }
        AddTransitionGoal(mind, kTransitionScared);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      default:
        return;
    }
    body = Body(strategy);
    self = body->actor;
    mind = ActorMind(self);
    strategy->subState = static_cast<int32_t>(subState);
  }
}
DETIP_NATIVE(sub_82491868, entityStrategyPinataAnimalIdScared_meSetSubState);

// entityStrategyPinataAnimalIdScaredTick(strategy): the scared icon floats over the animal (with the icon of what
// scared it after a hard scare). 126 waits for its goals, then calms down when hurried or runs (far or near by its
// juice); 125 runs while frightened, calming down once there (blocked for 5 seconds when it cannot find paths); 57
// calms down once its goals ran out; 120 picks something else unless a calm animal can recover (1096); 26 picks
// something to do.
void entityStrategyPinataAnimalIdScaredTick(entityStrategyPinataAnimalInst_s* strategy) {
  float far = 0.0f;
  float radius = 0.0f;
  float near = 0.0f;
  uint8_t icon[8] = {};
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (BodyFlag(body, kBodyHardScare) != 0) {
    avatar::avatarInst_s* scarer = reinterpret_cast<entityBodyPinataAnimalInst_s*>(ActorBody(pinatajuice::JuiceOf(actor)->avatar))->scarerAvatar;
    if (scarer != nullptr) {
      support::supportPinataTagGetIconAid(scarer->_pinata.tag, icon);
    }
  }
  pinatajuice::pinatajuiceFloatIconsSetIcon(&pinatajuice::JuiceOf(actor)->floaticons, kIconSlotScared, icon);
  const bool shown = asset::LoadAid(icon) != 0;
  pinatajuice::pinatajuiceFloatIcons_s& icons = pinatajuice::JuiceOf(actor)->floaticons;
  const int32_t priority = shown ? kIconPriorityScarer : kIconPriorityScared;
  icons.highestPriority = std::max(icons.highestPriority, priority);
  BodyFlag(body, kBodyScaredHard) = 0;
  uint32_t result = 0;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateDone:
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      return;
    case kStateRunFar:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdScared_meSetSubState(strategy, kStateCalm);
      }
      return;
    case kStateCalm: {
      if (BodyFlag(body, kBodyIsGrounded) != 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0 && support::supportPinataMsg_Send_IsPestSour(actor) == 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      if (strategy->_exit.cameFromTrapTimer > 0.0f) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      BodyFlag(body, kBodyRecovering) = 1;
      BodyFlag(body, kBodyRecovered) = 1;
      BodyFlag(body, kBodyFrightened) = 0;
      BodyFlag(body, kBodyScaredHard) = 0;
      BodyFlag(body, kBodyCalm) = 0;
      BodyFlag(body, kBodyRecoverTried) = 1;
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyRecover, &strategy->_selector) == 0) {
        BodyFlag(body, kBodyRecoverTried) = 0;
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      }
      const int32_t tag = actor->_pinata.tag;
      if (support::supportPinataTagClassify(tag) == 0) {
        generator2::generator2GeneratorSetSpeciesCanDoQuickVisit(appSceneGetGenerator(actor->scene), tag, 0);
      }
      return;
    }
    case kStateRun:
      mePathIgnoreAllCanBreakThrough(actor, &radius, &near, &far);
      support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, far, 0);
      if (BodyFlag(body, kBodyFlagScaredByte) == 0) {
        entityStrategyPinataAnimalMoveAbort(strategy);
        entityStrategyPinataAnimalIdScared_meSetSubState(strategy, kStateCalm);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      if (result == 0 && support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) != 0) {
        entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyScared, kBlockAfterFail);
      }
      entityStrategyPinataAnimalIdScared_meSetSubState(strategy, kStateCalm);
      return;
    case kStateHardScare:
      mePathIgnoreAllCanBreakThrough(actor, &near, &radius, &far);
      support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, far, 0);
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlag(body, kBodyHurried) != 0) {
        entityStrategyPinataAnimalIdScared_meSetSubState(strategy, kStateCalm);
        return;
      }
      entityStrategyPinataAnimalIdScared_meSetSubState(strategy, (pinatajuice::JuiceOf(actor)->runtime.hasFlagsTo & kRuntimeRunsFar) != 0 ? kStateRunFar : kStateRun);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82491028, entityStrategyPinataAnimalIdScaredTick);

}  // namespace detip::native::entity
