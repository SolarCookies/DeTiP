// entity_strategy_pinata_animal_id_returnfromparty, native: the strategy where an animal comes back from a party,
// warped to an entry point and walking back into the garden along a vertex path (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_returnfromparty.cpp).

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <limits>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/garden/garden_entrypoint_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagIsResident = 5;         // +1045
constexpr uint32_t kFlagEntering = 6;           // +1046
constexpr uint32_t kFlagOnPath = 11;            // +1051 already on its path
constexpr uint32_t kFlagRemoveOnArrival = 22;   // +1062
constexpr uint32_t kFlagStanding = 52;          // +1092
constexpr uint32_t kFlagAwake = 99;             // +1139
constexpr uint32_t kFlagWantsMore = 100;        // +1140

constexpr int32_t kStrategyAfterParty = 1191;
constexpr uint32_t kHideParty = 4;
constexpr uint32_t kHideNone = 0xFFFFFFFFu;

constexpr uint32_t kInterruptMask = 0x10000080;

constexpr uint32_t kStateClimb = 27;
constexpr uint32_t kStateArrived = 43;
constexpr uint32_t kStateEnterGarden = 47;
constexpr uint32_t kStateEntered = 57;
constexpr uint32_t kStateNextResident = 107;
constexpr uint32_t kStateWarp = 132;
constexpr uint32_t kStateNextVisitor = 134;
constexpr uint32_t kStateReturn = 135;
constexpr uint32_t kStateFlyApproach = 144;
constexpr uint32_t kStateWalkApproach = 145;
constexpr uint32_t kStateCheckGraph = 146;
constexpr uint32_t kStateOtherApproach = 147;
constexpr uint32_t kStateWait = 151;

constexpr float kWalkSpeed = 2.0f;       // 0x820E6F80
constexpr float kLongTime = 10000.0f;    // 0x82161140
constexpr float kApproachTime = 300.0f;  // 0x821614D4

// The entry point asset's hubs (garden::gardenEntryPointAsset_s): its return hubs, and its entry hubs with the stat that
// unlocks one (1 for always).
constexpr uint32_t kStatUnlocksSpawn = 29;
constexpr uint32_t kSpawnPointsMax = 256;

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

garden::gardenMain_s* GardenOf(avatar::avatarInst_s* actor) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene));
}

// The surface costs of the mind's own actor adjusted: boundaries crossed or not as asked, reluctant surfaces crossed
// by a normal or hungry animal whose body's flag 80 is clear.
void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  constexpr uint32_t kFlagTired = 80;  // +1120
  avatar::avatarInst_s* actor = mind->actor;
  const uint32_t tagClass = actor->_pinata.tagClass;
  uint8_t tired = 1;
  if ((tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr) {
    tired = Flags(ActorBody(actor))[kFlagTired];
  }
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces, crossBoundary, tired == 0 ? 1 : 0);
}

// A timer of the strategy counted down by the tick's step, never below zero; one whose bits are all clear is left
// alone.
void CountDown(float* timer, avatar::avatarInst_s* actor) {
  if (*timer != 0.0f || std::signbit(*timer)) {
    const float left = *timer - actor->_timer.secs;
    *timer = std::max(left, 0.0f);
  }
}

// The next warp try waits 1 to 3 seconds.
void NextWarpWait(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_returnFromParty.retryTimer = actor::RandomUnit() * 2.0f + 1.0f;
}

// The animal could not make it back in time: it stands quickly and is warped onto its path's point.
void WarpOntoPath(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind) {
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  support::supportPinataActorPosWarp(actor, &strategy->_approachGarden.finalDestination);
}

// One try of the warp: the hubs of the actor's entry point asset that mark picks are marked allowed (a byte per hub
// below 256), the asset closed, and an unused spawn point among them asked of the garden's way points (its position at
// pos, its hub at hub, the path's handle at out). The answer, or 0 without the asset.
template <typename Mark>
int32_t TrySpawnPoints(avatar::avatarInst_s* actor, Ptr<ds::dsHandleUnit_s>* out, uint8_t* allowed, ml::mlVec* pos, int32_t* hub, Mark mark) {
  const int32_t tag = actor->_pinata.tag;
  garden::gardenMain_s* garden = GardenOf(actor);
  uint8_t aid[obj::kAidSize] = {};
  garden::meFindEntryPointAsset(aid, tag);
  const auto* asset = static_cast<const garden::gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  if (asset == nullptr) {
    return 0;
  }
  gl::glMemClear1(allowed, 0, kSpawnPointsMax);
  mark(*asset, allowed);
  asset::assetManCloseData(asset);
  return garden::gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, 1, tag, out);
}

// Whether a spawn point is open to the actor: always (stat 1), just for fun, or when the auto player's stat unlocks it
// (the tutorial's player during a tutorial that has one, else the local player).
bool SpawnPointUnlocked(int32_t stat) {
  if (stat == garden::kEntryPointOpen || player::playerInstGetJustForFunFlag() != 0) {
    return true;
  }
  player::playerInst_s* player = player::playerInstGetTutorialFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr ? player::playerInstGetTutorialPlayer() : player::playerInstGetLocalPlayer();
  return support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatUnlocksSpawn, stat, player) != 0;
}

}  // namespace

// entityStrategyPinataAnimalIdReturnFromPartyRelease(strategy): the animal shown again with its hits reset, the hide
// messages sent, the sub state cleared, the way point hub released, the body no longer entering and the timer unset.
void entityStrategyPinataAnimalIdReturnFromPartyRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  support::supportPinataAvatarHideReturn(actor, kHideNone);
  actor->_hit.hitMask = 0;
  avatar::avatarHit_meInitialiseHits(actor);
  support::meSupportPinataAvatarHideSendMessage(actor, 0, 0, kHideNone);
  strategy->subState = 0;
  garden::gardenWayPointsFinishedWithHub(avatar::avatarInstGetJuice(actor)->garden, actor::AsObj(actor)->_id.complete.id);
  Flags(body)[kFlagEntering] = 0;
  strategy->_returnFromParty.returnTimer = std::numeric_limits<float>::quiet_NaN();  // 0x7FC00000
}
DETIP_NATIVE(sub_8248B100, entityStrategyPinataAnimalIdReturnFromPartyRelease);

// meFinishedEntering(strategy): an animal that is not awake and wants more tries strategy 1191; otherwise (or when
// that fails) it picks something to do. Once it has something, the garden's challenges are told.
void meFinishedEntering(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  bool doing = Flags(body)[kFlagAwake] == 0 && Flags(body)[kFlagWantsMore] != 0 && entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterParty, &strategy->_selector) != 0;
  if (!doing) {
    doing = entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector) != 0;
  }
  if (!doing) {
    return;
  }
  auto* challenges = static_cast<scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(static_cast<void*>(garden::gardenMainChallenges(GardenOf(actor))));
  if (challenges != nullptr) {
    scenecontrol::entitySceneControlPinataChallengesPinataReturnedFromParty(challenges, actor);
  }
}
DETIP_NATIVE(sub_8248BD70, meFinishedEntering);

// entityStrategyPinataAnimalIdReturnFromPartyInit(strategy): the animal comes back hidden from the party (hide 4, its
// hide message sent): one not already on its path stands quickly (unless it is standing) and plays the hidden
// transition. Boundaries are no longer crossed; the return starts (sub state 135) with the body entering at urgency
// 2, the timer at 10000 and a wait of 1 to 3 seconds.
void entityStrategyPinataAnimalIdReturnFromPartyInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  support::supportPinataAvatarHideReturn(actor, kHideParty);
  support::meSupportPinataAvatarHideSendMessage(actor, 0, 0, kHideParty);
  if (Flags(body)[kFlagOnPath] == 0) {
    if (Flags(ActorBody(actor))[kFlagStanding] == 0) {
      AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
    }
    AddTransitionGoal(mind, kTransitionHidden);
  }
  if (entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind)) != 0) {
    AdjustSurfaceCosts(mind, 0);
  }
  strategy->subState = kStateReturn;
  Flags(Body(strategy))[kFlagEntering] = 1;
  EntityPinataBodyOf(ActorBody(actor))->urgency = kWalkSpeed;
  const float roll = actor::RandomUnit();
  strategy->generalTimer = kLongTime;
  strategy->_returnFromParty.retryTimer = roll * kWalkSpeed + 1.0f;
}
DETIP_NATIVE(sub_8248AF70, entityStrategyPinataAnimalIdReturnFromPartyInit);

// meWarpToEntryPoint(actor, out): the actor warps to an unused spawn point: first among its entry point asset's return
// hubs, else among its entry hubs open to it. The way points' answer (0 when none was free); out takes the path's handle.
int32_t meWarpToEntryPoint(avatar::avatarInst_s* actor, Ptr<ds::dsHandleUnit_s>* out) {
  ml::mlVec pos;
  int32_t hub = 0;
  uint8_t allowedEntries[kSpawnPointsMax];
  uint8_t allowedSpawns[kSpawnPointsMax];
  int32_t found = TrySpawnPoints(actor, out, allowedEntries, &pos, &hub, [](const garden::gardenEntryPointAsset_s& asset, uint8_t* allowed) {
    for (const uint32_t marker : asset.returns) {
      if (marker < kSpawnPointsMax) {
        allowed[marker] = 1;
      }
    }
  });
  if (found == 0) {
    found = TrySpawnPoints(actor, out, allowedSpawns, &pos, &hub, [](const garden::gardenEntryPointAsset_s& asset, uint8_t* allowed) {
      for (const garden::gardenEntryPointEntry_s& entry : asset.entries) {
        if (SpawnPointUnlocked(entry.stat) && entry.markerId < kSpawnPointsMax) {
          allowed[entry.markerId] = 1;
        }
      }
    });
    if (found == 0) {
      return 0;
    }
  }
  support::supportPinataActorPosWarp(actor, &pos);
  return found;
}
DETIP_NATIVE(sub_8248B848, meWarpToEntryPoint);

// entityStrategyPinataAnimalIdReturnFromPartyTick(strategy): the return from the party. 135 waits for the goals to run
// out and its warp wait to end, then warps to an entry point and goes to 132; 132 waits for the party timer and the
// warp wait, warps again and, once on a vertex path, shows the animal and approaches along the path (300 seconds to
// arrive). 57 removes an animal that was only visiting, or moves a resident on; 146 warps an animal off the A* graph
// onto its path; 43 finishes the entry; 151 moves on once interrupted or idle. Any other sub state approaches along the
// path until the return timer runs out, then warps the animal in.
void entityStrategyPinataAnimalIdReturnFromPartyTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  actor::actorBodyInst_s* body = Body(strategy);
  const uint32_t subState = static_cast<uint32_t>(strategy->subState);
  Ptr<ds::dsHandleUnit_s> handle = nullptr;
  float* warpWait = &strategy->_returnFromParty.retryTimer;
  switch (subState) {
    case 0:
      return;
    case kStateReturn:
      if (!GoalListEmpty(mind) || (*warpWait == 0.0f && !std::signbit(*warpWait))) {
        return;
      }
      CountDown(warpWait, actor);
      if (!(*warpWait == 0.0f)) {
        return;
      }
      if (meWarpToEntryPoint(actor, &handle) != 0) {
        entityStrategyPinataAnimalIdReturnFromParty_meSetSubState(strategy, kStateWarp);
      }
      NextWarpWait(strategy);
      return;
    case kStateWarp:
      CountDown(&strategy->_returnFromParty.returnTimer, actor);
      if (strategy->_returnFromParty.returnTimer > 0.0f || (*warpWait == 0.0f && !std::signbit(*warpWait))) {
        return;
      }
      CountDown(warpWait, actor);
      if (!(*warpWait == 0.0f)) {
        return;
      }
      if (meWarpToEntryPoint(actor, &handle) != 0) {
        strategy->_returnFromParty.approachMode = 0;
        ds::dsHandleUnit_s* const path = handle;
        if (entityStrategyPinataAnimalVertexPathsGetOnSpecific(strategy, &path, 0, 0, &strategy->_approachGarden.finalDestination) != 0) {
          support::supportPinataAvatarHideReturn(actor, kHideNone);
          support::meSupportPinataAvatarHideSendMessage(actor, 0, 0, kHideNone);
          const int32_t type = strategy->_approachGarden.approachMode;
          const uint32_t next = (type == 0 || type == 2) ? kStateWalkApproach : type == 3 ? kStateFlyApproach : kStateOtherApproach;
          entityStrategyPinataAnimalVertexPathsTickApproach(strategy, next);
          strategy->generalTimer = kApproachTime;
        }
      }
      NextWarpWait(strategy);
      return;
    case kStateWait:
      if (interrupted == 0 && !GoalListEmpty(mind)) {
        return;
      }
      entityStrategyPinataAnimalIdReturnFromParty_meSetSubState(strategy, kStateArrived);
      return;
    case kStateEntered: {
      actor::actorBodyInst_s* actorBody = ActorBody(actor);
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (Flags(actorBody)[kFlagRemoveOnArrival] != 0) {
        scene::sceneAvatarRemoveInstX(actor);
        return;
      }
      entityStrategyPinataAnimalIdReturnFromParty_meSetSubState(strategy, Flags(actorBody)[kFlagIsResident] != 0 ? kStateNextResident : kStateNextVisitor);
      return;
    }
    case kStateArrived:
      strategy->_visit.tutorialWaitTimer = 0.0f;  // the path's progress
      Flags(body)[kFlagEntering] = 0;
      AdjustSurfaceCosts(mind, 0);
      meFinishedEntering(strategy);
      return;
    case kStateCheckGraph: {
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      if (scene::sceneAStarGetNodeFromPosition(app::appSceneGetAStarWorkspace(actor->scene), &pos) == -1) {
        WarpOntoPath(strategy, actor, mind);
      }
      meFinishedEntering(strategy);
      return;
    }
    default:
      CountDown(&strategy->generalTimer, actor);
      if (strategy->generalTimer > 0.0f) {
        entityStrategyPinataAnimalVertexPathsInitApproach(strategy);
        return;
      }
      WarpOntoPath(strategy, actor, mind);
      entityStrategyPinataAnimalIdReturnFromParty_meSetSubState(strategy, kStateArrived);
      return;
  }
}
DETIP_NATIVE(sub_8248B180, entityStrategyPinataAnimalIdReturnFromPartyTick);

// entityStrategyPinataAnimalIdReturnFromParty_meSetSubState(strategy, subState): 27 and 57 climb around in place; 47
// moves into the garden across boundaries, or failing that waits (151); 151 stands and waits 1 to 2 seconds.
void entityStrategyPinataAnimalIdReturnFromParty_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateClimb:
    case kStateEntered: {
      auto* climb = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
      climb->extra.direction = 1;
      climb->extra.postEscapeDirection = 1;
      climb->extra.stopMinTime = 0.0f;
      climb->extra.stopMaxTime = 0.0f;
      return;
    }
    case kStateEnterGarden:
      AdjustSurfaceCosts(mind, 1);
      if (entityStrategyPinataAnimalGardenMoveIntoGarden(strategy, nullptr, 0) != 0) {
        return;
      }
      actor = Actor(strategy);
      mind = ActorMind(actor);
      strategy->subState = kStateWait;
      [[fallthrough]];
    case kStateWait:
      AddGoal(ActorMind(actor), actor::actorMindGoalId_GetStanding);
      AddWaitGoal(mind, 1.0f, 2.0f);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8248BA58, entityStrategyPinataAnimalIdReturnFromParty_meSetSubState);

}  // namespace detip::native::entity
