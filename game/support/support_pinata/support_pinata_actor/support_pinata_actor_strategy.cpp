// support_pinata_actor_strategy, native: steps the pinata strategies share: a quick stand, meeting another pinata (a
// meet scene control both strategies hand over to), and moving to the front of a target or a point.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_meet_types.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr const char* kMeetSceneControl = "meetscenecontrol";  // 0x82130C2C
constexpr uint32_t kStrategyMeet = 1141;
constexpr int32_t kTagSpecialMover = 44;  // an animal that moves to the point without the approach

// The pinata states (avatarPinata_s.tagClass): 0 normal, 2 hungry.
constexpr uint32_t kStateNormal = 0;
constexpr uint32_t kStateHungry = 2;

// The move masks the moves to a target's front take (entityStrategyPinataAnimalMoveType_e bits).
constexpr uint32_t kMoveMaskFront = 3;
constexpr uint32_t kMoveMaskPoint = 33;

// The move the front moves hand meMoveToPosition: the fields every one of them sets alike, then their own.
entity::entityStrategyPinataAnimalMoveContext_s FrontMove(entity::entityStrategyPinataAnimalInst_s* strategy, uint32_t moveMask, float urgency) {
  entity::entityStrategyPinataAnimalMoveContext_s move{};
  move.animalStrategy = strategy;
  move.moveMask = moveMask;
  move.urgency = urgency;
  move.decel = 1;
  move.isPlayerDirected = 0;
  move.allowClipping = 1;
  move.ignoreActorOccupancy = 0;
  move.radiusThreshold = -1.0f;
  move.isWillingToCrossBoundaries = 0;
  move.startMovingQuickly = 1;
  move.forceGardenRegion = 0;
  move.finishWhenStationary = 1;
  move.ignoreObstructions = 0;
  move.makeDestinationSafe = 0;
  move.useFrontPosition = 0;
  move.selectPointGrabFlags = 1;
  move.moveCloseWhenFail = 0;
  move.failIfCantMatchTargetMoveMode = 0;
  move.obeyNoFlyPeriod = 1;
  move.ignoreCloseEnoughCheck = 0;
  move.startFromRun = 1;
  return move;
}

// The body's radius scaled by its actor, doubled: how far in front of a target to stand.
float FrontDistance(entity::entityStrategyPinataAnimalInst_s* strategy) {
  const actor::actorBodyInst_s* body = ActorOf(StrategyActor(strategy))->body;
  return body->actor->scale.z * body->radius * 2.0f;
}

// The strategy id an actor's strategy takes for a meet: through actorStrategyInstSetStrategyId in a scene, else set as
// its initial one.
void SetMeetStrategy(avatar::avatarInst_s* actor) {
  entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
  if (StrategyActor(strategy)->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(AsActorStrategy(strategy), kStrategyMeet);
  } else {
    strategy->_strategy.initialStrategyId = kStrategyMeet;
  }
}

}  // namespace

// supportPinataActorStrategyStandQuick(strategy): the actor's goals cleared for a quick stand goal. Returns the goal.
actor::actorMindGoal_s* supportPinataActorStrategyStandQuick(entity::entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(StrategyActor(strategy));
  actor::actorMindGoalListClear(mind);
  return actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
}
DETIP_NATIVE(sub_82557028, supportPinataActorStrategyStandQuick);

// supportPinataActorStrategyTryToMeetTarget(strategy, target): the strategy's actor and target set off to meet: the
// target normal, meets switched on in its scene, both able to meet (the actor also ready to when normal or hungry) and
// available, a meet scene control made for the two and both strategies handed to it. 1 when the meet started.
uint32_t supportPinataActorStrategyTryToMeetTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  if (target->_pinata.tagClass != kStateNormal) {
    return 0;
  }
  if (scene::scenePinataGetFactory(app::appSceneGetPinata(target->scene)) == nullptr) {
    return 0;
  }
  if (Flag(PinataBody(target), kFlagTrapped) == 0) {
    return 0;
  }
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  if (Flag(body, kFlagTrapped) == 0) {
    return 0;
  }
  const uint32_t state = actor->_pinata.tagClass;
  if ((state == kStateNormal || state == kStateHungry) && body != nullptr && Flag(body, kFlagMeetReady) == 0) {
    return 0;
  }
  if (supportPinataMsg_Send_IsAvailableToMeet(target) == 0) {
    return 0;
  }
  if (supportPinataMsg_Send_IsAvailableForInteraction(target) == 0) {
    return 0;
  }
  if (supportPinataMsg_Send_IsAvailableForInteraction(actor) == 0) {
    return 0;
  }
  uint8_t aid[obj::kAidSize] = {};
  game::gameAssetRefGetAid(kMeetSceneControl, aid);
  obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(aid);
  auto* meet = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataMeetParams_s*>(params);
  meet->base.__objParameters.scene = actor->scene;
  meet->actors[0] = actor;
  meet->actors[1] = target;
  obj::objInst_s* control = obj::objFactoryNewInstX(params);
  gl::glMemFree(params);
  if (control == nullptr) {
    return 0;
  }
  SetMeetStrategy(actor);
  SetMeetStrategy(target);
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(actor), AsAvatar(control));
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(target), AsAvatar(control));
  return 1;
}
DETIP_NATIVE(sub_82557088, supportPinataActorStrategyTryToMeetTarget);

// supportPinataActorStrategyMoveToFrontOfTarget(strategy, target, face, turn, run, arrived): move to the front of
// target at the body's front distance (twice its scaled radius, 0 when that is negative), at speed 1, without radius
// and without the flag.
uint32_t supportPinataActorStrategyMoveToFrontOfTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived) {
  const float distance = FrontDistance(strategy);
  const float front = std::max(0.0f, distance);
  return supportPinataActorStrategyMoveToDistanceInFrontOfTargetX(strategy, target, face, turn, run, arrived, 0, 1.0f, 0.0f, front);
}
DETIP_NATIVE(sub_825571F8, supportPinataActorStrategyMoveToFrontOfTarget);

// supportPinataActorStrategyMoveToDistanceInFrontOfTargetX(strategy, target, face, turn, run, arrived, flag, speed,
// radius, distance): move to a safe spot in front of target (searched between radius and distance of it, exclusive by
// run); an animal other than tag 44 goes to the approach point first when face is set and it is not closer already.
// Then it turns to face the target when turn is set. *arrived (when given) tells whether a move was started. 0 when
// there is no safe spot, else 1. (The original takes a float and a word before the flag it never reads.)
uint32_t supportPinataActorStrategyMoveToDistanceInFrontOfTargetX(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived, uint32_t flag, float speed, float radius, float distance) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  actor::actorMindInst_s* mind = Mind(actor);
  ml::mlVec targetPos;
  avatar::avatarPosGet(target, &targetPos);
  if (supportPinataActorIsCloseEnough(actor, &targetPos) != 0) {
    if (arrived != nullptr) {
      *arrived = 0;
    }
    return 1;
  }
  ml::mlVec safePos;
  float safeDistance = 0.0f;
  if (supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &safePos, &safeDistance, target, run, 0, radius, distance) == 0) {
    if (arrived != nullptr) {
      *arrived = 0;
    }
    return 0;
  }
  const float toSafe = avatar::avatarPosGetDistanceToPoint(actor, &safePos);
  if (toSafe < safeDistance) {
    if (arrived != nullptr) {
      *arrived = 0;
    }
  } else {
    const uint32_t walk = run == 0 ? 1u : 0u;
    uint32_t last = 1;
    if (actor->_pinata.tag == kTagSpecialMover) {
      last = 0;
    } else if (face != 0) {
      // The original takes the closer answer in the word that held the safe distance.
      ml::mlVec approachPos;
      uint32_t closer = 0;
      const float front = FrontDistance(strategy);
      const uint32_t found = supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, &approachPos, target, run, 0, &closer, front);
      if (found != 0 && closer == 0) {
        entity::entityStrategyPinataAnimalMoveContext_s approach = FrontMove(strategy, kMoveMaskFront, speed);
        approach.decel = 0;
        approach.isWillingToCrossBoundaries = walk;
        approach.moveCloseWhenFail = 1;
        approach.ignoreCloseEnoughCheck = flag;
        approach.startFromRun = 1;
        entity::meMoveToPosition(&approach, &approachPos);
      }
    }
    entity::entityStrategyPinataAnimalMoveContext_s move = FrontMove(strategy, kMoveMaskFront, speed);
    move.isWillingToCrossBoundaries = walk;
    move.moveCloseWhenFail = 1;
    move.ignoreCloseEnoughCheck = flag;
    move.startFromRun = last;
    entity::meMoveToPosition(&move, &safePos);
    if (arrived != nullptr) {
      *arrived = 1;
    }
  }
  if (turn != 0) {
    supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &targetPos, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_82557270, supportPinataActorStrategyMoveToDistanceInFrontOfTargetX);

// supportPinataActorStrategyMoveToFrontOfTargetPos(strategy, pos, run, arrived, speed, radius): move to a safe point in
// front of pos (searched in sectors around the heading from pos to the actor), then turn to face it; a point no farther
// from pos than the actor is walks there with the front mask and a radius of speed (at most 4). Close enough already:
// just turn. *arrived tells whether a move started. Retail quirk: the close enough path reads *arrived without a null
// check (natively a null arrived is passed over).
uint32_t supportPinataActorStrategyMoveToFrontOfTargetPos(entity::entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t run, uint32_t* arrived, float speed, float radius) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  actor::actorMindInst_s* mind = Mind(actor);
  ml::mlVec point;
  avatar::avatarPosGet(actor, &point);
  const ml::mlVec away = point - *pos;
  float yaw = 0.0f;
  ml::mlVecGetYaw(&away, &yaw);
  if (supportPinataActorIsCloseEnough(actor, pos) != 0) {
    if (arrived != nullptr && *arrived != 0) {
      *arrived = 0;
    }
    supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, 0);
    return 1;
  }
  if (supportPinataActorStrategyDestinationSelectSafePointSectorExpand(strategy, &point, pos, run, 0, yaw, speed, radius) == 0) {
    if (arrived != nullptr) {
      *arrived = 0;
    }
    return 0;
  }
  const float toPos = avatar::avatarPosGetDistanceToPoint(actor, pos);
  const float pointDistance = Distance(point, *pos);
  entity::entityStrategyPinataAnimalMoveContext_s move = FrontMove(strategy, kMoveMaskPoint, 1.0f);
  if (!(pointDistance > toPos)) {
    move.moveMask = kMoveMaskFront;
    move.radiusThreshold = std::min(4.0f, speed);
    move.ignoreCloseEnoughCheck = 1;
  }
  entity::meMoveToPosition(&move, &point);
  if (arrived != nullptr) {
    *arrived = 1;
  }
  supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, 0);
  return 1;
}
DETIP_NATIVE(sub_82557550, supportPinataActorStrategyMoveToFrontOfTargetPos);

}  // namespace detip::native::support
