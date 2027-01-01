// entity_strategy_pinata_animal_id_move, native: the Move strategy: an animal carries out a move it was asked for
// (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_move.cpp), and the Doze strategy's sub
// state setter the linker placed here.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kSubStateMoving = 102;
constexpr int32_t kSubStateWait = 151;
constexpr int32_t kStrategyIdMove = 1139;

// The doze sub states of meDozeSetSubState.
constexpr int32_t kDozeSleep = 132;
constexpr int32_t kDozeWake = 160;
constexpr int32_t kDozeWakeGroggy = 161;
constexpr uint32_t kStrategyIdSleep = 1212;  // its parameters' +68: how long a woken animal stays groggy
constexpr uint32_t kStrategyIdDoze = 1140;   // its parameters' +64 and +68: the doze's shortest and longest time

constexpr int32_t kTagSeedos = 387;
constexpr int32_t kTagDastardos = 402;
constexpr int32_t kStrategySeedosLeave = 1096;
constexpr int32_t kTagNull = 1;      // a surface type with no tag
constexpr uint32_t kPreferred = 1;   // the place in its class of a tag the animal prefers to stand on

constexpr uint32_t kMoveFlyOrWalk = 3;
constexpr uint32_t kMoveTiptoe = 16;
constexpr uint32_t kRegionAny = 3;
constexpr uint32_t kHitMaskSolid = 4;

constexpr float kWaitMin = 0.5f;                                      // 0x820CC70C
constexpr float kWaitMax = 3.0f;                                      // 0x8212B3DC
constexpr float kBlockTime = std::bit_cast<float>(0x3EAD3546u);       // 0x820B92DC: about 0.338
constexpr float kHeartbroken = 0.5f;                                  // 0x820CC70C: the urgency of a heartbroken animal
constexpr float kUrgencySpread = std::bit_cast<float>(0x3E4CCCD0u);   // 0x82161CAC: about 0.2
constexpr float kUrgencyLow = std::bit_cast<float>(0x3FE66666u);      // 0x82161874: about 1.8
constexpr float kNearSpread = 6.0f;                                   // 0x821319B0

// The inlined tired test of an actor's body (+1120): 1 for a body that is not rested, or an avatar that is neither an
// animal nor of type 2, or that has no body.
uint32_t Tired(avatar::avatarInst_s* actor) {
  const uint32_t tagClass = actor->_pinata.tagClass;
  if ((tagClass == kTagClassAnimal || tagClass == kTagClassType2) && ActorBody(actor) != nullptr) {
    return ActorBodyFlags(actor)[kFlagNotRested];
  }
  return 1;
}

// The stats record of an actor's juice (its stats unit's data, guest actor +120's +48's +0), or null.
const stats::statsActorCommon_s* JuiceStats(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorCommon_s>(juice->statsUnit->common.get());
}

// The move request dropped.
void ClearMoveRequest(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalMoveRequestInst_s& request = strategy->_moveRequest;
  request.isAccepted = 0;
  request.sender = nullptr;
  request.expireTimer = 0.0f;
  request.radius = 0.0f;
  request.wp = {};
}

}  // namespace

// entityStrategyPinataAnimalIdMoveCanDo(strategy): 0 for a tired animal that is not in the garden. Otherwise 1 when
// the body is being directed, a move request is waiting, or the animal is on the astar graph, else 0.
float entityStrategyPinataAnimalIdMoveCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint8_t* flags = ActorBodyFlags(actor);
  if (!IsRested(actor) && ActorBodyFlags(actor)[kFlagInGarden] == 0) {
    return 0.0f;
  }
  if (flags[kFlagDirected] != 0) {
    return 1.0f;
  }
  if (strategy->_moveRequest.expireTimer > 0.0f) {
    return 1.0f;
  }
  if (support::supportPinataAStarIsActorOnAStar(actor) != 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82472670, entityStrategyPinataAnimalIdMoveCanDo);

// entityStrategyPinataAnimalIdMoveRelease(strategy): reluctant surfaces avoided again; an animal that may cross
// boundary surfaces gets its surface costs back for not crossing them. The move off the solid surface forgotten.
void entityStrategyPinataAnimalIdMoveRelease(entityStrategyPinataAnimalInst_s* strategy) {
  entityMindPinataAnimalInst_s* mind = AnimalMind(Actor(strategy));
  if (mind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  }
  if (entityMindPinataAnimalInstGetWillCrossBoundarySurface(mind) != 0) {
    const uint32_t tired = Tired(mind->mind.actor);
    entityMindPinataAnimal_meAdjustSurfaceCosts(mind, mind->willCrossReluctantSurfaces, 0, tired == 0 ? 1u : 0u);
  }
  strategy->_move.isMovingOffSolidSurface = 0;
}
DETIP_NATIVE(sub_82472A28, entityStrategyPinataAnimalIdMoveRelease);

// meDozeSetSubState(strategy, subState) (the Doze strategy's meSetSubState): 132 dozes off for a random time between
// the Doze parameters' bounds (the sleep transition); 160 gets up (onto its path when on one) and stands; 161 wakes with
// a start: a perched animal takes off, any other stands quickly and stays dizzied for the Sleep parameters' time.
void meDozeSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
  actor::actorMindInst_s* mind = ActorMind(body->actor);
  strategy->subState = static_cast<int32_t>(subState);
  const int32_t state = static_cast<int32_t>(subState);
  if (state == kDozeSleep) {
    const auto* params = reinterpret_cast<const DozeParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdDoze));
    const float unit = actor::RandomUnit();
    const float low = params->timeMin;
    const float high = params->timeMax;
    strategy->idTimer = low + (high - low) * unit;
    AddTransitionGoal(mind, kTransitionSleep);
  } else if (state == kDozeWake) {
    actor::actorMindGoalListClear(mind);
    if (BodyFlags(body)[kFlagClimbing] != 0) {
      AddTransitionGoal(mind, kTransitionPath);
      auto* climb = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, kGoalClimbAround));
      climb->extra.direction = 1;
      climb->extra.postEscapeDirection = 1;
      climb->extra.stopMinTime = 0.0f;
      climb->extra.stopMaxTime = 0.0f;
    }
    AddGoal(mind, kGoalGetStanding);
  } else if (state == kDozeWakeGroggy) {
    actor::actorMindGoalListClear(mind);
    if (BodyFlags(body)[kFlagHovers] != 0) {
      AddTransitionGoal(mind, kTransitionPerchQuick);
      AddGoal(mind, kGoalGetStandingQuick);
      return;
    }
    const auto* params = reinterpret_cast<const SleepParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdSleep));
    AddTransitionThenStand(mind, kTransitionStandQuick);
    AddTransitionGoal(mind, kTransitionDizzied);
    const float groggy = params->groggyTime;
    AddWaitSeconds(mind, groggy);
  }
}
DETIP_NATIVE(sub_82472FF8, meDozeSetSubState);

// entityStrategyPinataAnimalIdMoveTick(strategy): a move off a solid surface ends (the request dropped, the goals
// cleared) as soon as the animal stands on a surface whose tag it prefers. Otherwise 102 carries on with the move,
// reporting the request done or failed, and after a failure waits half a second to three (151); 151 then blocks Move a
// moment. Either way the animal picks what it does next.
void entityStrategyPinataAnimalIdMoveTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->_move.isMovingOffSolidSurface != 0) {
    avatar::avatarInst_s* mindActor = mind->actor;
    if (support::supportPinataActorIsOnSurfaceWithPreference(mindActor, 0) != 0) {
      const int32_t tag = support::supportPinataSurfaceGetTagFromType(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->previousSurface);
      if (tag != kTagNull) {
        // The original reads the movement table through guest address 816 when the actor has no stats; natively that
        // counts as not preferred.
        const stats::statsActorCommon_s* stats = JuiceStats(mindActor);
        if (stats != nullptr && stats::supportPinataTagClassifyGetOffsetFromStartOfClass(reinterpret_cast<const uint32_t*>(&stats->movement), tag) == kPreferred) {
          if (strategy->_moveRequest.isAccepted != 0) {
            ClearMoveRequest(strategy);
          }
          actor::actorMindGoalListClear(mind);
          entityStrategyPinataAnimalIdMove_meDoSomething(strategy);
          return;
        }
      }
    }
  }
  const int32_t subState = strategy->subState;
  if (subState == kSubStateMoving) {
    uint32_t succeeded = 0;
    const int32_t finished = entityStrategyPinataAnimalMoveTickX(strategy, &succeeded);
    if (finished == 0 && succeeded != 0) {
      return;
    }
    if (strategy->_moveRequest.isAccepted != 0) {
      entityStrategyPinataAnimalMoveRequestCompleted(strategy, static_cast<int32_t>(succeeded));
    }
    if (succeeded != 0) {
      entityStrategyPinataAnimalIdMove_meDoSomething(strategy);
      return;
    }
    AddWaitGoal(mind, kWaitMin, kWaitMax);
    strategy->subState = kSubStateWait;
  } else if (subState == kSubStateWait) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdMove, kBlockTime);
    entityStrategyPinataAnimalIdMove_meDoSomething(strategy);
  }
}
DETIP_NATIVE(sub_82472AE8, entityStrategyPinataAnimalIdMoveTick);

// entityStrategyPinataAnimalIdMoveExitInterrupted(strategy): a move request in progress completes as failed; the
// strategy ends (sub state 48).
void entityStrategyPinataAnimalIdMoveExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_moveRequest.isAccepted != 0) {
    entityStrategyPinataAnimalMoveRequestCompleted(strategy, 0);
  }
  strategy->subState = kSubStateInterrupted;
}
DETIP_NATIVE(sub_82472C78, entityStrategyPinataAnimalIdMoveExitInterrupted);

// entityStrategyPinataAnimalIdMove_meDoSomething(strategy): after a move, Seedos (tag 387) tries his strategy for inside
// the garden (1096 when his body is not in the garden, and when even that fails he warps back to where he spawned),
// Dastardos (402) asks his controller, and any other animal picks something else.
void entityStrategyPinataAnimalIdMove_meDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
  switch (actor->_pinata.tag) {
    case kTagSeedos: {
      const int32_t next = ActorBodyFlags(actor)[kFlagInGarden] != 0 ? static_cast<int32_t>(scenecontrol::entitySceneControlPinataSeedosGetInsideGardenStrategy(garden)) : kStrategySeedosLeave;
      if (TryToDo(strategy, next) == 0 && next == kStrategySeedosLeave) {
        scenecontrol::entitySceneControlPinataSeedos_meWarpSeedosToSpawnPoint(actor);
      }
      return;
    }
    case kTagDastardos:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(garden::gardenMainGetDastardosWorkspace(garden));
      return;
    default:
      DoSomething(strategy);
      return;
  }
}
DETIP_NATIVE(sub_82472F58, entityStrategyPinataAnimalIdMove_meDoSomething);

// entityStrategyPinataAnimalIdMove_meFindDestination(strategy, out, actor): where the move goes, in out. A waiting move
// request is taken first, searched around its point in the actor's facing direction; then a safe approach in front of
// the actor (refused when the actor is on the astar graph and a sphere swept there hits something solid); then any
// point near the actor. 1 when one was found.
int32_t entityStrategyPinataAnimalIdMove_meFindDestination(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, avatar::avatarInst_s* actor) {
  const float size = BodySize(ActorBody(actor));
  mlVec pos;
  avatar::avatarPosGet(actor, &pos);

  // How the point is picked: 3 for a tired animal or one in the garden (or no animal), else 2 when its body runs, else
  // 1.
  uint32_t kind = 3;
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint32_t tagClass = actor->_pinata.tagClass;
  if ((tagClass == kTagClassAnimal || tagClass == kTagClassType2) && body != nullptr && BodyFlags(body)[kFlagNotRested] == 0 && BodyFlags(body)[kFlagInGarden] == 0) {
    kind = BodyFlags(body)[kFlagRunning] != 0 ? 2u : 1u;
  }

  entityStrategyPinataAnimalMoveRequestInst_s& request = strategy->_moveRequest;
  if (request.expireTimer > 0.0f) {
    request.expireTimer = 0.0f;
    avatar::avatarInst_s* requester = Actor(strategy);
    request.isAccepted = 1;
    actor::actorBodyInst_s* myBody = ActorBody(actor);
    const mlVec point = request.wp;
    const float reach = BodySize(myBody) * 2.0f + request.radius;
    const float requesterSize = BodySize(ActorBody(requester)) * 2.0f;
    const float radius = std::max(requesterSize, reach);
    ml::mlRot_s rot;
    avatar::avatarRotGetPYR(actor, &rot);
    // The original's r6 to r8 are leftovers, and its two stack words (1 and the region flags 5) are not read.
    if (support::supportPinataActorStrategyDestinationSelectSafePointSectorExpand(strategy, out, &point, 1, kind, rot.y, radius, radius * 2.0f) != 0) {
      return 1;
    }
  }

  actor::actorBodyInst_s* strategyBody = ActorBody(Actor(strategy));
  int32_t found = static_cast<int32_t>(support::supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, out, actor, 0, kind, nullptr, BodySize(strategyBody) * 2.0f));
  if (found != 0) {
    if (support::supportPinataAStarIsActorOnAStar(actor) != 0) {
      mlVec from;
      avatar::avatarPosGet(actor, &from);
      scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(scene::appSceneGetObjHits(actor->scene));
      *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(scene::sceneObjHitWorkspaceGetIgnoreList(hits))) = actor;
      if (scene::sceneObjHitTestMovingSphereVol(hits, &from, out, size, kHitMaskSolid) != 0) {
        found = 0;
      }
      scene::sceneObjHitUnlock(hits);
    }
    if (found != 0) {
      return 1;
    }
  }

  // The original's r6 and r7 are leftovers the search does not read.
  return support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, &pos, 1, kind, 1, 0, size, size * kNearSpread) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82472CC0, entityStrategyPinataAnimalIdMove_meFindDestination);

// entityStrategyPinataAnimalIdMoveInit(strategy): the animal heads for a destination (found again willing to cross
// reluctant surfaces when the first search fails), tiptoeing off a surface it prefers when it is not perched, at a
// random urgency between 1.8 and 2 (0.5 when heartbroken); sub state 102. With no destination Dastardos asks his
// controller, and any other animal (Move blocked a second when directed) fails its request and waits.
void entityStrategyPinataAnimalIdMoveInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
  const uint8_t perched = BodyFlags(body)[kFlagHovers];
  if (mind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  }
  mlVec destination;
  if (entityStrategyPinataAnimalIdMove_meFindDestination(strategy, &destination, actor) == 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 1);
    if (entityStrategyPinataAnimalIdMove_meFindDestination(strategy, &destination, actor) == 0) {
      if (actor->_pinata.tag == kTagDastardos) {
        scenecontrol::entitySceneControlPinataDastardosDoSomething(garden::gardenMainGetDastardosWorkspace(pinataactor::PinataActorOf(actor)->juice.garden));
        return;
      }
      if (BodyFlags(body)[kFlagDirected] != 0) {
        entityStrategyPinataAnimalSelectorBlockStrategyForTime(ActorStrategy(actor), kStrategyIdMove, 1.0f);
      }
      if (strategy->_moveRequest.isAccepted != 0) {
        entityStrategyPinataAnimalMoveRequestCompleted(strategy, 0);
      }
      entityStrategyPinataSelectorGotoWait(strategy, &strategy->_selector);
      return;
    }
  }

  // The move: fly or walk at urgency 1, decelerating, starting quickly, finishing when stationary, to a safe
  // destination, obeying the no fly period, starting from a run; then (as the original rewrites them) no clipping, no
  // occupancy ignored, moving close when it fails and ignoring the close enough check.
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = kMoveFlyOrWalk;
  context.urgency = 1.0f;
  if (perched == 0 && support::supportPinataActorIsOnSurfaceWithPreference(actor, 1) != 0 && mind->willCrossReluctantSurfaces == 0) {
    strategy->_move.isMovingOffSolidSurface = 1;
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 1);
    context.moveMask = kMoveTiptoe;
  }
  if (garden::gardenRegionContainsPosition(scene::appSceneGetRegions(garden::gardenMainGetScene(garden)), &destination, kRegionAny) == 0 && entityMindPinataAnimalInstGetWillCrossBoundarySurface(mind) == 0) {
    const uint32_t tired = Tired(mind->mind.actor);
    entityMindPinataAnimal_meAdjustSurfaceCosts(mind, mind->willCrossReluctantSurfaces, 1, tired == 0 ? 1u : 0u);
  }
  float urgency = kHeartbroken;
  if (support::supportPinataMsg_Send_GetHeartbroken(actor) == 0) {
    urgency = actor::RandomUnit() * kUrgencySpread + kUrgencyLow;
  }
  context.urgency = urgency;
  context.allowClipping = 0;
  context.ignoreActorOccupancy = 0;
  context.startMovingQuickly = 1;
  context.moveCloseWhenFail = 1;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &destination);
  strategy->subState = kSubStateMoving;
}
DETIP_NATIVE(sub_82472748, entityStrategyPinataAnimalIdMoveInit);

}  // namespace detip::native::entity
