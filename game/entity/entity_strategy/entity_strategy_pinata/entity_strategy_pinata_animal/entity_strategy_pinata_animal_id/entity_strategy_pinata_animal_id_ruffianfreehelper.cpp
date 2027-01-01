// entity_strategy_pinata_animal_id_ruffianfreehelper, native: the strategy where a ruffian comes to free a trapped
// helper and walks it out of its trap (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_ruffianfreehelper.cpp).

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_partition_types.h"
#include "game/tags/ruffian_tags.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagIsHelper = 54;    // +1094
constexpr uint32_t kFlagTrampling = 74;   // +1114
constexpr uint32_t kFlagTired = 80;       // +1120

constexpr int32_t kRuffianFreer = 2;      // the ruffian type that frees helpers
constexpr int32_t kStrategyTrapped = 1223;  // the strategy of a helper waiting to be freed

constexpr int32_t kSubStateGoToHelper = 3;
constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateWalkHelperOut = 95;

constexpr uint32_t kHitMaskObstruction = 4;

constexpr float kRadiusStep = 4.0f;    // 0x8216118C
constexpr float kWaitLongest = 4.0f;   // 0x8216118C

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

using pinataactor::StandSpace;

// The ruffian's node of the garden's ruffian lists (the actor's juice's garden).
entitySceneControlPinataRuffianNode_s* RuffianNode(avatar::avatarInst_s* actor) {
  return scenecontrol::entitySceneControlPinataRuffiansGetRuffianNode(garden::gardenMainGetRuffians(avatar::avatarInstGetJuice(actor)->garden), actor);
}

// The surface costs of the mind's own actor adjusted: boundaries crossed or not as asked, reluctant surfaces crossed
// by a normal or hungry animal whose body's flag 80 is clear.
void AdjustSurfaceCosts(actor::actorMindInst_s* mind, uint32_t crossBoundary) {
  avatar::avatarInst_s* actor = mind->actor;
  const uint32_t tagClass = actor->_pinata.tagClass;
  uint8_t tired = 1;
  if ((tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr) {
    tired = Flags(ActorBody(actor))[kFlagTired];
  }
  entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces, crossBoundary, tired == 0 ? 1 : 0);
}

// Whether the node's helper is still waiting in its trap to be freed.
bool HelperWaits(avatar::avatarInst_s* helper) {
  return helper != nullptr && Flags(ActorBody(helper))[kFlagIsHelper] != 0 && static_cast<int32_t>(ActorStrategy(helper)->_strategy.strategyId) == kStrategyTrapped;
}

// The walk to the target: the distance to it plus both stand spaces is how far the ruffian may stand off; it breaks
// through what is in the way and walks there, ignoring the close enough check when the step asks.
void WalkToFree(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, actor::actorMindInst_s* mind, entitySceneControlPinataRuffianNode_s* node, const ml::mlVec& target, const ml::mlVec& from, uint32_t ignoreCloseEnough) {
  const ml::mlVec delta = target - from;
  const float helperSpace = support::supportPinataActorGetStandSpaceForFreeSpace(node->targetHelper);
  const float ruffianSpace = support::supportPinataActorGetStandSpaceForFreeSpace(node->actor);
  const float spaces = helperSpace + ruffianSpace;
  const float distance = Length(delta);
  strategy->_ruffianFreeHelper.ignoreAvatarSearchRadius = spaces + distance;
  Flags(body)[kFlagTrampling] = 1;
  AdjustSurfaceCosts(mind, 1);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), 1);
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, strategy->_ruffianFreeHelper.ignoreAvatarSearchRadius, 0);
  AnimalMind(node->actor)->_pathIgnore.treatIgnoredAsExtraCost = 1;
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = 1.0f;
  move.decel = 0;
  move.allowClipping = 1;
  move.isWillingToCrossBoundaries = 1;
  move.makeDestinationSafe = 0;
  move.ignoreCloseEnoughCheck = ignoreCloseEnough;
  meMoveToPosition(&move, &target);
}

// The reach the walk stands off at: both stand spaces (the helper's first) plus the distance from the ruffian to the
// target.
float StandOffReach(entitySceneControlPinataRuffianNode_s* node, float distance) {
  const float helperSpace = support::supportPinataActorGetStandSpaceForFreeSpace(node->targetHelper);
  const float ruffianSpace = support::supportPinataActorGetStandSpaceForFreeSpace(node->actor);
  return helperSpace + ruffianSpace + distance;
}

// The reach stored, the ruffian's path told to break through what lies within it, and its mind to break through.
void BreakThroughTo(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, float reach) {
  strategy->_ruffianFreeHelper.ignoreAvatarSearchRadius = reach;
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, reach, 0);
  AnimalMind(actor)->_pathIgnore.treatIgnoredAsExtraCost = 1;
}

// An avatar's size along its scale: its model's scale, its animated cylinder's radius and its own scale.
float ScaledSize(avatar::avatarInst_s* avatar) {
  return (avatar->_model.scale.z * avatar->_extent.animatedCylinder.radius) * avatar->scale.z;
}

// The first obstruction within the hit sphere's radius of the ruffian (other than the helper and the ruffian itself)
// that it can break through goes on its trample list.
void TrampleObstruction(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, entitySceneControlPinataRuffianNode_s* node, ml::mlVec* pos) {
  avatar::avatarPosGet(actor, pos);
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(app::appSceneGetObjHits(actor->scene));
  const int32_t count = scene::sceneObjHitTestStaticSphereVol(hits, pos, strategy->_ruffianFreeHelper.ruffianLeavingHitSphereRadius, kHitMaskObstruction);
  for (int32_t i = 0; i < count; ++i) {
    avatar::avatarInst_s* avatar = hits->contacts[i].avatar;
    if (avatar == node->targetHelper || avatar == node->actor) {
      continue;
    }
    if (support::supportPinataAvatarCanBreakThroughObstruction(actor, avatar) != 0) {
      scenecontrol::entitySceneControlPinataRuffiansGetTrampleAvatar(actor, avatar);
      break;
    }
  }
  // sceneObjHitUnlock, inlined: the ignore list emptied and the partition's lock of this workspace cleared.
  ds::dsList_s* list = hits->ignoreList;
  uint8_t* const base = list->base;
  list->listSize = 0;
  list->top = base;
  app::appSceneGetPartition(hits->scene)->_common.isLocked[hits->index] = 0;
}

}  // namespace

// entityStrategyPinataAnimalIdRuffianFreeHelperCanDo(strategy): 1 for a ruffian of the freeing type, else 0.
float entityStrategyPinataAnimalIdRuffianFreeHelperCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (tags::IsRuffianTag(actor->_pinata.tag) && scenecontrol::entitySceneControlPinataRuffiansGetRuffianType(actor) == kRuffianFreer) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8248CF40, entityStrategyPinataAnimalIdRuffianFreeHelperCanDo);

// entityStrategyPinataAnimalIdRuffianFreeHelperIntendToDo(strategy): 1 when the ruffian's node has a helper to free,
// else 0.
float entityStrategyPinataAnimalIdRuffianFreeHelperIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  entitySceneControlPinataRuffianNode_s* node = RuffianNode(Actor(strategy));
  return node->targetHelper != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8248CFA8, entityStrategyPinataAnimalIdRuffianFreeHelperIntendToDo);

// entityStrategyPinataAnimalIdRuffianFreeHelperRelease(strategy): the body stops trampling and the hit sphere radius
// is cleared.
void entityStrategyPinataAnimalIdRuffianFreeHelperRelease(entityStrategyPinataAnimalInst_s* strategy) {
  Flags(Body(strategy))[kFlagTrampling] = 0;
  strategy->_ruffianFreeHelper.ruffianLeavingHitSphereRadius = 0.0f;
}
DETIP_NATIVE(sub_8248D188, entityStrategyPinataAnimalIdRuffianFreeHelperRelease);

// entityStrategyPinataAnimalIdRuffianFreeHelperInit(strategy): the hit sphere radius set (when it is clear) to twice
// the longer stand space of the ruffian and the helper; the walk to the helper starts.
void entityStrategyPinataAnimalIdRuffianFreeHelperInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entitySceneControlPinataRuffianNode_s* node = RuffianNode(actor);
  pinataactor::PinataActorOf(actor)->rampageHits = 0;
  const bool clear = strategy->_ruffianFreeHelper.ruffianLeavingHitSphereRadius == 0.0f;
  const float ruffian = StandSpace(ActorBody(node->actor)) * 2.0f;
  const float helper = StandSpace(ActorBody(node->targetHelper)) * 2.0f;
  if (clear) {
    strategy->_ruffianFreeHelper.ruffianLeavingHitSphereRadius = std::max(helper, ruffian);
  }
  entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(strategy, kSubStateGoToHelper);
}
DETIP_NATIVE(sub_8248D008, entityStrategyPinataAnimalIdRuffianFreeHelperInit);

// entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(strategy, subState): the walk to the trapped helper, or,
// with a helper still waiting in its trap (strategy 1223) whose walk out position is known, the walk to that position
// (the hit sphere 4 larger); otherwise done.
void entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entitySceneControlPinataRuffianNode_s* node = RuffianNode(actor);
  strategy->subState = static_cast<int32_t>(state);
  ml::mlVec target;
  ml::mlVec from;
  if (static_cast<int32_t>(state) == kSubStateGoToHelper) {
    avatar::avatarPosGet(node->actor, &from);
    avatar::avatarPosGet(node->targetHelper, &target);
    WalkToFree(strategy, actor, body, mind, node, target, from, 1);
    return;
  }
  if (static_cast<int32_t>(state) != kSubStateWalkHelperOut) {
    return;
  }
  avatar::avatarInst_s* helper = node->targetHelper;
  if (!HelperWaits(helper) || entityMindPinataAnimalTrappedForceCalculateIsTrapped(AnimalMind(helper)) == 0 || support::supportPinataMsg_Send_GetTrappedWalkOutPosition(node->targetHelper, &target) == 0) {
    entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(strategy, kSubStateDone);
    return;
  }
  avatar::avatarPosGet(node->actor, &from);
  WalkToFree(strategy, actor, body, mind, node, target, from, 0);
  strategy->_ruffianFreeHelper.ruffianLeavingHitSphereRadius += kRadiusStep;
}
DETIP_NATIVE(sub_8248D568, entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState);

// entityStrategyPinataAnimalIdRuffianFreeHelperTick(strategy): 3 walks to the helper, breaking through what is in the
// way, and moves on to walking it out (95) once there or once close enough for both their sizes; 95 walks the helper
// out while it is still trapped (else done, 43), trampling what blocks the way, and waits 2 to 4 seconds at the end; 43
// lets the ruffians pick what to do next.
void entityStrategyPinataAnimalIdRuffianFreeHelperTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  avatar::avatarInst_s* actor = Actor(strategy);
  uint32_t reached = 0;
  ml::mlVec target;
  ml::mlVec from;
  if (subState == kSubStateGoToHelper) {
    entitySceneControlPinataRuffianNode_s* node = RuffianNode(actor);
    avatar::avatarPosGet(node->actor, &from);
    avatar::avatarPosGet(node->targetHelper, &target);
    BreakThroughTo(strategy, actor, StandOffReach(node, Distance(target, from)));
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
      entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(strategy, reached != 0 ? kSubStateWalkHelperOut : kSubStateGoToHelper);
    }
    avatar::avatarInst_s* helper = node->targetHelper;
    const float actorSize = ScaledSize(actor);
    const float helperSize = ScaledSize(helper);
    avatar::avatarPosGet(actor, &from);
    avatar::avatarPosGet(node->targetHelper, &target);
    const float close = std::fabs(helperSize) + std::fabs(actorSize);
    if (DistanceSq(from, target) > close * close) {
      return;
    }
    entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(strategy, kSubStateWalkHelperOut);
    return;
  }
  if (subState == kSubStateDone) {
    scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
    return;
  }
  if (subState != kSubStateWalkHelperOut) {
    return;
  }
  entitySceneControlPinataRuffianNode_s* node = RuffianNode(actor);
  avatar::avatarInst_s* helper = node->targetHelper;
  if (!HelperWaits(helper) || support::supportPinataMsg_Send_GetTrappedWalkOutPosition(helper, &target) == 0) {
    strategy->subState = kSubStateDone;
    return;
  }
  avatar::avatarPosGet(node->actor, &from);
  BreakThroughTo(strategy, actor, StandOffReach(node, Distance(target, from)));
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    TrampleObstruction(strategy, actor, node, &from);
    return;
  }
  if (reached != 0) {
    entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(strategy, kSubStateGoToHelper);
    return;
  }
  AddWaitGoal(ActorMind(actor), 2.0f, kWaitLongest);
  entityStrategyPinataAnimalIdRuffianFreeHelper_meSetSubState(strategy, kSubStateWalkHelperOut);
}
DETIP_NATIVE(sub_8248D1A8, entityStrategyPinataAnimalIdRuffianFreeHelperTick);

}  // namespace detip::native::entity
