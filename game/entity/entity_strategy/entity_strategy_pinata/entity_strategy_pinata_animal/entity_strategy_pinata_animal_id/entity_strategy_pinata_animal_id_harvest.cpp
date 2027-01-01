// entity_strategy_pinata_animal_id_harvest, native: the Harvest strategy: the harvester (tag 397) harvests the garden.

#include <algorithm>
#include <cmath>

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace id05;

namespace {

constexpr int32_t kStrategyIdHarvest = 1117;
constexpr int32_t kStrategyIdWander = 1235;
constexpr int32_t kTagHarvester = 397;

// The body's flags: in the garden, given something to do, and busy (the harvest declined).
constexpr uint32_t kBodyInGarden = 1139;
constexpr uint32_t kBodyOccupied = 1078;
constexpr uint32_t kBodyHarvestDeclined = 1161;

// The sub states.
constexpr uint32_t kSubStateMoving = 3;
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateStart = 91;
constexpr uint32_t kSubStateSearch = 100;
constexpr uint32_t kSubStateHarvesting = 116;
constexpr uint32_t kSubStateContinue = 169;

constexpr int32_t kClassProduce = 46;
constexpr uint32_t kMsgHarvestOff = 345;
constexpr uint32_t kMsgHasMore = 346;   // +4 nonzero when the produce has more to give
constexpr uint32_t kMsgYield = 347;     // +4 where the produce writes its yield
constexpr uint32_t kStatHarvested = 9277;
constexpr uint32_t kEventHarvested = 21;
constexpr uint32_t kEventYield = 22;
constexpr uint32_t kAnimEventPick = 55;
[[maybe_unused]] constexpr uint32_t kStartHarvestEvent = 19;

constexpr float kHomeScale = 50.0f;      // 0x820E74EC
constexpr float kHarvestTime = 20.0f;    // 0x8215C718
constexpr float kReachScale = 2.0f;      // 0x820E6F80
constexpr float kTurnTolerance = 5.0f;   // 0x820E6E90
constexpr float kReachDistance = 80.0f;  // 0x821616C8: how far from the produce a sight check is worth it
constexpr float kBlockTime = 5.0f;       // 0x820E6E90
constexpr uint32_t kHitMask = 6;

// The search flags of the produce search (0x820DA08C: none).
constexpr scene::scenePinataSearchFlags_s kNoSearchFlags = {0, 0, 0};

// objMsg_e 346: whether the produce has more to give (+4, answered).
struct MsgHasMore {
  obj::objMsg_s header;
  int32_t answer;  // +0x04
};

// objMsg_e 347: the produce writes its yield where +4 points.
struct MsgYield {
  obj::objMsg_s header;
  Ptr<int32_t> yield;  // +0x04
};

// objMsg_e 160, 316 and 317: an avatar going away (+4).
struct MsgAvatarGone {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// objMsg_e 11: a body event, its kind the half word at +8 of the event record at +12.
struct MsgBodyEvent {
  obj::objMsg_s header;
  uint8_t unknown_04[8];
  Ptr<const actor::actorStrategyActionData_s> event;  // +0x0C
};

// Back to searching (100), the harvest no longer active.
void SearchAgain(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kSubStateSearch;
  strategy->_harvest.harvesting = 0;
}

// The produce search's filter: the harvester can harvest the candidate (meCanHarvestAvatar).
int32_t CanHarvestCallback(void* harvester, avatar::avatarInst_s* candidate) {
  return support::meCanHarvestAvatar(static_cast<avatar::avatarInst_s*>(harvester), candidate);
}

const HarvestParams* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const HarvestParams*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdHarvest));
}

// meHeadToHarvest(strategy): the harvester moves in front of the produce (its Harvest parameters' distance, at least
// twice its reach), turns to face it (within 5) and pops its state; it looks at the produce and the harvesting is
// active.
void meHeadToHarvest(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  const HarvestParams* params = Params(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(strategy->_harvest.itemToCollect, &pos);
  actor::actorMindGoalListClear(mind);
  actor::actorBodyInst_s* body = Body(strategy);
  const float distance = params->distance;
  const float reach = body->actor->scale.z * body->radius * kReachScale;
  const float range = std::max(distance, reach);
  support::supportPinataActorStrategyMoveToDistanceInFrontOfTargetX(strategy, strategy->_harvest.itemToCollect, 0, 1, 1, nullptr, 1, kReachScale, distance, range);
  actor::actorMindGoal_s* face = AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint);
  AddTransitionGoal(mind, kTransitionPopState);
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(face);
  turn->extra.tolerance = kTurnTolerance;
  turn->extra.targetPosition = pos;
  entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, strategy->_harvest.itemToCollect);
  strategy->_harvest.harvesting = 1;
}
DETIP_NATIVE(sub_82468FD0, meHeadToHarvest);

// meStartHarvesting(strategy): a pickable produce is harvested (its deflection ignored, the harvester turning to face
// and looking at it, the harvest transition played); else the harvester misses (the miss transition) and stops (sub
// state 43).
void meStartHarvesting(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* produce = strategy->_harvest.itemToCollect;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (produce != nullptr && support::supportPinataPickUpCanBePickedUp(produce) != 0) {
    strategy->_harvest.harvesting = 1;
    avatar::avatarDeflectAddIgnoreAvatar(actor, strategy->_harvest.itemToCollect);
    ml::mlVec pos;
    avatar::avatarPosGet(strategy->_harvest.itemToCollect, &pos);
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
    entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, strategy->_harvest.itemToCollect);
    AddTransitionGoal(mind, kTransitionHarvest);
    return;
  }
  AddTransitionGoal(mind, kTransitionHarvestMiss);
  strategy->_harvest.harvesting = 0;
  entityStrategyPinataAnimalIdHarvest_meSetSubState(strategy, kSubStateDone);
}
DETIP_NATIVE(sub_824690E0, meStartHarvesting);

// meContinueHarvesting(strategy): 1 while the produce has more to give (message 346); else the harvester stands, and
// the produce, asked for its yield (347), credits the player with it (stat 9277, memory events 21 and 22) and is let
// go. 0.
int32_t meContinueHarvesting(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* produce = strategy->_harvest.itemToCollect;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (produce != nullptr) {
    MsgHasMore more;
    obj::objMsgInit(&more.header, kMsgHasMore);
    more.answer = 0;
    actor::SendMsg(produce, &more.header);
    if (more.answer != 0) {
      return 1;
    }
  }
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
  produce = strategy->_harvest.itemToCollect;
  if (produce == nullptr) {
    return 0;
  }
  int32_t yield = 0;  // the original leaves it as its frame had it; the produce writes it
  MsgYield msg;
  obj::objMsgInit(&msg.header, kMsgYield);
  msg.yield = &yield;
  actor::SendMsg(produce, &msg.header);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr && yield >= 0) {
    player::playerCreditsCredit(player::playerInstGetCurrentPlayer(), static_cast<uint32_t>(yield));
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatHarvested);
    requirements::requirementsMemoryRememberEvent(kEventHarvested, actor, actor, 1);
    requirements::requirementsMemoryRememberEvent(kEventYield, actor, actor, static_cast<uint32_t>(yield));
  }
  strategy->_harvest.itemToCollect = nullptr;
  return 0;
}
DETIP_NATIVE(sub_824691C0, meContinueHarvesting);

// meInterruptHarvesting(strategy): a produce with more to give (346) is told the harvest is off (345), its deflection
// no longer ignored, and forgotten; the harvesting stops.
void meInterruptHarvesting(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* produce = strategy->_harvest.itemToCollect;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (produce != nullptr) {
    MsgHasMore more;
    obj::objMsgInit(&more.header, kMsgHasMore);
    more.answer = 0;
    actor::SendMsg(produce, &more.header);
    if (more.answer != 0) {
      obj::objMsg_s off;
      obj::objMsgInit(&off, kMsgHarvestOff);
      actor::SendMsg(strategy->_harvest.itemToCollect, &off);
      avatar::avatarDeflectRemoveIgnoreAvatar(actor, strategy->_harvest.itemToCollect);
      strategy->_harvest.itemToCollect = nullptr;
    }
  }
  strategy->_harvest.harvesting = 0;
}
DETIP_NATIVE(sub_82469340, meInterruptHarvesting);

// Whether the harvester, still short of its produce at the end of a move, is within 80 of it with a clear line of sight
// (its own and the produce's volumes ignored).
bool CanReachProduce(avatar::avatarInst_s* actor, avatar::avatarInst_s* produce) {
  ml::mlVec from;
  ml::mlVec to;
  avatar::avatarPosGet(actor, &from);
  avatar::avatarPosGet(produce, &to);
  const float distanceSqr = DistanceSq(from, to);
  const float distance = std::sqrt(distanceSqr);
  if (distance > kReachDistance) {
    return false;
  }
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(app::appSceneGetObjHits(actor->scene));
  Ptr<ds::dsList_s>* ignore = scene::sceneObjHitWorkspaceGetIgnoreList(hits);
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(ignore)) = actor;
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(ignore)) = produce;
  const bool blocked = scene::sceneObjHitTestMovingPointVol(hits, &from, &to, kHitMask) != 0;
  scene::sceneObjHitUnlock(hits);
  return !blocked;
}

}  // namespace

// entityStrategyPinataAnimalIdHarvestCanDo(strategy): 1 for the harvester in the garden that is not busy (given
// something to do without being declined), else 0.
float entityStrategyPinataAnimalIdHarvestCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (actor->_pinata.tag != kTagHarvester || FlagAt(actor, kBodyInGarden) == 0) {
    return 0.0f;
  }
  if (FlagAt(actor, kBodyOccupied) != 0 && FlagAt(actor, kBodyHarvestDeclined) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82468668, entityStrategyPinataAnimalIdHarvestCanDo);

// entityStrategyPinataAnimalIdHarvestTick(strategy): 91 starts searching (100); 100 searches from where the harvester
// stands (the spot kept as its last search point) and heads for produce it found (3, else 43); 3 starts harvesting
// (116, 20 seconds) on arrival or when the produce is within 80 and in clear sight, else gives up (43); 116 searches
// again when its time runs out or the harvest ends; 169 searches again once nothing is left to harvest; 43 waits out
// its goals, blocks Harvest for 5 seconds and wanders off (or picks something else).
void entityStrategyPinataAnimalIdHarvestTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case kSubStateStart:
      SearchAgain(strategy);
      return;
    case kSubStateSearch: {
      ml::mlVec here;
      avatar::avatarPosGet(actor, &here);
      if (strategy->_harvest.itemToCollect == nullptr) {
        entityStrategyPinataAnimalIdHarvest_meSearchIfNeeded(strategy, &here);
        strategy->_harvest.lastSearchPoint = here;
      }
      if (strategy->_harvest.itemToCollect != nullptr) {
        meHeadToHarvest(strategy);
      } else {
        strategy->subState = kSubStateDone;
      }
      strategy->subState = strategy->_harvest.harvesting != 0 ? kSubStateMoving : kSubStateDone;
      return;
    }
    case kSubStateMoving: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (strategy->_harvest.harvesting == 0 || strategy->_harvest.itemToCollect == nullptr) {
        SearchAgain(strategy);
        return;
      }
      if (reached == 0 && !CanReachProduce(actor, strategy->_harvest.itemToCollect)) {
        strategy->subState = kSubStateDone;
        return;
      }
      strategy->subState = kSubStateHarvesting;
      strategy->_harvest.preppingTimer = kHarvestTime;
      meStartHarvesting(strategy);
      return;
    }
    case kSubStateHarvesting: {
      const float timer = strategy->_harvest.preppingTimer;
      if (timer == 0.0f) {
        SearchAgain(strategy);
        return;
      }
      if (IsSet(strategy->_harvest.preppingTimer)) {
        const float left = timer - StepOf(actor);
        const float next = std::max(left, 0.0f);
        strategy->_harvest.preppingTimer = next;
        if (next == 0.0f) {
          SearchAgain(strategy);
          return;
        }
      }
      if (strategy->_harvest.harvesting == 0) {
        SearchAgain(strategy);
      }
      return;
    }
    case kSubStateContinue:
      if (GoalListEmpty(mind) && meContinueHarvesting(strategy) == 0) {
        SearchAgain(strategy);
      }
      return;
    case kSubStateDone:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdHarvest, kBlockTime);
        if (TryToDo(strategy, kStrategyIdWander) == 0) {
          DoSomething(strategy);
        }
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82468798, entityStrategyPinataAnimalIdHarvestTick);

// entityStrategyPinataAnimalIdHarvestInit(strategy): the harvest starts (sub state 91).
void entityStrategyPinataAnimalIdHarvestInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdHarvest_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_82468758, entityStrategyPinataAnimalIdHarvestInit);

// entityStrategyPinataAnimalIdHarvestRelease(strategy): the harvesting interrupted, the sub state cleared.
void entityStrategyPinataAnimalIdHarvestRelease(entityStrategyPinataAnimalInst_s* strategy) {
  meInterruptHarvesting(strategy);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_82468760, entityStrategyPinataAnimalIdHarvestRelease);

// entityStrategyPinataAnimalIdHarvestIntendToDo(strategy): 1 for an offered produce the harvester can harvest (kept as
// the produce), or without one while it is not busy; a busy harvester has its busy flag cleared and declines.
float entityStrategyPinataAnimalIdHarvestIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* target = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_harvest.itemToCollect = nullptr;
  if (target != nullptr) {
    if (support::meCanHarvestAvatar(actor, target) != 0) {
      strategy->_harvest.itemToCollect = target;
      return 1.0f;
    }
    return 0.0f;
  }
  if (FlagAt(actor, kBodyHarvestDeclined) == 0) {
    return 1.0f;
  }
  FlagAt(actor, kBodyHarvestDeclined) = 0;
  return 0.0f;
}
DETIP_NATIVE(sub_824686B8, entityStrategyPinataAnimalIdHarvestIntendToDo);

// entityStrategyPinataAnimalIdHarvestMessage(strategy, msg): the produce going away (160, 316, 317) is forgotten; a
// body event (11) of kind 55 picks the produce (when it is still pickable; it is then handed over with event 19 and
// the strategy moves to sub state 169) or, without a produce, stops the harvesting; 556 interrupts it.
void entityStrategyPinataAnimalIdHarvestMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  switch (msg->id) {
    case 160:
    case 316:
    case 317:
      if (strategy->_harvest.itemToCollect == reinterpret_cast<MsgAvatarGone*>(msg)->avatar) {
        strategy->_harvest.itemToCollect = nullptr;
      }
      return;
    case 11: {
      if (reinterpret_cast<MsgBodyEvent*>(msg)->event->kind != kAnimEventPick) {
        return;
      }
      avatar::avatarInst_s* produce = strategy->_harvest.itemToCollect;
      if (produce == nullptr) {
        strategy->_harvest.harvesting = 0;
        return;
      }
      if (support::supportPinataPickUpCanBePickedUp(produce) == 0) {
        return;
      }
      avatar::avatarInst_s* actor = Actor(strategy);
      FlagAt(actor, kBodyHarvestDeclined) = 0;
      support::supportPinataMsg_Send_StartHarvesting(strategy->_harvest.itemToCollect, actor);
      support::supportPinataAvatarHarvestNetSyncSendHarvest(actor, strategy->_harvest.itemToCollect);
      strategy->subState = kSubStateContinue;
      return;
    }
    case 556:
      meInterruptHarvesting(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82468D40, entityStrategyPinataAnimalIdHarvestMessage);

// entityStrategyPinataAnimalIdHarvest_meSetSubState(strategy, subState): 91 keeps the harvester's start position
// scaled by its Harvest parameters (their home scale times 50), 100 ends the harvesting, 116 starts harvesting with
// 20 seconds to go.
void entityStrategyPinataAnimalIdHarvest_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateStart: {
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      const float scale = Params(strategy)->homeScale * kHomeScale;
      strategy->_harvest.lastSearchPoint = pos * scale;
      return;
    }
    case kSubStateSearch:
      strategy->_harvest.harvesting = 0;
      return;
    case kSubStateHarvesting:
      strategy->_harvest.preppingTimer = kHarvestTime;
      meStartHarvesting(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82468E30, entityStrategyPinataAnimalIdHarvest_meSetSubState);

// entityStrategyPinataAnimalIdHarvest_meSearchIfNeeded(strategy, pos): without a produce, the closest harvestable one
// within the harvester's range (its stats' search radius) around pos is searched; none found sends the helper out of
// work alert.
void entityStrategyPinataAnimalIdHarvest_meSearchIfNeeded(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (strategy->_harvest.itemToCollect != nullptr) {
    return;
  }
  app::appScene_s* scene = actor->scene;
  const float range = *stats::statsCommonGetSearchRadius(JuiceStats(actor));
  const int32_t produceClass = kClassProduce;
  float distance = 0.0f;
  avatar::avatarInst_s* produce = scene::meFindClose(scene, actor, pos, 0, scene::meMatchPinataClass, &produceClass, &kNoSearchFlags, 0, range, &distance, 1, CanHarvestCallback, actor, nullptr);
  strategy->_harvest.itemToCollect = produce;
  if (produce == nullptr) {
    support::supportPinataHelperSendOutOfWorkAlert(actor, strategy);
  }
}
DETIP_NATIVE(sub_82468EF8, entityStrategyPinataAnimalIdHarvest_meSearchIfNeeded);

}  // namespace detip::native::entity
